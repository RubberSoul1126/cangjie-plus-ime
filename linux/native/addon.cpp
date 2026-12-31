#include "protocol.h"
#include <fcitx-utils/capabilityflags.h>
#include <fcitx-utils/event.h>
#include <fcitx-utils/key.h>
#include <fcitx-utils/log.h>
#include <fcitx-utils/signals.h>
#include <fcitx-utils/trackableobject.h>
#include <fcitx/action.h>
#include <fcitx/addonfactory.h>
#include <fcitx/addoninstance.h>
#include <fcitx/addonmanager.h>
#include <fcitx/candidatelist.h>
#include <fcitx/inputcontext.h>
#include <fcitx/inputcontextmanager.h>
#include <fcitx/inputcontextproperty.h>
#include <fcitx/inputmethodengine.h>
#include <fcitx/inputpanel.h>
#include <fcitx/instance.h>
#include <fcitx/statusarea.h>
#include <fcitx/text.h>
#include <fcitx/userinterfacemanager.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifndef CANGJIE_PLUS_ENGINE_PATH
#define CANGJIE_PLUS_ENGINE_PATH "/usr/libexec/cangjie-plus-engine"
#endif

namespace {

using namespace cangjie;

class CangjiePlusEngine;

int32_t to_rime_modifiers(fcitx::KeyStates states, bool released) {
  int32_t mask = 0;
  if (states.test(fcitx::KeyState::Shift)) mask |= kShift;
  if (states.test(fcitx::KeyState::CapsLock)) mask |= kLock;
  if (states.test(fcitx::KeyState::Ctrl)) mask |= kControl;
  if (states.test(fcitx::KeyState::Alt)) mask |= kAlt;
  if (states.test(fcitx::KeyState::Super)) mask |= kSuper;
  if (released) mask |= kRelease;
  return mask;
}

class CangjieState final : public fcitx::InputContextProperty {
 public:
  explicit CangjieState(CangjiePlusEngine* engine) : engine_(engine) {}
  ~CangjieState() override;

  uint64_t session() const { return session_; }
  void set_session(uint64_t id) { session_ = id; }
  bool ascii_mode() const { return ascii_mode_; }
  void set_ascii_mode(bool ascii) { ascii_mode_ = ascii; }
  void cancel_echo_timer() { echo_timer_.reset(); }
  void set_echo_timer(std::unique_ptr<fcitx::EventSourceTime> timer) {
    echo_timer_ = std::move(timer);
  }

 private:
  CangjiePlusEngine* engine_;
  uint64_t session_ = 0;
  bool ascii_mode_ = false;
  std::unique_ptr<fcitx::EventSourceTime> echo_timer_;
};

bool is_cangjie_theme_active() {
  std::string path;
  if (const char* xdg = std::getenv("XDG_CONFIG_HOME"); xdg && xdg[0]) {
    path = std::string(xdg) + "/fcitx5/conf/classicui.conf";
  } else if (const char* home = std::getenv("HOME"); home && home[0]) {
    path = std::string(home) + "/.config/fcitx5/conf/classicui.conf";
  } else {
    return false;
  }
  std::ifstream in(path);
  if (!in) return false;
  std::string line;
  while (std::getline(in, line)) {
    if (line.rfind("Theme=cangjie-plus-", 0) == 0 ||
        line.rfind("DarkTheme=cangjie-plus-", 0) == 0) {
      return true;
    }
  }
  return false;
}

class CangjieCandidateWord final : public fcitx::CandidateWord {
 public:
  CangjieCandidateWord(CangjiePlusEngine* engine, int index, std::string text,
                       std::string comment, bool color_comment)
      : engine_(engine), index_(index), selectable_(!text.empty()) {
    fcitx::Text display;
    if (text.empty() && !comment.empty()) {
      size_t bracket_pos = comment.find("\xEF\xBC\xBB");  // ［
      if (bracket_pos == std::string::npos) {
        bracket_pos = comment.find("\xE3\x80\x94");  // 〔
      }
      if (bracket_pos != std::string::npos && bracket_pos > 0) {
        display.append(comment.substr(0, bracket_pos));
        display.append(comment.substr(bracket_pos),
                       color_comment ? fcitx::TextFormatFlag::HighLight
                                     : fcitx::TextFormatFlag::NoFlag);
      } else {
        display.append(std::move(comment),
                       color_comment ? fcitx::TextFormatFlag::HighLight
                                     : fcitx::TextFormatFlag::NoFlag);
      }
    } else {
      display.append(std::move(text));
      if (!comment.empty()) {
        display.append(" ");
        display.append(std::move(comment),
                       color_comment ? fcitx::TextFormatFlag::HighLight
                                     : fcitx::TextFormatFlag::NoFlag);
      }
    }
    setText(std::move(display));
  }

