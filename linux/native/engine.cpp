#include "protocol.h"
#include <rime_api.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>

namespace fs = std::filesystem;
using namespace cangjie;

#ifndef CANGJIE_PLUS_SHARED_DIR
#define CANGJIE_PLUS_SHARED_DIR "/usr/share/cangjie-plus/rime"
#endif

namespace {

std::atomic<bool> g_stop{false};

void handle_signal(int) {
  g_stop.store(true);
}

std::string trim_spaces(std::string s) {
  while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.erase(s.begin());
  while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.pop_back();
  return s;
}

template <size_t N>
void copy_str(char (&target)[N], std::string_view text) {
  const size_t n = std::min(text.size(), N - 1);
  if (n > 0) std::memcpy(target, text.data(), n);
  target[n] = '\0';
}

fs::path default_user_dir() {
  if (const char* xdg = std::getenv("XDG_DATA_HOME"); xdg && xdg[0]) {
    return fs::path(xdg) / "cangjie-plus" / "rime";
  }
  if (const char* home = std::getenv("HOME"); home && home[0]) {
    return fs::path(home) / ".local" / "share" / "cangjie-plus" / "rime";
  }
  throw std::runtime_error("Cannot determine user data directory (HOME not set)");
}

void sync_shared_to_user(const fs::path& shared, const fs::path& user) {
  fs::create_directories(user);
  const fs::path marker = user / ".cangjie_plus_version";
  std::string installed_ver;
  if (fs::is_regular_file(marker)) {
    std::ifstream in(marker);
    std::getline(in, installed_ver);
  }
  const bool refresh = (installed_ver != kVersion);
  const auto opts = refresh
                        ? (fs::copy_options::recursive | fs::copy_options::overwrite_existing)
                        : (fs::copy_options::recursive | fs::copy_options::skip_existing);
  fs::copy(shared, user, opts);
  if (refresh) {
    // Remove stale compiled build artifacts so librime rebuilds cleanly on version upgrade.
    std::error_code ec;
    fs::remove_all(user / "build", ec);
    std::ofstream out(marker);
    out << kVersion << '\n';
  }
}

class Engine {
 public:
  ~Engine() {
    if (initialized_ && api_) {
      for (RimeSessionId id : sessions_) api_->destroy_session(id);
      api_->finalize();
    }
  }

  void start(const fs::path& shared, const fs::path& user) {
    if (!fs::is_regular_file(shared / "cangjie.custom.yaml")) {
      throw std::runtime_error("Missing bundled Cangjie+ Rime scheme in: " + shared.string());
    }
    sync_shared_to_user(shared, user);

    api_ = rime_get_api();
    if (!api_) throw std::runtime_error("Failed to acquire librime API");

    const std::string shared_str = shared.string();
    const std::string user_str = user.string();

    RIME_STRUCT(RimeTraits, traits);
    traits.shared_data_dir = shared_str.c_str();
    traits.user_data_dir = user_str.c_str();
    traits.log_dir = user_str.c_str();
    traits.distribution_name = "Cangjie+";
    traits.distribution_code_name = "cangjie-plus-linux";
    traits.distribution_version = kVersion;
    traits.app_name = "rime.cangjie_plus_linux";
    traits.min_log_level = 2;

    api_->setup(&traits);
    api_->initialize(&traits);
    initialized_ = true;
    if (api_->start_maintenance(False)) {
      api_->join_maintenance_thread();
    }
  }

