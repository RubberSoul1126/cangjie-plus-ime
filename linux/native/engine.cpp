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
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include <chrono>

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
  while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r' || s.front() == '\n'))
    s.erase(s.begin());
  while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n'))
    s.pop_back();
  return s;
}

std::string format_comment(const std::string& raw) {
  // Replace 〔 (E3 80 94) -> ［ (EF BC BB), 〕 (E3 80 95) -> ］ (EF BC BD),
  // and leading/space-preceded ～ (EF BD 9E) -> "+ ".
  std::string out;
  out.reserve(raw.size() + 8);
  for (size_t i = 0; i < raw.size();) {
    if (i + 3 <= raw.size() &&
        static_cast<unsigned char>(raw[i]) == 0xE3 &&
        static_cast<unsigned char>(raw[i + 1]) == 0x80 &&
        static_cast<unsigned char>(raw[i + 2]) == 0x94) {
      out.append("\xEF\xBC\xBB");  // ［
      i += 3;
    } else if (i + 3 <= raw.size() &&
               static_cast<unsigned char>(raw[i]) == 0xE3 &&
               static_cast<unsigned char>(raw[i + 1]) == 0x80 &&
               static_cast<unsigned char>(raw[i + 2]) == 0x95) {
      out.append("\xEF\xBC\xBD");  // ］
      i += 3;
    } else if (i + 3 <= raw.size() &&
               static_cast<unsigned char>(raw[i]) == 0xEF &&
               static_cast<unsigned char>(raw[i + 1]) == 0xBD &&
               static_cast<unsigned char>(raw[i + 2]) == 0x9E &&
               (i == 0 || raw[i - 1] == ' ')) {
      out.append("+ ");
      i += 3;
    } else {
      out.push_back(raw[i++]);
    }
  }
  return out;
}

void ensure_default_settings_ini(const fs::path& path) {
  if (fs::is_regular_file(path)) return;
  fs::create_directories(path.parent_path());
  std::ofstream out(path);
  if (!out) return;
  out << "; 倉頡+ Linux 1.1 Beta 2 設定檔\n"
      << "; page_size 存檔後即時生效；修改字型／大小／字重後執行 bash /usr/share/cangjie-plus/apply-theme.sh 套用\n"
      << "[ui]\n"
      << "; 候選窗字型名稱（例：Noto Sans CJK TC、Microsoft JhengHei UI、Sans）\n"
      << "font_face=Noto Sans CJK TC\n"
      << "; 字體大小（pt，範圍 10 ~ 36）\n"
      << "font_size=14\n"
      << "; 字重（400=一般、700=粗體）\n"
      << "font_weight=700\n"
      << "; 每次顯示最多候選字數（範圍 5 ~ 9）\n"
      << "page_size=5\n";
}

int parse_page_size_ini(const fs::path& path) {
  int page_size = 5;
  std::ifstream in(path);
  if (!in) return page_size;
  std::string line;
  std::string section;
  while (std::getline(in, line)) {
    std::string t = trim_spaces(line);
    if (t.empty() || t[0] == ';' || t[0] == '#') continue;
    if (t.front() == '[' && t.back() == ']') {
      section = trim_spaces(t.substr(1, t.size() - 2));
      continue;
    }
    if (!section.empty() && section != "ui" && section != "UI") continue;
    const auto eq = t.find('=');
    if (eq == std::string::npos) continue;
    const std::string key = trim_spaces(t.substr(0, eq));
    const std::string val = trim_spaces(t.substr(eq + 1));
    if (key == "page_size" && !val.empty()) {
      try {
        page_size = std::clamp(std::stoi(val), 1, kMaxCandidates);
      } catch (...) {}
    }
  }
  return page_size;
}