  void select(fcitx::InputContext* ic) const override;

 private:
  CangjiePlusEngine* engine_;
  int index_;
  bool selectable_;
};

class CangjiePlusEngine final : public fcitx::InputMethodEngineV2 {
 public:
  explicit CangjiePlusEngine(fcitx::Instance* instance)
      : instance_(instance),
        socket_path_(default_socket_path()),
        factory_([this](fcitx::InputContext&) { return new CangjieState(this); }) {
    instance_->inputContextManager().registerProperty("cangjiePlusState", &factory_);

    toggle_action_ = std::make_unique<fcitx::SimpleAction>();
    toggle_action_->setShortText("中");
    toggle_action_->setLongText("倉頡+ 中文／英數模式切換");
    toggle_action_->setIcon("fcitx-cangjie-plus-zh");
    toggle_conn_ = toggle_action_->connect<fcitx::SimpleAction::Activated>(
        [this](fcitx::InputContext* ic) { toggle_ascii_mode(ic); });
    instance_->userInterfaceManager().registerAction("cangjie-plus-toggle-mode",
                                                     toggle_action_.get());
  }

  ~CangjiePlusEngine() override {
    toggle_conn_.disconnect();
    if (toggle_action_) {
      instance_->userInterfaceManager().unregisterAction(toggle_action_.get());
      toggle_action_.reset();
    }
  }

  const std::string& socket_path() const { return socket_path_; }

  void close_session(uint64_t session) {
    if (!session) return;
    Response ignored{};
    exchange(socket_path_, Request{kProtocol, Operation::Close, session}, ignored, 100);
  }

  void activate(const fcitx::InputMethodEntry&, fcitx::InputContextEvent& event) override {
    auto* ic = event.inputContext();
    auto* state = ic->propertyFor(&factory_);
    ensure_session(state);
    update_action(ic, state->ascii_mode());
    ic->statusArea().addAction(fcitx::StatusGroup::InputMethod, toggle_action_.get());
  }

  void deactivate(const fcitx::InputMethodEntry& entry,
                  fcitx::InputContextEvent& event) override {
    if (event.type() == fcitx::EventType::InputContextSwitchInputMethod ||
        event.type() == fcitx::EventType::InputContextFocusOut) {
      reset(entry, event);
    }
    event.inputContext()->statusArea().removeAction(toggle_action_.get());
  }

  void reset(const fcitx::InputMethodEntry&, fcitx::InputContextEvent& event) override {
    auto* ic = event.inputContext();
    auto* state = ic->propertyFor(&factory_);
    state->cancel_echo_timer();
    if (state->session()) {
      Response reply{};
      if (exchange(socket_path_, Request{kProtocol, Operation::Clear, state->session()},
                   reply, 150)) {
        state->set_ascii_mode(reply.ascii_mode != 0);
      } else {
        state->set_session(0);
      }
    }
    ic->inputPanel().reset();
    ic->updatePreedit();
    ic->updateUserInterface(fcitx::UserInterfaceComponent::InputPanel);
    update_action(ic, state->ascii_mode());
  }

  void keyEvent(const fcitx::InputMethodEntry&, fcitx::KeyEvent& event) override {
    auto* ic = event.inputContext();
    auto* state = ic->propertyFor(&factory_);

    const auto key = event.rawKey();
    const auto sym = static_cast<int32_t>(key.sym());
    if (sym == 0) return;

    // Never hijack Alt/Super shortcuts or standalone Ctrl shortcuts (except Ctrl+Space).
    const auto states = key.states();
    if (states.test(fcitx::KeyState::Alt) || states.test(fcitx::KeyState::Super)) return;
    if (states.test(fcitx::KeyState::Ctrl) && sym != ' ') return;

    if (!ensure_session(state)) return;

    const int32_t mask = to_rime_modifiers(states, event.isRelease());
    Response reply{};
    if (!exchange(socket_path_,
                  Request{kProtocol, Operation::Key, state->session(), sym, mask},
                  reply, 250)) {
      state->set_session(0);
      ic->inputPanel().reset();
      ic->updatePreedit();
      ic->updateUserInterface(fcitx::UserInterfaceComponent::InputPanel);
      return;
    }

    apply_response(ic, state, reply);
    if (reply.eaten) {
      event.filterAndAccept();
    }
  }

