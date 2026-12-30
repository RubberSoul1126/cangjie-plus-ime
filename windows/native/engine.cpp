#include "protocol.h"
#include <shlobj.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string_view>

namespace fs = std::filesystem;
using namespace cangjie;

namespace {
struct Traits {
  int data_size;
  const char *shared_data_dir, *user_data_dir, *distribution_name,
      *distribution_code_name, *distribution_version, *app_name;
  const char** modules;
  int min_log_level;
  const char *log_dir, *prebuilt_data_dir, *staging_dir;
};
struct Composition {
  int length, cursor_pos, sel_start, sel_end;
  const char* preedit;
};
struct Candidate {
  const char *text, *comment;
  void* reserved;
};
struct Menu {
  int page_size, page_no, is_last_page, highlighted_candidate_index, num_candidates;
  Candidate* candidates;
  const char* select_keys;
};
struct Context {
  int data_size;
  Composition composition;
  Menu menu;
  const char* commit_text_preview;
  const char** select_labels;
};
struct Commit {
  int data_size;
  const char* text;
};

template<class T> T sized() {
  T value{};
  value.data_size = sizeof(T) - sizeof(value.data_size);
  return value;
}
std::wstring wide(const char* text) {
  if (!text || !*text) return {};
  int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, nullptr, 0);
  if (size <= 0) return {};
  std::wstring result(size, L'\0');
  if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, result.data(), size))
    return {};
  result.pop_back();
  return result;
}
std::wstring trim_spaces(std::wstring s) {
  while (!s.empty() && (s.front() == L' ' || s.front() == L'\t' || s.front() == L'\r' || s.front() == L'\n'))
    s.erase(s.begin());
  while (!s.empty() && (s.back() == L' ' || s.back() == L'\t' || s.back() == L'\r' || s.back() == L'\n'))
    s.pop_back();
  return s;
}
std::string trim_ascii(std::string s) {
  while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r' || s.front() == '\n'))
    s.erase(s.begin());
  while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n'))
    s.pop_back();
  return s;
}
std::wstring format_comment(const std::wstring& raw) {
  std::wstring out;
  out.reserve(raw.size() + 4);
  for (size_t i = 0; i < raw.size(); ++i) {
    const wchar_t ch = raw[i];
    if (ch == L'〔') {
      out.push_back(L'［');
    } else if (ch == L'〕') {
      out.push_back(L'］');
    } else if (ch == L'～' && (i == 0 || raw[i - 1] == L' ')) {
      out.append(L"+ ");
    } else {
      out.push_back(ch);
    }
  }
  return out;
}
std::string utf8(const fs::path& path) {
  auto text = path.u8string();
  return {text.begin(), text.end()};
}
template<size_t N> void copy_text(wchar_t (&target)[N], const std::wstring& text) {
  wcsncpy_s(target, text.c_str(), _TRUNCATE);
}

struct UiSettings {
  std::wstring font_face = L"Microsoft JhengHei UI";
  uint32_t font_size = 16;
  uint32_t font_weight = 700;
  int page_size = 5;
};

fs::path data_root_directory() {
  PWSTR local = nullptr;
  if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local)))
    throw std::runtime_error("Cannot locate the local user data directory");
  fs::path path(local);
  CoTaskMemFree(local);
  return path / kDataFolder;
}

fs::path user_directory() {
  return data_root_directory() / L"Rime";
}

fs::path settings_ini_path() {
  return data_root_directory() / L"settings.ini";
}

void ensure_default_settings_ini(const fs::path& path) {
  if (fs::is_regular_file(path)) return;
  fs::create_directories(path.parent_path());
  std::ofstream out(path, std::ios::binary);
  if (!out) return;
  // UTF-8 BOM so Windows Notepad opens & edits Traditional Chinese cleanly.
  const unsigned char bom[] = {0xEF, 0xBB, 0xBF};
  out.write(reinterpret_cast<const char*>(bom), sizeof(bom));
  out << "; 倉頡+ Windows 1.1 Beta 設定檔\r\n"
      << "; 修改並儲存後即時生效（字型／大小／字重於下一個字生效；候選字數會自動更新並重載）\r\n"
      << "[ui]\r\n"
      << "; 候選窗字型名稱（例：Microsoft JhengHei UI、Microsoft YaHei、Noto Sans TC、MingLiU、DFKai-SB）\r\n"
      << "font_face=Microsoft JhengHei UI\r\n"
      << "; 字體大小（pt，範圍 10 ~ 36）\r\n"
      << "font_size=16\r\n"
      << "; 字重（400=一般、500=中等、600=半粗、700=粗體）\r\n"
      << "font_weight=700\r\n"
      << "; 每次顯示最多候選字數（範圍 5 ~ 9）\r\n"
      << "page_size=5\r\n";
}