bool apply_page_size_to_custom_yaml(const fs::path& custom_yaml, int page_size) {
  std::ifstream in(custom_yaml, std::ios::binary);
  if (!in) return false;
  std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  in.close();

  const std::string needle = "\"menu/page_size\":";
  const auto pos = content.find(needle);
  std::string updated;
  if (pos != std::string::npos) {
    const auto eol = content.find('\n', pos);
    const bool has_cr = (eol != std::string::npos && eol > pos && content[eol - 1] == '\r');
    const size_t end = (eol == std::string::npos) ? content.size() : (has_cr ? eol - 1 : eol);
    updated = content.substr(0, pos) + needle + " " + std::to_string(page_size) +
              content.substr(end);
  } else {
    updated = content + "\n  \"menu/page_size\": " + std::to_string(page_size) + "\n";
  }
  if (updated == content) return false;
  std::ofstream out(custom_yaml, std::ios::binary | std::ios::trunc);
  if (!out) return false;
  out.write(updated.data(), static_cast<std::streamsize>(updated.size()));
  return true;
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
      for (const auto& [client_id, rime_id] : sessions_) api_->destroy_session(rime_id);
      api_->finalize();
    }
  }

  void start(const fs::path& shared, const fs::path& user) {
    if (!fs::is_regular_file(shared / "cangjie.custom.yaml")) {
      throw std::runtime_error("Missing bundled Cangjie+ Rime scheme in: " + shared.string());
    }
    shared_str_ = shared.string();
    user_dir_ = user;
    user_str_ = user.string();
    ini_path_ = user.parent_path() / "settings.ini";

    sync_shared_to_user(shared, user);
    ensure_default_settings_ini(ini_path_);
    reload_settings_if_changed(true);
    const bool page_size_changed =
        apply_page_size_to_custom_yaml(user / "cangjie.custom.yaml", page_size_);

    api_ = rime_get_api();
    if (!api_) throw std::runtime_error("Failed to acquire librime API");

    RIME_STRUCT(RimeTraits, traits);
    fill_traits(traits);

    api_->setup(&traits);
    api_->initialize(&traits);
    initialized_ = true;
    if (api_->start_maintenance(page_size_changed ? True : False)) {
      api_->join_maintenance_thread();
    }
  }

  Response run(const Request& req) {
    Response reply{};
    if (req.version != kProtocol || !api_) return reply;
    reload_settings_if_changed(false);

    const uint64_t client_id = req.session;
    if (req.operation == Operation::Open) {
      const RimeSessionId created = api_->create_session();
      if (!created) return reply;
      if (!api_->select_schema(created, "cangjie")) {
        api_->destroy_session(created);
        return reply;
      }
      const uint64_t handle = next_client_id_++;
      sessions_[handle] = created;
      api_->set_option(created, "ascii_mode", False);
      api_->set_option(created, "prediction", False);
      reply.session = handle;
      reply.ok = 1;
      reply.ascii_mode = api_->get_option(created, "ascii_mode") ? 1 : 0;
      return reply;
    }

    const auto it = sessions_.find(client_id);
    if (it == sessions_.end()) return reply;
    const RimeSessionId id = it->second;
    reply.session = client_id;
    reply.ok = 1;

    switch (req.operation) {
      case Operation::Close:
        api_->destroy_session(id);
        sessions_.erase(it);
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
  void fill_traits(RimeTraits& traits) const {
    traits.shared_data_dir = shared_str_.c_str();
    traits.user_data_dir = user_str_.c_str();
    traits.log_dir = user_str_.c_str();
    traits.distribution_name = "Cangjie+";
    traits.distribution_code_name = "cangjie-plus-linux";
    traits.distribution_version = kVersion;
    traits.app_name = "rime.cangjie_plus_linux";
    traits.min_log_level = 2;
  }

  void redeploy_for_page_size() {
    struct SavedOpts {
      Bool ascii_mode, prediction, extended_charset, full_shape, simplification, ascii_punct;
    };
    std::vector<std::pair<uint64_t, SavedOpts>> saved;
    saved.reserve(sessions_.size());
    for (const auto& [client_id, rime_id] : sessions_) {
      saved.push_back({client_id, {
          api_->get_option(rime_id, "ascii_mode"),
          api_->get_option(rime_id, "prediction"),
          api_->get_option(rime_id, "extended_charset"),
          api_->get_option(rime_id, "full_shape"),
          api_->get_option(rime_id, "simplification"),
          api_->get_option(rime_id, "ascii_punct"),
      }});
      api_->destroy_session(rime_id);
    }
    sessions_.clear();

    api_->finalize();
    RIME_STRUCT(RimeTraits, traits);
    fill_traits(traits);
    api_->initialize(&traits);
    if (api_->start_maintenance(True)) {
      api_->join_maintenance_thread();
    }

    for (const auto& [client_id, opts] : saved) {
      const RimeSessionId created = api_->create_session();
      if (!created) continue;
      if (!api_->select_schema(created, "cangjie")) {
        api_->destroy_session(created);
        continue;
      }
      api_->set_option(created, "ascii_mode", opts.ascii_mode);
      api_->set_option(created, "prediction", opts.prediction);
      api_->set_option(created, "extended_charset", opts.extended_charset);
      api_->set_option(created, "full_shape", opts.full_shape);
      api_->set_option(created, "simplification", opts.simplification);
      api_->set_option(created, "ascii_punct", opts.ascii_punct);
      sessions_[client_id] = created;
    }
  }

  void reload_settings_if_changed(bool force) {
    const auto now = std::chrono::steady_clock::now();
    if (!force && last_ini_check_.time_since_epoch().count() != 0 &&
        std::chrono::duration_cast<std::chrono::milliseconds>(now - last_ini_check_).count() < 500) {
      return;
    }
    last_ini_check_ = now;

    struct stat st{};
    if (stat(ini_path_.c_str(), &st) != 0) return;
    if (!force && has_ini_mtime_ && st.st_mtim.tv_sec == ini_mtime_.tv_sec &&
        st.st_mtim.tv_nsec == ini_mtime_.tv_nsec) {
      return;
    }
    ini_mtime_ = st.st_mtim;
    has_ini_mtime_ = true;
    const int old_page_size = page_size_;
    page_size_ = parse_page_size_ini(ini_path_);
    if (initialized_ && page_size_ != old_page_size) {
      if (apply_page_size_to_custom_yaml(user_dir_ / "cangjie.custom.yaml", page_size_)) {
        redeploy_for_page_size();
      }
    }
  }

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
        std::string comment = cand.comment ? format_comment(cand.comment) : "";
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
  uint64_t next_client_id_ = 1;
  std::map<uint64_t, RimeSessionId> sessions_;
  std::string shared_str_;
  std::string user_str_;
  fs::path user_dir_;
  fs::path ini_path_;
  timespec ini_mtime_{};
  bool has_ini_mtime_ = false;
  std::chrono::steady_clock::time_point last_ini_check_{};
  int page_size_ = 5;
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

  // 1. Standard Cangjie input: hq checks "+ " completion hint; hqi + Space -> 我 + 我［竹手戈］
  type(a, 'h');
  auto hq = type(a, 'q');
  if (hq.candidate_count < 2) {
    std::cerr << "FAIL: hq expected >=2 candidates\n";
    return false;
  }
  bool saw_plus = false;
  for (uint32_t i = 0; i < hq.candidate_count; ++i) {
    if (std::string(hq.candidates[i].comment).find("+ ") != std::string::npos) {
      saw_plus = true;
      break;
    }
  }
  if (!saw_plus) {
    std::cerr << "FAIL: hq completion expected '+ ' prefix\n";
    return false;
  }
  type(a, 'i');
  auto committed = type(a, ' ');
  if (std::string(committed.commit) != "我") {
    std::cerr << "FAIL: expected commit 我, got: " << committed.commit << "\n";
    return false;
  }
  if (committed.candidate_count != 1 || committed.candidates[0].label[0] != '\0' ||
      std::string(committed.candidates[0].comment) != "我［竹手戈］") {
    std::cerr << "FAIL: expected single root-echo 我［竹手戈］ (prediction OFF), count="
              << committed.candidate_count << " comment='" << committed.candidates[0].comment << "'\n";
    return false;
  }

  // 2. Wildcard query + click selection: yr*bn -> 贏［卜口月月弓］
  Response last{};
  for (char ch : std::string_view("yr*bn")) {
    auto r = type(b, ch, ch == '*' ? kShift : 0);
    if (!r.eaten || r.commit[0] != '\0') {
      std::cerr << "FAIL: wildcard yr*bn failed\n";
      return false;
    }
    last = r;
  }
  if (last.candidate_count < 2 || std::string(last.candidates[0].text) != "贏" ||
      std::string(last.candidates[0].comment) != "［卜口月月弓］") {
    std::cerr << "FAIL: expected 贏 ［卜口月月弓］ first candidate for yr*bn\n";
    return false;
  }
  auto clicked = run(Request{kProtocol, Operation::Select, b, 0, 0});
  if (!clicked.ok || std::string(clicked.commit) != "贏") {
    std::cerr << "FAIL: click-select failed\n";
    return false;
  }

  // 3. Zhuyin reverse lookup: lone ` -> ［反查倉頡字根］, then ji -> ⇧1..⇧5, Tab -> 1..5
  auto zh = type(b, '`');
  if (zh.candidate_count != 1 || zh.candidates[0].label[0] != '\0' ||
      std::string(zh.candidates[0].comment) != "［反查倉頡字根］") {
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