  Response run(const Request& req) {
    Response reply{};
    if (req.version != kProtocol || !api_) return reply;

    const RimeSessionId id = static_cast<RimeSessionId>(req.session);
    if (req.operation == Operation::Open) {
      const RimeSessionId created = api_->create_session();
      if (!created) return reply;
      if (!api_->select_schema(created, "cangjie")) {
        api_->destroy_session(created);
        return reply;
      }
      sessions_.insert(created);
      api_->set_option(created, "ascii_mode", False);
      api_->set_option(created, "prediction", False);
      reply.session = static_cast<uint64_t>(created);
      reply.ok = 1;
      reply.ascii_mode = api_->get_option(created, "ascii_mode") ? 1 : 0;
      return reply;
    }

    if (sessions_.find(id) == sessions_.end()) return reply;
    reply.session = static_cast<uint64_t>(id);
    reply.ok = 1;

    switch (req.operation) {
      case Operation::Close:
        api_->destroy_session(id);
        sessions_.erase(id);
        break;
      case Operation::Clear:
        api_->clear_composition(id);
        reply.ascii_mode = api_->get_option(id, "ascii_mode") ? 1 : 0;
        break;
      case Operation::Key:
        reply.eaten = api_->process_key(id, req.key, req.modifiers) ? 1 : 0;
        fill_state(id, reply);
        break;
      case Operation::Select:
        if (req.key >= 0 && req.key < kMaxCandidates) {
          reply.eaten = api_->select_candidate_on_current_page(
                            id, static_cast<size_t>(req.key))
                            ? 1
                            : 0;
        }
        fill_state(id, reply);
        break;
      case Operation::ToggleAscii: {
        const Bool cur = api_->get_option(id, "ascii_mode");
        api_->clear_composition(id);
        api_->set_option(id, "ascii_mode", cur ? False : True);
        reply.eaten = 1;
        fill_state(id, reply);
        break;
      }
      default:
        reply.ok = 0;
        break;
    }
    return reply;
  }

 private:
  void fill_state(RimeSessionId id, Response& reply) {
    reply.ascii_mode = api_->get_option(id, "ascii_mode") ? 1 : 0;

    RIME_STRUCT(RimeCommit, commit);
    if (api_->get_commit(id, &commit)) {
      if (commit.text) copy_str(reply.commit, commit.text);
      api_->free_commit(&commit);
    }

    RIME_STRUCT(RimeContext, ctx);
    if (api_->get_context(id, &ctx)) {
      reply.composing = ctx.composition.length > 0 ? 1 : 0;
      if (ctx.composition.preedit) copy_str(reply.preedit, ctx.composition.preedit);
      if (ctx.commit_text_preview) copy_str(reply.preview, ctx.commit_text_preview);

      const int count = std::min(ctx.menu.num_candidates, kMaxCandidates);
      reply.candidate_count = static_cast<uint32_t>(std::max(0, count));
      reply.highlighted = ctx.menu.highlighted_candidate_index;
      const char* sk = ctx.menu.select_keys;
      const size_t sk_len = sk ? std::strlen(sk) : 0;

      for (int i = 0; i < count; ++i) {
        const auto& cand = ctx.menu.candidates[i];
        auto& item = reply.candidates[i];
        std::string text = cand.text ? cand.text : "";
        std::string comment = cand.comment ? cand.comment : "";
        std::string label;
        if (ctx.select_labels && ctx.select_labels[i]) {
          label = trim_spaces(ctx.select_labels[i]);
        } else if (sk && static_cast<size_t>(i) < sk_len) {
          if (sk[i] != ' ') label.assign(1, sk[i]);
        } else if (!text.empty()) {
          label = std::to_string(i + 1);
        }
        copy_str(item.label, label);
        copy_str(item.text, text);
        copy_str(item.comment, comment);
      }

      if (count == 1 && reply.candidates[0].label[0] == '\0' &&
          reply.candidates[0].text[0] == '\0') {
        reply.highlighted = -1;
      }
      api_->free_context(&ctx);
    }
  }