UiSettings parse_settings_ini(const fs::path& path) {
  UiSettings s;
  std::ifstream in(path, std::ios::binary);
  if (!in) return s;
  std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  if (content.size() >= 3 && static_cast<unsigned char>(content[0]) == 0xEF &&
      static_cast<unsigned char>(content[1]) == 0xBB &&
      static_cast<unsigned char>(content[2]) == 0xBF) {
    content.erase(0, 3);
  }
  std::istringstream iss(content);
  std::string line;
  std::string section;
  while (std::getline(iss, line)) {
    std::string t = trim_ascii(line);
    if (t.empty() || t[0] == ';' || t[0] == '#') continue;
    if (t.front() == '[' && t.back() == ']') {
      section = trim_ascii(t.substr(1, t.size() - 2));
      continue;
    }
    if (!section.empty() && section != "ui" && section != "UI") continue;
    const auto eq = t.find('=');
    if (eq == std::string::npos) continue;
    const std::string key = trim_ascii(t.substr(0, eq));
    const std::string val = trim_ascii(t.substr(eq + 1));
    if (val.empty()) continue;
    if (key == "font_face") {
      std::wstring w = trim_spaces(wide(val.c_str()));
      if (!w.empty()) s.font_face = w;
    } else if (key == "font_size") {
      try {
        s.font_size = static_cast<uint32_t>(std::clamp(std::stoi(val), 10, 36));
      } catch (...) {}
    } else if (key == "font_weight") {
      try {
        s.font_weight = static_cast<uint32_t>(std::clamp(std::stoi(val), 100, 900));
      } catch (...) {}
    } else if (key == "page_size") {
      try {
        s.page_size = std::clamp(std::stoi(val), 1, kMaxCandidates);
      } catch (...) {}
    }
  }
  return s;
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

class Engine {
  HMODULE dll_ = nullptr;
  bool initialized_ = false;
  uint64_t next_client_id_ = 1;
  std::map<uint64_t, size_t> sessions_;
  void (*setup_)(Traits*) = nullptr;
  void (*init_)(Traits*) = nullptr;
  void (*finalize_)() = nullptr;
  size_t (*create_)() = nullptr;
  int (*destroy_)(size_t) = nullptr;
  int (*select_)(size_t, const char*) = nullptr;
  void (*option_)(size_t, const char*, int) = nullptr;
  int (*get_option_)(size_t, const char*) = nullptr;
  int (*key_)(size_t, int, int) = nullptr;
  int (*select_cand_)(size_t, size_t) = nullptr;
  void (*clear_)(size_t) = nullptr;
  int (*get_commit_)(size_t, Commit*) = nullptr;
  int (*free_commit_)(Commit*) = nullptr;
  int (*get_context_)(size_t, Context*) = nullptr;
  int (*free_context_)(Context*) = nullptr;
  int (*start_maintenance_)(int) = nullptr;
  void (*join_maintenance_)() = nullptr;
  fs::path user_dir_;
  fs::path ini_path_;
  std::string shared_path_utf8_;
  std::string user_path_utf8_;
  FILETIME ini_mtime_{};
  bool has_ini_mtime_ = false;
  ULONGLONG last_ini_check_tick_ = 0;
  UiSettings settings_{};

  Traits make_traits() const {
    auto traits = sized<Traits>();
    traits.shared_data_dir = shared_path_utf8_.c_str();
    traits.user_data_dir = user_path_utf8_.c_str();
    traits.log_dir = user_path_utf8_.c_str();
    traits.distribution_name = "Cangjie+";
    traits.distribution_code_name = "cangjie-plus";
    traits.distribution_version = "1.1-beta2";
    traits.app_name = "rime.cangjie_plus";
    traits.min_log_level = 2;
    return traits;
  }

  void attach_ui_settings(Response& reply) const {
    reply.font_size = settings_.font_size;
    reply.font_weight = settings_.font_weight;
    copy_text(reply.font_face, settings_.font_face);
  }

  void redeploy_for_page_size() {
    struct SavedOpts {
      int ascii_mode, prediction, extended_charset, full_shape, simplification, ascii_punct;
    };
    std::vector<std::pair<uint64_t, SavedOpts>> saved;
    saved.reserve(sessions_.size());
    for (const auto& [client_id, rime_id] : sessions_) {
      saved.push_back({client_id, {
          get_option_(rime_id, "ascii_mode"),
          get_option_(rime_id, "prediction"),
          get_option_(rime_id, "extended_charset"),
          get_option_(rime_id, "full_shape"),
          get_option_(rime_id, "simplification"),
          get_option_(rime_id, "ascii_punct"),
      }});
      destroy_(rime_id);
    }
    sessions_.clear();

    finalize_();
    auto traits = make_traits();
    init_(&traits);
    if (start_maintenance_(1)) join_maintenance_();

    for (const auto& [client_id, opts] : saved) {
      const size_t created = create_();
      if (!created) continue;
      if (!select_(created, "cangjie")) {
        destroy_(created);
        continue;
      }
      option_(created, "ascii_mode", opts.ascii_mode);
      option_(created, "prediction", opts.prediction);
      option_(created, "extended_charset", opts.extended_charset);
      option_(created, "full_shape", opts.full_shape);
      option_(created, "simplification", opts.simplification);
      option_(created, "ascii_punct", opts.ascii_punct);
      sessions_[client_id] = created;
    }
  }

  void reload_settings_if_changed(bool force = false) {
    const ULONGLONG now = GetTickCount64();
    if (!force && last_ini_check_tick_ && (now - last_ini_check_tick_) < 500) return;
    last_ini_check_tick_ = now;

    WIN32_FILE_ATTRIBUTE_DATA attr{};
    if (!GetFileAttributesExW(ini_path_.c_str(), GetFileExInfoStandard, &attr)) return;
    if (!force && has_ini_mtime_ &&
        CompareFileTime(&attr.ftLastWriteTime, &ini_mtime_) == 0)
      return;

    ini_mtime_ = attr.ftLastWriteTime;
    has_ini_mtime_ = true;
    const int old_page_size = settings_.page_size;
    settings_ = parse_settings_ini(ini_path_);

    if (initialized_ && settings_.page_size != old_page_size) {
      if (apply_page_size_to_custom_yaml(user_dir_ / L"cangjie.custom.yaml", settings_.page_size)) {
        redeploy_for_page_size();
      }
    }
  }

  template<class T> T load(const char* name) {
    auto proc = GetProcAddress(dll_, name);
    if (!proc) throw std::runtime_error(std::string("Missing Rime API: ") + name);
    return reinterpret_cast<T>(proc);
  }

  void fill_state(size_t id, Response& reply) {
    reply.ascii_mode = !!get_option_(id, "ascii_mode");
    auto commit = sized<Commit>();
    if (get_commit_(id, &commit)) {
      copy_text(reply.commit, wide(commit.text));
      free_commit_(&commit);
    }
    auto context = sized<Context>();
    if (get_context_(id, &context)) {
      reply.composing = context.composition.length > 0;
      copy_text(reply.preview, wide(context.commit_text_preview));
      const int count = std::min(context.menu.num_candidates, kMaxCandidates);
      reply.candidate_count = static_cast<uint32_t>(std::max(0, count));
      reply.highlighted = context.menu.highlighted_candidate_index;
      const char* sk = context.menu.select_keys;
      const size_t sk_len = sk ? strlen(sk) : 0;
      for (int i = 0; i < count; ++i) {
        const auto& cand = context.menu.candidates[i];
        auto& item = reply.candidates[i];
        auto text = wide(cand.text);
        auto comment = format_comment(wide(cand.comment));
        std::wstring label;
        if (context.select_labels && context.select_labels[i]) {
          label = trim_spaces(wide(context.select_labels[i]));
        } else if (sk && static_cast<size_t>(i) < sk_len) {
          wchar_t ch = static_cast<unsigned char>(sk[i]);
          if (ch != L' ') label.assign(1, ch);
        } else if (!text.empty()) {
          label = std::to_wstring(i + 1);
        }
        copy_text(item.label, label);
        copy_text(item.text, text);
        copy_text(item.comment, comment);
      }
      // If the only entry is a non-selectable hint (blank label & blank text),
      // do not draw a highlight bar on it.
      if (count == 1 && !reply.candidates[0].label[0] && !reply.candidates[0].text[0]) {
        reply.highlighted = -1;
      }
      free_context_(&context);
    }
    attach_ui_settings(reply);
  }

 public:
  ~Engine() {
    if (initialized_) {
      for (const auto& [client_id, rime_id] : sessions_) destroy_(rime_id);
      finalize_();
    }
    if (dll_) FreeLibrary(dll_);
  }

  void start() {
    const auto home = fs::path(module_path()).parent_path();
    const auto shared = home / L"Rime";
    const auto user = user_directory();
    user_dir_ = user;
    ini_path_ = settings_ini_path();
    shared_path_utf8_ = utf8(shared);
    user_path_utf8_ = utf8(user);
    if (!fs::is_regular_file(shared / L"cangjie.custom.yaml"))
      throw std::runtime_error("The prototype is missing its Rime scheme");
    fs::create_directories(user);
    fs::copy(shared, user, fs::copy_options::recursive | fs::copy_options::skip_existing);
    ensure_default_settings_ini(ini_path_);
    reload_settings_if_changed(true);
    const bool page_size_changed =
        apply_page_size_to_custom_yaml(user / L"cangjie.custom.yaml", settings_.page_size);

    dll_ = LoadLibraryExW((home / L"rime.dll").c_str(), nullptr,
                         LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!dll_) throw std::runtime_error("Cannot load the bundled rime.dll");
    setup_ = load<decltype(setup_)>("RimeSetup");
    init_ = load<decltype(init_)>("RimeInitialize");
    finalize_ = load<decltype(finalize_)>("RimeFinalize");
    create_ = load<decltype(create_)>("RimeCreateSession");
    destroy_ = load<decltype(destroy_)>("RimeDestroySession");
    select_ = load<decltype(select_)>("RimeSelectSchema");
    option_ = load<decltype(option_)>("RimeSetOption");
    get_option_ = load<decltype(get_option_)>("RimeGetOption");
    key_ = load<decltype(key_)>("RimeProcessKey");
    select_cand_ = load<decltype(select_cand_)>("RimeSelectCandidateOnCurrentPage");
    clear_ = load<decltype(clear_)>("RimeClearComposition");
    get_commit_ = load<decltype(get_commit_)>("RimeGetCommit");
    free_commit_ = load<decltype(free_commit_)>("RimeFreeCommit");
    get_context_ = load<decltype(get_context_)>("RimeGetContext");
    free_context_ = load<decltype(free_context_)>("RimeFreeContext");
    start_maintenance_ = load<decltype(start_maintenance_)>("RimeStartMaintenance");
    join_maintenance_ = load<decltype(join_maintenance_)>("RimeJoinMaintenanceThread");

    auto traits = make_traits();
    setup_(&traits);
    init_(&traits);
    initialized_ = true;
    if (start_maintenance_(page_size_changed ? 1 : 0))
      join_maintenance_();
  }

  Response run(const Request& request) {
    Response reply;
    if (request.version != kProtocol) return reply;
    reload_settings_if_changed(false);
    const uint64_t client_id = request.session;
    if (request.operation == Operation::Open) {
      const size_t created = create_();
      if (!created) return reply;
      if (!select_(created, "cangjie")) {
        destroy_(created);
        return reply;
      }
      const uint64_t handle = next_client_id_++;
      sessions_[handle] = created;
      option_(created, "ascii_mode", 0);
      option_(created, "prediction", 0);
      reply.session = handle;
      reply.ok = 1;
      attach_ui_settings(reply);
      return reply;
    }
    const auto it = sessions_.find(client_id);
    if (it == sessions_.end()) return reply;
    const size_t id = it->second;
    reply.session = client_id;
    reply.ok = 1;
    if (request.operation == Operation::Close) {
      destroy_(id);
      sessions_.erase(it);
    } else if (request.operation == Operation::Clear) {
      clear_(id);
      reply.ascii_mode = !!get_option_(id, "ascii_mode");
      attach_ui_settings(reply);
    } else if (request.operation == Operation::Key) {
      reply.eaten = !!key_(id, request.key, request.modifiers);
      fill_state(id, reply);
    } else if (request.operation == Operation::Select) {
      if (request.key >= 0 && request.key < kMaxCandidates) {
        reply.eaten = !!select_cand_(id, static_cast<size_t>(request.key));
      }
      fill_state(id, reply);
    } else if (request.operation == Operation::ToggleAscii) {
      const int cur = get_option_(id, "ascii_mode");
      clear_(id);
      option_(id, "ascii_mode", cur ? 0 : 1);
      reply.eaten = 1;
      fill_state(id, reply);
    } else {
      reply.ok = 0;
    }
    return reply;
  }
};

template<class Run> bool self_test(Run run) {
  const auto a = run({kProtocol, Operation::Open}).session;
  const auto b = run({kProtocol, Operation::Open}).session;
  if (!a || !b || a == b) return false;
  auto type = [&](uint64_t session, int key, int mask = 0) {
    auto down = run({kProtocol, Operation::Key, session, key, mask});
    auto up = run({kProtocol, Operation::Key, session, key, mask | kRelease});
    if (!down.ok || !up.ok || up.commit[0])
      throw std::runtime_error("Unexpected engine reply or commit on release");
    return down;
  };
  // Verify completion hint uses full-width ［...］ and "+ " prefix (hq -> ［竹手］ and completion "+ ...")
  type(a, 'h');
  auto hq = type(a, 'q');
  if (hq.candidate_count < 2) {
    std::cerr << "FAIL: hq expected >=2 candidates\n";
    return false;
  }
  const std::wstring hq_c0 = hq.candidates[0].comment;
  if (hq_c0.find(L"［竹手］") == std::wstring::npos) {
    std::cerr << "FAIL: hq[0] missing ［竹手］\n";
    return false;
  }
  bool saw_plus = false;
  for (uint32_t i = 0; i < hq.candidate_count; ++i) {
    if (std::wstring(hq.candidates[i].comment).find(L"+ ") != std::wstring::npos) {
      saw_plus = true;
      break;
    }
  }
  if (!saw_plus) {
    std::cerr << "FAIL: hq completion missing '+ ' prefix\n";
    return false;
  }
  type(a, 'i');
  auto result = type(a, ' ');
  if (std::wstring(result.commit) != L"我") {
    std::cerr << "FAIL: hqi Space expected 我\n";
    return false;
  }
  // Committed root hint must use ［...］, blank label, and no highlight bar.
  if (result.candidate_count != 1 || result.candidates[0].label[0] != L'\0' ||
      std::wstring(result.candidates[0].comment) != L"我［竹手戈］" ||
      result.highlighted != -1 || result.font_size < 10 || !result.font_face[0]) {
    std::cerr << "FAIL: committed root echo / UI settings check failed\n";
    return false;
  }

  // Wildcard + mouse select test on session b
  for (char key : std::string_view("yr*bn")) {
    auto reply = type(b, key, key == '*' ? kShift : 0);
    if (!reply.eaten || reply.commit[0]) return false;
    result = reply;
  }
  if (result.candidate_count < 2 || std::wstring(result.candidates[0].text) != L"贏" ||
      std::wstring(result.candidates[0].comment) != L"［卜口月月弓］") return false;
  auto clicked = run({kProtocol, Operation::Select, b, 0, 0});
  if (!clicked.ok || std::wstring(clicked.commit) != L"贏") return false;

  // Zhuyin lone ` must have blank label (no stray '.') and ［反查倉頡字根］
  auto zh = type(b, '`');
  if (zh.candidate_count != 1 || zh.candidates[0].label[0] != L'\0' ||
      std::wstring(zh.candidates[0].comment) != L"［反查倉頡字根］") return false;
  type(b, 0xff1b);  // Esc

  // Shift & ToggleAscii checks
  run({kProtocol, Operation::Key, b, 0xffe1, 0});
  const auto english = run({kProtocol, Operation::Key, b, 0xffe1, kRelease});
  const auto chinese = run({kProtocol, Operation::ToggleAscii, b, 0, 0});
  const bool passed = english.ok && english.ascii_mode && chinese.ok && !chinese.ascii_mode;
  run({kProtocol, Operation::Close, a});
  run({kProtocol, Operation::Close, b});
  return passed;
}

void serve(Engine& engine, const std::wstring& pipe, const std::wstring& sid) {
  PSECURITY_DESCRIPTOR descriptor = nullptr;
  // Allow current user, SYSTEM, and AppContainer / low-integrity processes (e.g. Win11 Notepad, Edge).
  const std::wstring sddl =
      L"S:(ML;;NW;;;LW)D:P(A;;GA;;;SY)(A;;GA;;;" + sid + L")(A;;GA;;;AC)";
  if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(
          sddl.c_str(), SDDL_REVISION_1, &descriptor, nullptr))
    throw std::runtime_error("Cannot protect the prototype pipe");
  SECURITY_ATTRIBUTES attributes{sizeof(attributes), descriptor, FALSE};
  HANDLE server = CreateNamedPipeW(
      pipe.c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_FIRST_PIPE_INSTANCE,
      PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_REJECT_REMOTE_CLIENTS,
      1, sizeof(Response), sizeof(Request), 0, &attributes);
  LocalFree(descriptor);
  if (server == INVALID_HANDLE_VALUE) throw std::runtime_error("Cannot open engine pipe");
  for (;;) {
    if (!ConnectNamedPipe(server, nullptr) && GetLastError() != ERROR_PIPE_CONNECTED) {
      CloseHandle(server);
      throw std::runtime_error("Cannot accept engine pipe connection");
    }
    Request request;
    DWORD size = 0;
    if (ReadFile(server, &request, sizeof(request), &size, nullptr) &&
        size == sizeof(request)) {
      const auto reply = engine.run(request);
      if (WriteFile(server, &reply, sizeof(reply), &size, nullptr)) FlushFileBuffers(server);
    }
    DisconnectNamedPipe(server);
  }
}
}  // namespace

