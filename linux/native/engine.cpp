#include "protocol.h"
#include <rime_api.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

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

constexpr size_t kThemeCount = 5;
constexpr const char* kThemeKeys[kThemeCount] = {
    "indigo-apricot", "amber-sky", "amber-sage", "navy-terracotta", "teal-champagne",
};
constexpr const char* kThemeDirs[kThemeCount] = {
    "cangjie-plus-indigo",
    "cangjie-plus-amber-sky",
    "cangjie-plus-amber-sage",
    "cangjie-plus-navy",
    "cangjie-plus-teal",
};
constexpr const char* kThemeNames[kThemeCount] = {
    "靛灰杏橘", "琥珀天藍", "琥珀鼠尾草", "海軍陶土橘", "松石香檳金",
};
constexpr uint32_t kFontSizeSteps[] = {14, 15, 16, 18, 20};
constexpr uint32_t kFontWeightSteps[] = {400, 700};

struct UiSettings {
  std::string font_face = "Noto Sans CJK TC";
  uint32_t font_size = 15;
  uint32_t font_weight = 700;
  int page_size = 5;
  uint32_t theme_id = 0;
  bool extended_charset = false;
  bool prediction = false;
  bool simplification = false;
};

uint32_t parse_theme_id(const std::string& val) {
  for (uint32_t i = 0; i < kThemeCount; ++i) {
    if (val == kThemeKeys[i] || val == kThemeDirs[i]) return i;
  }
  try {
    int n = std::stoi(val);
    if (n >= 0 && n < static_cast<int>(kThemeCount)) return static_cast<uint32_t>(n);
  } catch (...) {}
  return 0;
}

const char* font_weight_label(uint32_t w) {
  return w < 600 ? "標準" : "粗體";
}

uint32_t step_font_size(uint32_t cur, int delta) {
  constexpr int n = static_cast<int>(sizeof(kFontSizeSteps) / sizeof(kFontSizeSteps[0]));
  int idx = 1;  // default 15
  for (int i = 0; i < n; ++i) {
    if (kFontSizeSteps[i] == cur) { idx = i; break; }
    if (kFontSizeSteps[i] > cur) { idx = std::max(0, i - 1); break; }
  }
  return kFontSizeSteps[(idx + delta + n) % n];
}

uint32_t step_font_weight(uint32_t cur, int delta) {
  constexpr int n = static_cast<int>(sizeof(kFontWeightSteps) / sizeof(kFontWeightSteps[0]));
  int idx = (cur < 600) ? 0 : 1;
  return kFontWeightSteps[(idx + delta + n) % n];
}

fs::path classicui_conf_path() {
  if (const char* xdg = std::getenv("XDG_CONFIG_HOME"); xdg && xdg[0]) {
    return fs::path(xdg) / "fcitx5" / "conf" / "classicui.conf";
  }
  if (const char* home = std::getenv("HOME"); home && home[0]) {
    return fs::path(home) / ".config" / "fcitx5" / "conf" / "classicui.conf";
  }
  return {};
}

bool write_classicui_conf(const UiSettings& s, bool backup_if_new) {
  const fs::path conf = classicui_conf_path();
  if (conf.empty()) return false;
  std::error_code ec;
  fs::create_directories(conf.parent_path(), ec);
  if (backup_if_new && fs::is_regular_file(conf)) {
    const fs::path bak = conf.string() + ".cangjie-plus.bak";
    if (!fs::exists(bak)) fs::copy_file(conf, bak, ec);
  }

  std::vector<std::string> lines;
  if (fs::is_regular_file(conf)) {
    std::ifstream in(conf);
    std::string line;
    while (std::getline(in, line)) lines.push_back(line);
  }

  const uint32_t tid = s.theme_id < kThemeCount ? s.theme_id : 0;
  const char* weight_word = (s.font_weight >= 600) ? " Bold" : "";
  const std::string font_spec = s.font_face + weight_word + " " + std::to_string(s.font_size);

  const std::map<std::string, std::string> updates = {
      {"Vertical Candidate List", "True"},
      {"Theme", kThemeDirs[tid]},
      {"DarkTheme", kThemeDirs[tid]},
      {"UseDarkTheme", "True"},
      {"Font", font_spec},
  };

  std::map<std::string, bool> seen;
  std::vector<std::string> out;
  out.reserve(lines.size() + updates.size());
  for (const auto& line : lines) {
    const std::string t = trim_spaces(line);
    if (!t.empty() && t[0] != '#') {
      const auto eq = t.find('=');
      if (eq != std::string::npos) {
        const std::string key = trim_spaces(t.substr(0, eq));
        const auto it = updates.find(key);
        if (it != updates.end()) {
          out.push_back(key + "=" + it->second);
          seen[key] = true;
          continue;
        }
      }
    }
    out.push_back(line);
  }
  for (const auto& [k, v] : updates) {
    if (!seen[k]) out.push_back(k + "=" + v);
  }

  std::ofstream fout(conf, std::ios::trunc);
  if (!fout) return false;
  for (const auto& line : out) fout << line << '\n';
  return true;
}