  void select_candidate(fcitx::InputContext* ic, int index) {
    if (!ic || index < 0 || index >= kMaxCandidates) return;
    auto* state = ic->propertyFor(&factory_);
    if (!ensure_session(state)) return;
    Response reply{};
    if (!exchange(socket_path_,
                  Request{kProtocol, Operation::Select, state->session(), index, 0},
                  reply, 250)) {
      state->set_session(0);
      return;
    }
    apply_response(ic, state, reply);
  }

  void toggle_ascii_mode(fcitx::InputContext* ic) {
    if (!ic) return;
    auto* state = ic->propertyFor(&factory_);
    if (!ensure_session(state)) return;
    Response reply{};
    if (!exchange(socket_path_,
                  Request{kProtocol, Operation::ToggleAscii, state->session(), 0, 0},
                  reply, 250)) {
      state->set_session(0);
      return;
    }
    apply_response(ic, state, reply);
  }

  std::string subModeIconImpl(const fcitx::InputMethodEntry&,
                              fcitx::InputContext& ic) override {
    const auto* state = ic.propertyFor(&factory_);
    return state->ascii_mode() ? "fcitx-cangjie-plus-en" : "fcitx-cangjie-plus";
  }

  std::string subModeLabelImpl(const fcitx::InputMethodEntry&,
                               fcitx::InputContext& ic) override {
    const auto* state = ic.propertyFor(&factory_);
    return state->ascii_mode() ? "A" : "中";
  }

 private:
  void try_autostart_engine() {
    const auto now = std::chrono::steady_clock::now();
    if (last_launch_.time_since_epoch().count() != 0 &&
        std::chrono::duration_cast<std::chrono::milliseconds>(now - last_launch_).count() < 3000) {
      return;
    }
    last_launch_ = now;

    if (access(CANGJIE_PLUS_ENGINE_PATH, X_OK) != 0) return;

    // Double-fork so fcitx5 never accumulates zombie children.
    pid_t pid = fork();
    if (pid < 0) return;
    if (pid == 0) {
      setsid();
      pid_t grand = fork();
      if (grand == 0) {
        int devnull = open("/dev/null", O_RDWR);
        if (devnull >= 0) {
          dup2(devnull, STDIN_FILENO);
          dup2(devnull, STDOUT_FILENO);
          dup2(devnull, STDERR_FILENO);
          if (devnull > STDERR_FILENO) close(devnull);
        }
        execl(CANGJIE_PLUS_ENGINE_PATH, "cangjie-plus-engine", static_cast<char*>(nullptr));
        _exit(127);
      }
      _exit(0);
    }
    int status = 0;
    waitpid(pid, &status, 0);
  }

  bool ensure_session(CangjieState* state) {
    if (state->session()) return true;
    Response opened{};
    if (!exchange(socket_path_, Request{kProtocol, Operation::Open}, opened, 120)) {
      try_autostart_engine();
      for (int i = 0; i < 20; ++i) {
        usleep(50 * 1000);
        if (exchange(socket_path_, Request{kProtocol, Operation::Open}, opened, 150)) break;
      }
      if (!opened.ok) return false;
    }
    state->set_session(opened.session);
    state->set_ascii_mode(opened.ascii_mode != 0);
    if (opened.ui_changed) {
      instance_->reloadAddonConfig("classicui");
    }
    color_comments_ = is_cangjie_theme_active();
    return state->session() != 0;
  }

  void update_action(fcitx::InputContext* ic, bool ascii) {
    if (!toggle_action_) return;
    toggle_action_->setShortText(ascii ? "A" : "中");
    toggle_action_->setIcon(ascii ? "fcitx-cangjie-plus-en" : "fcitx-cangjie-plus-zh");
    toggle_action_->update(ic);
  }

  void dismiss_root_echo(fcitx::InputContext* ic) {
    auto* state = ic->propertyFor(&factory_);
    state->cancel_echo_timer();
    if (state->session()) {
      Response ignored{};
      if (!exchange(socket_path_, Request{kProtocol, Operation::Clear, state->session()},
                    ignored, 150)) {
        state->set_session(0);
      }
    }
    ic->inputPanel().reset();
    ic->updatePreedit();
    ic->updateUserInterface(fcitx::UserInterfaceComponent::InputPanel);
  }