int wmain(int argc, wchar_t** argv) {
  try {
    const bool test = argc == 2 && std::wstring_view(argv[1]) == L"--self-test";
    const auto pipe = pipe_name();
    if (pipe.empty()) throw std::runtime_error("Cannot identify the Windows desktop session");
    if (argc == 2 && std::wstring_view(argv[1]) == L"--check-pipe") {
      if (!self_test([&](Request request) {
            Response reply;
            if (!exchange(pipe, request, reply, 400)) throw std::runtime_error("Engine pipe unavailable");
            return reply;
          })) throw std::runtime_error("Self-test failed through IPC");
      std::cout << "PASS: hqi, yr*bn, mouse select, Zhuyin hint, and mode toggle through IPC\n";
      return 0;
    }
    HANDLE mutex = nullptr;
    if (!test) {
      const auto mutex_name = L"Local\\" + pipe.substr(9) + L"-host";
      mutex = CreateMutexW(nullptr, TRUE, mutex_name.c_str());
      if (!mutex) throw std::runtime_error("Cannot create engine lock");
      if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(mutex);
        return 0;
      }
    }
    Engine engine;
    engine.start();
    if (test) {
      if (!self_test([&](Request request) { return engine.run(request); }))
        throw std::runtime_error("Self-test regression check failed");
      std::cout << "PASS: independent Rime sessions, hqi, yr*bn, mouse select, Zhuyin hint, and mode toggle\n";
    } else {
      serve(engine, pipe, current_user_sid());
    }
    if (mutex) CloseHandle(mutex);
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