void write_settings_ini(const fs::path& path, const UiSettings& s) {
  std::error_code ec;
  fs::create_directories(path.parent_path(), ec);
  std::ofstream out(path, std::ios::trunc);
  if (!out) return;
  const uint32_t tid = s.theme_id < kThemeCount ? s.theme_id : 0;
  out << "; 倉頡+ Linux 1.1 設定檔\n"
      << "; 可直接按 F4 在選單內即時調整，或手動編輯此檔\n"
      << "[ui]\n"
      << "; 候選窗字型名稱（例：Noto Sans CJK TC、WenQuanYi Micro Hei、Sans）\n"
      << "font_face=" << s.font_face << "\n"
      << "; 字體大小（pt，範圍 10 ~ 36，預設 15）\n"
      << "font_size=" << s.font_size << "\n"
      << "; 字重（400=標準、700=粗體）\n"
      << "font_weight=" << s.font_weight << "\n"
      << "; 每次顯示最多候選字數（範圍 5 ~ 9）\n"
      << "page_size=" << s.page_size << "\n"
      << "; 主題配色（indigo-apricot / amber-sky / amber-sage / navy-terracotta / teal-champagne）\n"
      << "theme=" << kThemeKeys[tid] << "\n"
      << "; 模式偏好（0=關 / 1=開，永久記憶）\n"
      << "extended_charset=" << (s.extended_charset ? 1 : 0) << "\n"
      << "prediction=" << (s.prediction ? 1 : 0) << "\n"
      << "simplification=" << (s.simplification ? 1 : 0) << "\n";
}

