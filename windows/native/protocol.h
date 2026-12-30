#pragma once
#include <windows.h>
#include <sddl.h>
#include <cstdint>
#include <string>
#include <vector>

namespace cangjie {
constexpr wchar_t kName[] = L"倉頡+";
constexpr wchar_t kDataFolder[] = L"CangjiePlus";
constexpr wchar_t kVersion[] = L"1.1-beta3";
constexpr CLSID kService = {0xe7c64a1a, 0x5a47, 0x4d91, {0x94,0x15,0x2f,0xa9,0xa4,0x27,0x66,0x85}};
constexpr GUID kProfile = {0xc51930d2, 0x6dbb, 0x4c8d, {0x8f,0x16,0x6d,0x75,0x4c,0x2d,0x4e,0xf0}};
constexpr LANGID kLanguage = 0x0404;  // Traditional Chinese (Taiwan)
constexpr int kShift = 1;
constexpr int kLock = 2;
constexpr int kControl = 4;
constexpr int kAlt = 8;
constexpr int kRelease = 1 << 30;
constexpr uint32_t kProtocol = 5;
constexpr int kVerifyPending = 3;
constexpr int kMaxCandidates = 9;

enum class Operation : uint32_t { Open, Key, Clear, Close, Select, ToggleAscii };

struct CandidateItem {
  wchar_t label[16]{};
  wchar_t text[128]{};
  wchar_t comment[128]{};
};

struct Request {
  uint32_t version = kProtocol;
  Operation operation{};
  uint64_t session = 0;
  int key = 0;
  int modifiers = 0;
};

struct Response {
  uint32_t version = kProtocol;
  uint32_t ok = 0;
  uint64_t session = 0;
  uint32_t eaten = 0;
  uint32_t composing = 0;
  uint32_t ascii_mode = 0;
  uint32_t candidate_count = 0;
  int32_t highlighted = -1;
  uint32_t font_size = 16;
  uint32_t font_weight = 700;
  uint32_t theme_id = 0;
  wchar_t font_face[64]{};
  wchar_t commit[1024]{};
  wchar_t preview[256]{};
  CandidateItem candidates[kMaxCandidates]{};
};

inline std::wstring current_user_sid() {
  HANDLE token = nullptr;
  if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return {};
  DWORD size = 0;
  GetTokenInformation(token, TokenUser, nullptr, 0, &size);
  std::vector<BYTE> buffer(size);
  std::wstring sid;
  if (size && GetTokenInformation(token, TokenUser, buffer.data(), size, &size)) {
    LPWSTR text = nullptr;
    auto* user = reinterpret_cast<TOKEN_USER*>(buffer.data());
    if (ConvertSidToStringSidW(user->User.Sid, &text)) {
      sid = text;
      LocalFree(text);
    }
  }
  CloseHandle(token);
  return sid;
}

inline std::wstring pipe_name() {
  DWORD session = 0;
  const auto sid = current_user_sid();
  if (sid.empty() || !ProcessIdToSessionId(GetCurrentProcessId(), &session)) return {};
  return L"\\\\.\\pipe\\CangjiePlus-v5-" + sid + L"-" + std::to_wstring(session);
}

inline bool exchange(const std::wstring& pipe, Request request, Response& response,
                     DWORD wait_ms = 50) {
  if (pipe.empty()) return false;
  DWORD received = 0;
  return CallNamedPipeW(pipe.c_str(), &request, sizeof(request), &response,
                        sizeof(response), &received, wait_ms) &&
         received == sizeof(response) && response.version == kProtocol && response.ok;
}

inline std::wstring module_path(HMODULE module = nullptr) {
  wchar_t path[32768];
  DWORD size = GetModuleFileNameW(module, path, ARRAYSIZE(path));
  return size > 0 && size < ARRAYSIZE(path) ? std::wstring(path, size) : std::wstring();
}
}  // namespace cangjie