  void apply_response(fcitx::InputContext* ic, CangjieState* state, const Response& reply) {
    state->cancel_echo_timer();
    state->set_ascii_mode(reply.ascii_mode != 0);
    update_action(ic, state->ascii_mode());

    if (reply.ui_changed) {
      instance_->reloadAddonConfig("classicui");
      color_comments_ = is_cangjie_theme_active();
    }

    if (reply.commit[0] != '\0') {
      ic->commitString(reply.commit);
    }

    auto& panel = ic->inputPanel();
    panel.reset();

    if (reply.composing) {
      const char* shown = reply.preview[0] ? reply.preview : reply.preedit;
      if (ic->capabilityFlags().test(fcitx::CapabilityFlag::Preedit)) {
        fcitx::Text client_preedit;
        client_preedit.append(shown, fcitx::TextFormatFlag::Underline);
        client_preedit.setCursor(static_cast<int>(client_preedit.textLength()));
        panel.setClientPreedit(client_preedit);
      } else if (reply.preedit[0]) {
        fcitx::Text panel_preedit;
        panel_preedit.append(reply.preedit);
        panel_preedit.setCursor(static_cast<int>(panel_preedit.textLength()));
        panel.setPreedit(panel_preedit);
      }
    }

    if (reply.candidate_count > 0) {
      auto candidates = std::make_unique<fcitx::CommonCandidateList>();
      candidates->setLayoutHint(fcitx::CandidateLayoutHint::Vertical);
      candidates->setPageSize(static_cast<int>(reply.candidate_count));
      std::vector<std::string> labels;
      labels.reserve(reply.candidate_count);
      for (uint32_t i = 0; i < reply.candidate_count; ++i) {
        const auto& item = reply.candidates[i];
        std::string lbl = item.label;
        if (!lbl.empty()) lbl.push_back(' ');
        labels.push_back(std::move(lbl));
        candidates->append(std::make_unique<CangjieCandidateWord>(
            this, static_cast<int>(i), item.text, item.comment, color_comments_));
      }
      candidates->setLabels(labels);
      if (reply.highlighted >= 0 &&
          static_cast<uint32_t>(reply.highlighted) < reply.candidate_count) {
        candidates->setGlobalCursorIndex(reply.highlighted);
      }
      panel.setCandidateList(std::move(candidates));
    }

    ic->updatePreedit();
    ic->updateUserInterface(fcitx::UserInterfaceComponent::InputPanel);

    const bool is_root_echo =
        (reply.candidate_count == 1 &&
         reply.candidates[0].label[0] == '\0' &&
         reply.candidates[0].text[0] == '\0' &&
         reply.candidates[0].comment[0] != '\0' &&
         std::string_view(reply.candidates[0].comment).rfind("\xEF\xBC\xBB", 0) != 0 &&
         std::string_view(reply.candidates[0].comment).rfind("\xE3\x80\x94", 0) != 0);
    if (is_root_echo) {
      state->set_echo_timer(instance_->eventLoop().addTimeEvent(
          CLOCK_MONOTONIC, fcitx::now(CLOCK_MONOTONIC) + 4000000ULL, 0,
          [this, ref = ic->watch()](fcitx::EventSourceTime*, uint64_t) {
            if (auto* target = ref.get()) {
              dismiss_root_echo(target);
            }
            return true;
          }));
    }
  }

  fcitx::Instance* instance_;
  std::string socket_path_;
  fcitx::FactoryFor<CangjieState> factory_;
  std::unique_ptr<fcitx::SimpleAction> toggle_action_;
  fcitx::ScopedConnection toggle_conn_;
  bool color_comments_ = true;
  std::chrono::steady_clock::time_point last_launch_{};
};

CangjieState::~CangjieState() {
  if (engine_ && session_) engine_->close_session(session_);
}

void CangjieCandidateWord::select(fcitx::InputContext* ic) const {
  if (engine_ && selectable_) engine_->select_candidate(ic, index_);
}

class CangjiePlusFactory final : public fcitx::AddonFactory {
 public:
  fcitx::AddonInstance* create(fcitx::AddonManager* manager) override {
    return new CangjiePlusEngine(manager->instance());
  }
};

}  // namespace

FCITX_ADDON_FACTORY(CangjiePlusFactory)