  RimeApi* api_ = nullptr;
  bool initialized_ = false;
  std::set<RimeSessionId> sessions_;
};

template <class Run>
bool run_self_test(Run run) {
  const auto a = run(Request{kProtocol, Operation::Open}).session;
  const auto b = run(Request{kProtocol, Operation::Open}).session;
  if (!a || !b || a == b) {
    std::cerr << "FAIL: could not open two independent Rime sessions\n";
    return false;
  }

  auto type = [&](uint64_t session, int32_t key, int32_t mask = 0) {
    auto down = run(Request{kProtocol, Operation::Key, session, key, mask});
    auto up = run(Request{kProtocol, Operation::Key, session, key, mask | kRelease});
    if (!down.ok || !up.ok || up.commit[0] != '\0') {
      throw std::runtime_error("Unexpected engine reply or commit on key release");
    }
    return down;
  };

  // 1. Standard Cangjie input: hqi + Space -> 我 + root echo (prediction OFF by default)
  for (char ch : std::string_view("hqi")) {
    auto r = type(a, ch);
    if (!r.eaten || r.commit[0] != '\0') {
      std::cerr << "FAIL: hqi composing failed\n";
      return false;
    }
  }
  auto committed = type(a, ' ');
  if (std::string(committed.commit) != "我") {
    std::cerr << "FAIL: expected commit 我, got: " << committed.commit << "\n";
    return false;
  }
  if (committed.candidate_count != 1 || committed.candidates[0].label[0] != '\0') {
    std::cerr << "FAIL: expected single root-echo hint (prediction OFF), count="
              << committed.candidate_count << " label='" << committed.candidates[0].label << "'\n";
    return false;
  }

  // 2. Wildcard query + click selection: yr*bn -> 贏
  Response last{};
  for (char ch : std::string_view("yr*bn")) {
    auto r = type(b, ch, ch == '*' ? kShift : 0);
    if (!r.eaten || r.commit[0] != '\0') {
      std::cerr << "FAIL: wildcard yr*bn failed\n";
      return false;
    }
    last = r;
  }
  if (last.candidate_count < 2 || std::string(last.candidates[0].text) != "贏") {
    std::cerr << "FAIL: expected 贏 first candidate for yr*bn\n";
    return false;
  }
  auto clicked = run(Request{kProtocol, Operation::Select, b, 0, 0});
  if (!clicked.ok || std::string(clicked.commit) != "贏") {
    std::cerr << "FAIL: click-select failed\n";
    return false;
  }

  // 3. Zhuyin reverse lookup: lone ` -> 〔反查倉頡字根〕, then ji -> ⇧1..⇧5, Tab -> 1..5
  auto zh = type(b, '`');
  if (zh.candidate_count != 1 || zh.candidates[0].label[0] != '\0' ||
      std::string(zh.candidates[0].comment) != "〔反查倉頡字根〕") {
    std::cerr << "FAIL: lone ` zhuyin prompt mismatch: comment='"
              << zh.candidates[0].comment << "'\n";
    return false;
  }
  type(b, 'j');
  auto ji = type(b, 'i');
  if (ji.candidate_count == 0 || std::string(ji.candidates[0].label) != "⇧1") {
    std::cerr << "FAIL: zhuyin pre-tone label expected ⇧1, got '"
              << ji.candidates[0].label << "'\n";
    return false;
  }
  auto unlocked = type(b, 0xff09);  // Tab
  if (unlocked.candidate_count == 0 || std::string(unlocked.candidates[0].label) != "1") {
    std::cerr << "FAIL: zhuyin Tab unlock expected 1, got '"
              << unlocked.candidates[0].label << "'\n";
    return false;
  }
  type(b, 0xff1b);  // Escape

  // 4. ToggleAscii
  auto en = run(Request{kProtocol, Operation::ToggleAscii, b, 0, 0});
  auto cn = run(Request{kProtocol, Operation::ToggleAscii, b, 0, 0});
  const bool ok = en.ok && en.ascii_mode == 1 && cn.ok && cn.ascii_mode == 0;

  run(Request{kProtocol, Operation::Close, a});
  run(Request{kProtocol, Operation::Close, b});
  return ok;
}

void serve(Engine& engine, const std::string& socket_path) {
  if (socket_path.size() >= sizeof(sockaddr_un::sun_path)) {
    throw std::runtime_error("Socket path too long: " + socket_path);
  }
  unlink(socket_path.c_str());

  int server = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
  if (server < 0) throw std::runtime_error("Cannot create Unix domain socket");

  sockaddr_un addr{};
  addr.sun_family = AF_UNIX;
  std::strncpy(addr.sun_path, socket_path.c_str(), sizeof(addr.sun_path) - 1);

  if (bind(server, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
    close(server);
    throw std::runtime_error("Cannot bind engine socket: " + socket_path);
  }
  chmod(socket_path.c_str(), 0600);

  if (listen(server, 16) != 0) {
    close(server);
    unlink(socket_path.c_str());
    throw std::runtime_error("Cannot listen on engine socket");
  }

  while (!g_stop.load()) {
    int client = accept4(server, nullptr, nullptr, SOCK_CLOEXEC);
    if (client < 0) {
      if (errno == EINTR) continue;
      break;
    }
    timeval tv{};
    tv.tv_sec = 2;
    setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

    Request req{};
    if (recv_all(client, &req, sizeof(req))) {
      const Response reply = engine.run(req);
      send_all(client, &reply, sizeof(reply));
    }
    close(client);
  }

  close(server);
  unlink(socket_path.c_str());
}

}  // namespace

int main(int argc, char** argv) {
  try {
    bool self_test = false;
    bool check_socket = false;
    fs::path shared_dir = CANGJIE_PLUS_SHARED_DIR;
    fs::path user_dir;
    std::string socket_path = default_socket_path();

    for (int i = 1; i < argc; ++i) {
      const std::string_view arg = argv[i];
      if (arg == "--self-test") {
        self_test = true;
      } else if (arg == "--check-socket") {
        check_socket = true;
      } else if (arg == "--shared-dir" && i + 1 < argc) {
        shared_dir = argv[++i];
      } else if (arg == "--user-dir" && i + 1 < argc) {
        user_dir = argv[++i];
      } else if (arg == "--socket" && i + 1 < argc) {
        socket_path = argv[++i];
      } else {
        std::cerr << "Unknown option: " << arg << '\n';
        return 2;
      }
    }

    if (check_socket) {
      if (!run_self_test([&](const Request& req) {
            Response reply{};
            if (!exchange(socket_path, req, reply, 1000)) {
              throw std::runtime_error("Engine socket unavailable: " + socket_path);
            }
            return reply;
          })) {
        throw std::runtime_error("Self-test failed through Unix socket IPC");
      }
      std::cout << "PASS: hqi, yr*bn, click select, Zhuyin lookup, and mode toggle through IPC\n";
      return 0;
    }

    if (user_dir.empty()) user_dir = default_user_dir();

    int lock_fd = -1;
    if (!self_test) {
      const std::string lock_path = socket_path + ".lock";
      lock_fd = open(lock_path.c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0600);
      if (lock_fd < 0) throw std::runtime_error("Cannot open engine lock file");
      if (flock(lock_fd, LOCK_EX | LOCK_NB) != 0) {
        close(lock_fd);
        return 0;  // Another instance is already serving this user session.
      }
      signal(SIGPIPE, SIG_IGN);
      struct sigaction sa{};
      sa.sa_handler = handle_signal;
      sigemptyset(&sa.sa_mask);
      sa.sa_flags = 0;  // Do NOT set SA_RESTART so SIGTERM/SIGINT wakes accept4() immediately.
      sigaction(SIGINT, &sa, nullptr);
      sigaction(SIGTERM, &sa, nullptr);
    }

    Engine engine;
    engine.start(shared_dir, user_dir);

    if (self_test) {
      if (!run_self_test([&](const Request& req) { return engine.run(req); })) {
        throw std::runtime_error("In-process self-test failed");
      }
      std::cout << "PASS: independent Rime sessions, hqi, yr*bn, click select, Zhuyin lookup, and mode toggle\n";
    } else {
      serve(engine, socket_path);
    }

    if (lock_fd >= 0) close(lock_fd);
    return 0;
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
