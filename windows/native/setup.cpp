#include "protocol.h"
#include <msctf.h>
#include <wrl/client.h>
#include <filesystem>
#include <iostream>
#include <string_view>

using Microsoft::WRL::ComPtr;
using namespace cangjie;
namespace {
std::wstring guid_string(REFGUID id) {
  wchar_t buffer[39]{};
  StringFromGUID2(id, buffer, ARRAYSIZE(buffer));
  return buffer;
}

std::wstring class_key() {
  return L"SOFTWARE\\Classes\\CLSID\\" + guid_string(kService);
}

const GUID kCategories[] = {
    GUID_TFCAT_TIP_KEYBOARD,
    GUID_TFCAT_TIPCAP_SYSTRAYSUPPORT,
    GUID_TFCAT_TIPCAP_IMMERSIVESUPPORT,
    GUID_TFCAT_TIPCAP_UIELEMENTENABLED,
    GUID_TFCAT_TIPCAP_INPUTMODECOMPARTMENT,
    GUID_TFCAT_TIPCAP_SECUREMODE,
    GUID_TFCAT_TIPCAP_COMLESS,
};

HRESULT remove_profile() {
  ComPtr<ITfInputProcessorProfileMgr> profiles;
  ComPtr<ITfCategoryMgr> categories;
  if (SUCCEEDED(CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_PPV_ARGS(&categories)))) {
    for (const auto& cat : kCategories)
      categories->UnregisterCategory(kService, cat, kService);
  }
  auto hr = CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                             IID_PPV_ARGS(&profiles));
  if (SUCCEEDED(hr)) hr = profiles->UnregisterProfile(kService, kLanguage, kProfile, 0);
  const LONG deleted = RegDeleteTreeW(HKEY_LOCAL_MACHINE, class_key().c_str());
  if (deleted != ERROR_SUCCESS && deleted != ERROR_FILE_NOT_FOUND)
    return HRESULT_FROM_WIN32(deleted);
  return hr;
}

HRESULT register_profile() {
  const auto folder = std::filesystem::path(module_path()).parent_path();
  const auto dll = (folder / L"CangjiePlusTip.dll").wstring();
  if (!std::filesystem::is_regular_file(dll)) return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);

  HKEY key = nullptr;
  const auto subkey = class_key() + L"\\InprocServer32";
  auto status = RegCreateKeyExW(HKEY_LOCAL_MACHINE, subkey.c_str(), 0, nullptr,
                               0, KEY_SET_VALUE, nullptr, &key, nullptr);
  if (status != ERROR_SUCCESS) return HRESULT_FROM_WIN32(status);
  status = RegSetValueExW(key, nullptr, 0, REG_SZ,
                          reinterpret_cast<const BYTE*>(dll.c_str()),
                          static_cast<DWORD>((dll.size() + 1) * sizeof(wchar_t)));
  constexpr wchar_t threading[] = L"Apartment";
  if (status == ERROR_SUCCESS)
    status = RegSetValueExW(key, L"ThreadingModel", 0, REG_SZ,
                            reinterpret_cast<const BYTE*>(threading), sizeof(threading));
  RegCloseKey(key);
  HRESULT hr = HRESULT_FROM_WIN32(status);
  ComPtr<ITfInputProcessorProfileMgr> profiles;
  if (SUCCEEDED(hr))
    hr = CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                          IID_PPV_ARGS(&profiles));
  if (SUCCEEDED(hr))
    hr = profiles->RegisterProfile(kService, kLanguage, kProfile, kName,
                                    static_cast<ULONG>(wcslen(kName)), dll.c_str(),
                                    static_cast<ULONG>(dll.size()), 0,
                                    nullptr, 0, FALSE, 0);
  ComPtr<ITfCategoryMgr> categories;
  if (SUCCEEDED(hr))
    hr = CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER,
                          IID_PPV_ARGS(&categories));
  if (SUCCEEDED(hr)) {
    for (const auto& cat : kCategories) {
      hr = categories->RegisterCategory(kService, cat, kService);
      if (FAILED(hr)) break;
    }
  }
  if (FAILED(hr)) remove_profile();
  return hr;
}

HRESULT enable_for_user(bool enable) {
  HMODULE input = LoadLibraryExW(L"input.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
  if (!input) return HRESULT_FROM_WIN32(GetLastError());
  auto install = reinterpret_cast<BOOL (WINAPI*)(LPCWSTR, DWORD)>(
      GetProcAddress(input, "InstallLayoutOrTip"));
  const auto identity = L"0x0404:" + guid_string(kService) + guid_string(kProfile);
  constexpr DWORD uninstall = 1;
  const bool ok = install && install(identity.c_str(), enable ? 0 : uninstall);
  FreeLibrary(input);
  return ok ? S_OK : E_FAIL;
}

HRESULT verify_profile() {
  ComPtr<ITfInputProcessorProfiles> profiles;
  auto hr = CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                             IID_PPV_ARGS(&profiles));
  BOOL enabled = FALSE;
  if (SUCCEEDED(hr)) hr = profiles->IsEnabledLanguageProfile(kService, kLanguage, kProfile, &enabled);
  if (FAILED(hr)) {
    std::cerr << "Cannot query whether the Windows input profile is enabled.\n";
    return hr;
  }
  if (!enabled) {
    std::cout << "Waiting for Windows to enable the Cangjie+ input profile.\n";
    return S_FALSE;
  }
  ComPtr<ITfTextInputProcessorEx> service;
  hr = CoCreateInstance(kService, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&service));
  if (FAILED(hr)) std::cerr << "Windows enabled the profile but could not load the Cangjie+ TSF DLL.\n";
  return hr;
}
}  // namespace

int wmain(int argc, wchar_t** argv) {
  if (argc != 2) return 2;
  const std::wstring_view command = argv[1];
  const auto com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  if (FAILED(com)) {
    std::cerr << "Cannot initialize Windows COM: 0x" << std::hex
              << static_cast<unsigned long>(com) << '\n';
    return 1;
  }
  HRESULT hr = E_INVALIDARG;
  if (command == L"--register") hr = register_profile();
  else if (command == L"--unregister") hr = remove_profile();
  else if (command == L"--enable") hr = enable_for_user(true);
  else if (command == L"--disable") hr = enable_for_user(false);
  else if (command == L"--verify") hr = verify_profile();
  CoUninitialize();
  if (command == L"--verify" && hr == S_FALSE) return kVerifyPending;
  if (FAILED(hr)) {
    std::cerr << "Cangjie+ setup failed: 0x" << std::hex << static_cast<unsigned long>(hr) << '\n';
    return 1;
  }
  std::cout << "OK\n";
  return 0;
}
