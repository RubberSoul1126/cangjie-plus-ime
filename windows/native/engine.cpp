#include "protocol.h"
#include <shlobj.h>
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <set>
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
  while (!s.empty() && (s.front() == L' ' || s.front() == L'\t')) s.erase(s.begin());
  while (!s.empty() && (s.back() == L' ' || s.back() == L'\t')) s.pop_back();
  return s;
}
std::string utf8(const fs::path& path) {
  auto text = path.u8string();
  return {text.begin(), text.end()};
}
template<size_t N> void copy_text(wchar_t (&target)[N], const std::wstring& text) {
  wcsncpy_s(target, text.c_str(), _TRUNCATE);
}

fs::path user_directory() {
  PWSTR local = nullptr;
  if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local)))
    throw std::runtime_error("Cannot locate the local user data directory");
  fs::path path(local);
  CoTaskMemFree(local);
  return path / kDataFolder / L"Rime";
}

class Engine {
  HMODULE dll_ = nullptr;
  bool initialized_ = false;
  std::set<size_t> sessions_;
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
        auto comment = wide(cand.comment);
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
  }

 public:
  ~Engine() {
    if (initialized_) {
      for (auto id : sessions_) destroy_(id);
      finalize_();
    }
    if (dll_) FreeLibrary(dll_);
  }

  void start() {
    const auto home = fs::path(module_path()).parent_path();
    const auto shared = home / L"Rime";
    const auto user = user_directory();
    if (!fs::is_regular_file(shared / L"cangjie.custom.yaml"))
      throw std::runtime_error("The prototype is missing its Rime scheme");
    fs::create_directories(user);
    fs::copy(shared, user, fs::copy_options::recursive | fs::copy_options::skip_existing);

    dll_ = LoadLibraryExW((home / L"rime.dll").c_str(), nullptr,
                         LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!dll_) throw std::runtime_error("Cannot load the bundled rime.dll");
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

    auto traits = sized<Traits>();
    auto shared_path = utf8(shared), user_path = utf8(user);
    traits.shared_data_dir = shared_path.c_str();
    traits.user_data_dir = user_path.c_str();
    traits.log_dir = user_path.c_str();
    traits.distribution_name = "Cangjie+";
    traits.distribution_code_name = "cangjie-plus";
    traits.distribution_version = "1.1-beta";
    traits.app_name = "rime.cangjie_plus";
    traits.min_log_level = 2;
    load<void (*)(Traits*)>("RimeSetup")(&traits);
    load<void (*)(Traits*)>("RimeInitialize")(&traits);
    initialized_ = true;
    if (load<int (*)(int)>("RimeStartMaintenance")(0))
      load<void (*)()>("RimeJoinMaintenanceThread")();
  }

  Response run(const Request& request) {
    Response reply;
    if (request.version != kProtocol) return reply;
    const size_t id = request.session;
    if (request.operation == Operation::Open) {
      const size_t created = create_();
      if (!created) return reply;
      if (!select_(created, "cangjie")) {
        destroy_(created);
        return reply;
      }
      sessions_.insert(created);
      option_(created, "ascii_mode", 0);
      option_(created, "prediction", 0);
      reply.session = created;
      reply.ok = 1;
      return reply;
    }
    if (!sessions_.contains(id)) return reply;
    reply.session = id;
    reply.ok = 1;
    if (request.operation == Operation::Close) {
      destroy_(id);
      sessions_.erase(id);
    } else if (request.operation == Operation::Clear) {
      clear_(id);
      reply.ascii_mode = !!get_option_(id, "ascii_mode");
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
  for (char key : std::string_view("hqi")) {
    auto reply = type(a, key);
    if (!reply.eaten || reply.commit[0]) return false;
  }
  auto result = type(a, ' ');
  if (std::wstring(result.commit) != L"我") return false;
  // Committed root hint must have blank label and no highlight bar.
  if (result.candidate_count != 1 || result.candidates[0].label[0] != L'\0' ||
      result.highlighted != -1) return false;

  // Wildcard + mouse select test on session b
  for (char key : std::string_view("yr*bn")) {
    auto reply = type(b, key, key == '*' ? kShift : 0);
    if (!reply.eaten || reply.commit[0]) return false;
    result = reply;
  }
  if (result.candidate_count < 2 || std::wstring(result.candidates[0].text) != L"贏") return false;
  auto clicked = run({kProtocol, Operation::Select, b, 0, 0});
  if (!clicked.ok || std::wstring(clicked.commit) != L"贏") return false;

  // Zhuyin lone ` must have blank label (no stray '.') and 〔反查倉頡字根〕
  auto zh = type(b, '`');
  if (zh.candidate_count != 1 || zh.candidates[0].label[0] != L'\0' ||
      std::wstring(zh.candidates[0].comment) != L"〔反查倉頡字根〕") return false;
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