UiSettings parse_settings_ini(const fs::path& path) {
  UiSettings s;
  std::ifstream in(path);
  if (!in) return s;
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
    if (val.empty()) continue;
    if (key == "font_face") {
      s.font_face = val;
    } else if (key == "font_size") {
      try { s.font_size = static_cast<uint32_t>(std::clamp(std::stoi(val), 10, 36)); } catch (...) {}
    } else if (key == "font_weight") {
      try { s.font_weight = static_cast<uint32_t>(std::clamp(std::stoi(val), 100, 900)); } catch (...) {}
    } else if (key == "page_size") {
      try { s.page_size = std::clamp(std::stoi(val), 1, kMaxCandidates); } catch (...) {}
    } else if (key == "theme") {
      s.theme_id = parse_theme_id(val);
    } else if (key == "extended_charset") {
      s.extended_charset = (val == "1" || val == "true" || val == "True");
    } else if (key == "prediction") {
      s.prediction = (val == "1" || val == "true" || val == "True");
    } else if (key == "simplification") {
      s.simplification = (val == "1" || val == "true" || val == "True");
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

bool sync_shared_to_user(const fs::path& shared, const fs::path& user) {
  fs::create_directories(user);
  const fs::path marker = user / ".cangjie_plus_version";
  std::string wanted_stamp = kVersion;
  {
    std::error_code ec;
    const auto dict_file = shared / "cangjie_trad13053.dict.yaml";
    const auto sz = fs::file_size(dict_file, ec);
    const auto mt = fs::last_write_time(dict_file, ec).time_since_epoch().count();
    wanted_stamp += "|" + std::to_string(sz) + "|" + std::to_string(mt);
  }
  std::string installed_stamp;
  if (fs::is_regular_file(marker)) {
    std::ifstream in(marker);
    std::getline(in, installed_stamp);
  }
  const bool refresh = (installed_stamp != wanted_stamp);
  const auto opts = refresh
                        ? (fs::copy_options::recursive | fs::copy_options::overwrite_existing)
                        : (fs::copy_options::recursive | fs::copy_options::skip_existing);
  fs::copy(shared, user, opts);
  if (refresh) {
    std::error_code ec;
    fs::remove_all(user / "build", ec);
    std::ofstream out(marker);
    out << wanted_stamp << '\n';
  }
  return refresh;
}

class Engine {
 public:
  ~Engine() {
    if (initialized_ && api_) {
      for (const auto& [cid, info] : sessions_) api_->destroy_session(info.rime_id);
      api_->finalize();
    }
  }

  void set_persist(bool persist) { persist_ = persist; }

  void start(const fs::path& shared, const fs::path& user) {
    if (!fs::is_regular_file(shared / "cangjie.custom.yaml")) {
      throw std::runtime_error("Missing bundled Cangjie+ Rime scheme in: " + shared.string());
    }
    shared_str_ = shared.string();
    user_dir_ = user;
    user_str_ = user.string();
    ini_path_ = user.parent_path() / "settings.ini";
    theme_marker_ = user.parent_path() / ".theme_initialized_v113";

    const bool bundle_refreshed = sync_shared_to_user(shared, user);
    if (persist_) {
      if (!fs::is_regular_file(ini_path_)) write_settings_ini(ini_path_, UiSettings{});
      reload_settings_if_changed(true);
      if (!fs::is_regular_file(theme_marker_)) {
        if (write_classicui_conf(settings_, true)) {
          std::ofstream mk(theme_marker_);
          mk << kVersion << '\n';
          pending_ui_reload_ = true;
        }
      }
    }
    const bool page_size_changed =
        apply_page_size_to_custom_yaml(user / "cangjie.custom.yaml", settings_.page_size);

    api_ = rime_get_api();
    if (!api_) throw std::runtime_error("Failed to acquire librime API");

    RIME_STRUCT(RimeTraits, traits);
    fill_traits(traits);

    api_->setup(&traits);
    api_->initialize(&traits);
    initialized_ = true;
    if (api_->start_maintenance((bundle_refreshed || page_size_changed) ? True : False)) {
      api_->join_maintenance_thread();
    }
  }

  Response run(const Request& req) {
    Response reply{};
    if (req.version != kProtocol || !api_) return reply;
    if (persist_) reload_settings_if_changed(false);

    const uint64_t client_id = req.session;
    if (req.operation == Operation::Open) {
      const RimeSessionId created = api_->create_session();
      if (!created) return reply;
      if (!api_->select_schema(created, "cangjie")) {
        api_->destroy_session(created);
        return reply;
      }
      const uint64_t handle = next_client_id_++;
      sessions_[handle] = {created, false, 0};
      api_->set_option(created, "ascii_mode", False);
      api_->set_option(created, "extended_charset", settings_.extended_charset ? True : False);
      api_->set_option(created, "prediction", settings_.prediction ? True : False);
      api_->set_option(created, "simplification", settings_.simplification ? True : False);
      reply.session = handle;
      reply.ok = 1;
      reply.ascii_mode = api_->get_option(created, "ascii_mode") ? 1 : 0;
      reply.theme_id = settings_.theme_id;
      if (pending_ui_reload_) {
        reply.ui_changed = 1;
        pending_ui_reload_ = false;
      }
      return reply;
    }

    const auto it = sessions_.find(client_id);
    if (it == sessions_.end()) return reply;
    SessionInfo& info = it->second;
    const RimeSessionId id = info.rime_id;
    reply.session = client_id;
    reply.ok = 1;
    reply.theme_id = settings_.theme_id;

    switch (req.operation) {
      case Operation::Close:
        api_->destroy_session(id);
        sessions_.erase(it);
        break;
      case Operation::Clear:
        info.menu_open = false;
        api_->clear_composition(id);
        reply.ascii_mode = api_->get_option(id, "ascii_mode") ? 1 : 0;
        break;
      case Operation::Key: {
        const bool released = (req.modifiers & kRelease) != 0;
        if (req.key == 0xffc1) {  // F4 toggles our single-layer settings menu
          if (released) {
            reply.eaten = 1;
            if (info.menu_open) fill_f4_menu(info, reply);
            else reply.ascii_mode = api_->get_option(id, "ascii_mode") ? 1 : 0;
            return reply;
          }
          api_->clear_composition(id);
          info.menu_open = !info.menu_open;
          reply.eaten = 1;
          if (info.menu_open) {
            info.menu_cursor = 0;
            fill_f4_menu(info, reply);
          } else {
            reply.ascii_mode = api_->get_option(id, "ascii_mode") ? 1 : 0;
          }
          return reply;
        }
        if (info.menu_open) {
          reply.eaten = 1;
          if (released) {
            fill_f4_menu(info, reply);
            return reply;
          }
          if (req.key == 0xff1b) {  // Esc
            info.menu_open = false;
            reply.ascii_mode = api_->get_option(id, "ascii_mode") ? 1 : 0;
          } else if (req.key == 0xff52) {  // Up
            info.menu_cursor = (info.menu_cursor + 6) % 7;
            fill_f4_menu(info, reply);
          } else if (req.key == 0xff54) {  // Down
            info.menu_cursor = (info.menu_cursor + 1) % 7;
            fill_f4_menu(info, reply);
          } else if (req.key == 0xff51) {  // Left
            activate_f4_item(info, info.menu_cursor, -1, reply);
          } else if (req.key == 0xff53) {  // Right
            activate_f4_item(info, info.menu_cursor, +1, reply);
          } else if (req.key == 0xff0d || req.key == 0xff8d || req.key == ' ') {
            activate_f4_item(info, info.menu_cursor, +1, reply);
          } else if (req.key >= '1' && req.key <= '7') {
            activate_f4_item(info, req.key - '1', +1, reply);
          } else if (req.key >= 0xffb1 && req.key <= 0xffb7) {
            activate_f4_item(info, req.key - 0xffb1, +1, reply);
          } else {
            fill_f4_menu(info, reply);
          }
          return reply;
        }
        reply.eaten = api_->process_key(id, req.key, req.modifiers) ? 1 : 0;
        fill_state(id, reply);
        break;
      }
      case Operation::Select:
        if (info.menu_open) {
          if (req.key >= 0 && req.key < 7) {
            activate_f4_item(info, req.key, +1, reply);
          } else {
            reply.eaten = 1;
            fill_f4_menu(info, reply);
          }
          return reply;
        }
        if (req.key >= 0 && req.key < kMaxCandidates) {
          reply.eaten = api_->select_candidate_on_current_page(
                            id, static_cast<size_t>(req.key))
                            ? 1
                            : 0;
        }
        fill_state(id, reply);
        break;
      case Operation::ToggleAscii: {
        info.menu_open = false;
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
  struct SessionInfo {
    RimeSessionId rime_id = 0;
    bool menu_open = false;
    int menu_cursor = 0;
  };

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

  void persist_settings(bool update_classicui) {
    if (!persist_) return;
    write_settings_ini(ini_path_, settings_);
    struct stat st{};
    if (stat(ini_path_.c_str(), &st) == 0) {
      ini_mtime_ = st.st_mtim;
      has_ini_mtime_ = true;
    }
    if (update_classicui) {
      write_classicui_conf(settings_, false);
    }
  }

  void sync_mode_options_all_sessions() {
    for (const auto& [cid, info] : sessions_) {
      api_->set_option(info.rime_id, "extended_charset", settings_.extended_charset ? True : False);
      api_->set_option(info.rime_id, "prediction", settings_.prediction ? True : False);
      api_->set_option(info.rime_id, "simplification", settings_.simplification ? True : False);
    }
  }

  void fill_f4_menu(const SessionInfo& info, Response& reply) const {
    reply.ascii_mode = api_->get_option(info.rime_id, "ascii_mode") ? 1 : 0;
    reply.composing = 0;
    reply.candidate_count = 8;
    reply.highlighted = std::clamp(info.menu_cursor, 0, 6);
    reply.theme_id = settings_.theme_id;

    auto set_row = [&](int i, const char* label, const std::string& text,
                       const std::string& comment) {
      copy_str(reply.candidates[i].label, label);
      copy_str(reply.candidates[i].text, text);
      copy_str(reply.candidates[i].comment, comment);
    };

    const uint32_t tid = settings_.theme_id < kThemeCount ? settings_.theme_id : 0;
    set_row(0, "1", "字庫模式",
            settings_.extended_charset ? "擴充　［切換 → 常用］" : "常用　［切換 → 擴充］");
    set_row(1, "2", "聯想詞　",
            settings_.prediction ? "開啟　［切換 → 關閉］" : "關閉　［切換 → 開啟］");
    set_row(2, "3", "候選字數",
            "◀ " + std::to_string(settings_.page_size) + " 字 ▶");
    set_row(3, "4", "字體大小",
            "◀ " + std::to_string(settings_.font_size) + " pt ▶");
    set_row(4, "5", "字體粗細",
            std::string("◀ ") + font_weight_label(settings_.font_weight) + " ▶");
    set_row(5, "6", "主題配色",
            std::string("◀ ") + kThemeNames[tid] + " ▶");
    set_row(6, "7", "繁簡輸出",
            settings_.simplification ? "簡體　［切換 → 繁體］" : "繁體　［切換 → 簡體］");
    set_row(7, "", "", "［數字/Enter 切換，←/→ 調整，Esc 關閉］");
  }

  void activate_f4_item(SessionInfo& info, int item, int delta, Response& reply) {
    info.menu_cursor = std::clamp(item, 0, 6);
    bool ui_changed = false;

    switch (info.menu_cursor) {
      case 0:
        settings_.extended_charset = !settings_.extended_charset;
        sync_mode_options_all_sessions();
        persist_settings(false);
        break;
      case 1:
        settings_.prediction = !settings_.prediction;
        sync_mode_options_all_sessions();
        persist_settings(false);
        break;
      case 2: {
        constexpr int kMinPage = 5;
        constexpr int kCount = 5;
        const int cur = std::clamp(settings_.page_size, kMinPage, 9) - kMinPage;
        settings_.page_size = kMinPage + ((cur + delta + kCount) % kCount);
        persist_settings(false);
        if (persist_ &&
            apply_page_size_to_custom_yaml(user_dir_ / "cangjie.custom.yaml", settings_.page_size)) {
          redeploy_for_page_size();
        }
        break;
      }
      case 3:
        settings_.font_size = step_font_size(settings_.font_size, delta);
        persist_settings(true);
        ui_changed = true;
        break;
      case 4:
        settings_.font_weight = step_font_weight(settings_.font_weight, delta);
        persist_settings(true);
        ui_changed = true;
        break;
      case 5:
        settings_.theme_id = static_cast<uint32_t>(
            (static_cast<int>(settings_.theme_id) + delta + static_cast<int>(kThemeCount)) %
            static_cast<int>(kThemeCount));
        persist_settings(true);
        ui_changed = true;
        break;
      case 6:
        settings_.simplification = !settings_.simplification;
        sync_mode_options_all_sessions();
        persist_settings(false);
        break;
    }

    reply.eaten = 1;
    reply.ui_changed = ui_changed ? 1 : 0;
    reply.theme_id = settings_.theme_id;
    fill_f4_menu(info, reply);
  }

  void redeploy_for_page_size() {
    struct SavedOpts {
      Bool ascii_mode, full_shape, ascii_punct;
      bool menu_open;
      int menu_cursor;
    };
    std::vector<std::pair<uint64_t, SavedOpts>> saved;
    saved.reserve(sessions_.size());
    for (const auto& [client_id, info] : sessions_) {
      saved.push_back({client_id, {
          api_->get_option(info.rime_id, "ascii_mode"),
          api_->get_option(info.rime_id, "full_shape"),
          api_->get_option(info.rime_id, "ascii_punct"),
          info.menu_open,
          info.menu_cursor,
      }});
      api_->destroy_session(info.rime_id);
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
      api_->set_option(created, "extended_charset", settings_.extended_charset ? True : False);
      api_->set_option(created, "prediction", settings_.prediction ? True : False);
      api_->set_option(created, "simplification", settings_.simplification ? True : False);
      api_->set_option(created, "full_shape", opts.full_shape);
      api_->set_option(created, "ascii_punct", opts.ascii_punct);
      sessions_[client_id] = {created, opts.menu_open, opts.menu_cursor};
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
    const UiSettings old = settings_;
    settings_ = parse_settings_ini(ini_path_);
    if (initialized_) {
      if (settings_.extended_charset != old.extended_charset ||
          settings_.prediction != old.prediction ||
          settings_.simplification != old.simplification) {
        sync_mode_options_all_sessions();
      }
      if (settings_.page_size != old.page_size) {
        if (apply_page_size_to_custom_yaml(user_dir_ / "cangjie.custom.yaml", settings_.page_size)) {
          redeploy_for_page_size();
        }
      }
      if (settings_.font_face != old.font_face || settings_.font_size != old.font_size ||
          settings_.font_weight != old.font_weight || settings_.theme_id != old.theme_id) {
        write_classicui_conf(settings_, false);
        pending_ui_reload_ = true;
      }
    }
  }

  void fill_state(RimeSessionId id, Response& reply) {
    reply.ascii_mode = api_->get_option(id, "ascii_mode") ? 1 : 0;
    reply.theme_id = settings_.theme_id;
    if (pending_ui_reload_) {
      reply.ui_changed = 1;
      pending_ui_reload_ = false;
    }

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
  bool persist_ = true;
  bool pending_ui_reload_ = false;
  uint64_t next_client_id_ = 1;
  std::map<uint64_t, SessionInfo> sessions_;
  std::string shared_str_;
  std::string user_str_;
  fs::path user_dir_;
  fs::path ini_path_;
  fs::path theme_marker_;
  timespec ini_mtime_{};
  bool has_ini_mtime_ = false;
  std::chrono::steady_clock::time_point last_ini_check_{};
  UiSettings settings_{};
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

  // 2b. Taiwan frequency duplicate sort check: yhmbc -> 1 頻, 2 顏
  Response yhmbc{};
  for (char ch : std::string_view("yhmbc")) yhmbc = type(b, ch);
  if (yhmbc.candidate_count < 2 || std::string(yhmbc.candidates[0].text) != "頻" ||
      std::string(yhmbc.candidates[1].text) != "顏") {
    std::cerr << "FAIL: yhmbc Taiwan duplicate sort mismatch\n";
    return false;
  }
  type(b, 0xff1b);  // Escape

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

  // 4. Custom single-layer F4 menu (7 items + 1 hint; theme live cycle & Esc close)
  auto f4 = type(b, 0xffc1);
  if (f4.candidate_count != 8 || std::string(f4.candidates[0].text) != "字庫模式" ||
      std::string(f4.candidates[5].text) != "主題配色" ||
      std::string(f4.candidates[6].text) != "繁簡輸出") {
    std::cerr << "FAIL: F4 menu structure mismatch\n";
    return false;
  }
  const uint32_t orig_theme = f4.theme_id;
  auto f4_next = type(b, '6');
  if (f4_next.candidate_count != 8 || f4_next.theme_id == orig_theme || !f4_next.ui_changed) {
    std::cerr << "FAIL: F4 theme cycle failed\n";
    return false;
  }
  auto f4_back = type(b, 0xff51);  // Left arrow back
  if (f4_back.theme_id != orig_theme) {
    std::cerr << "FAIL: F4 Left arrow restore failed\n";
    return false;
  }
  auto f4_closed = type(b, 0xff1b);  // Esc
  if (f4_closed.candidate_count != 0) {
    std::cerr << "FAIL: F4 Esc close failed\n";
    return false;
  }

  // 5. ToggleAscii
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
      std::cout << "PASS: hqi, yr*bn, click select, Zhuyin lookup, F4 menu, and mode toggle through IPC\n";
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
        return 0;
      }
      signal(SIGPIPE, SIG_IGN);
      struct sigaction sa{};
      sa.sa_handler = handle_signal;
      sigemptyset(&sa.sa_mask);
      sa.sa_flags = 0;
      sigaction(SIGINT, &sa, nullptr);
      sigaction(SIGTERM, &sa, nullptr);
    }

    Engine engine;
    if (self_test) engine.set_persist(false);
    engine.start(shared_dir, user_dir);

    if (self_test) {
      if (!run_self_test([&](const Request& req) { return engine.run(req); })) {
        throw std::runtime_error("In-process self-test failed");
      }
      std::cout << "PASS: independent Rime sessions, hqi, yr*bn, click select, Zhuyin lookup, F4 menu, and mode toggle\n";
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
