// Native sound bridge for the Cangjie invalid-code notification.
// Loaded once by librime-lua; each call starts cj_error.wav asynchronously.
#define UNICODE
#define _UNICODE

#include <windows.h>
#include <mmsystem.h>
#include <wchar.h>

#pragma comment(lib, "winmm.lib")

static HMODULE sound_module = NULL;

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved) {
  (void)reserved;
  if (reason == DLL_PROCESS_ATTACH) {
    sound_module = instance;
    DisableThreadLibraryCalls(instance);
  }
  return TRUE;
}

__declspec(dllexport) int cj_play_error_sound(void* lua_state) {
  wchar_t sound_path[32768];
  DWORD length;
  wchar_t* separator;
  size_t remaining;

  (void)lua_state;

  length = GetModuleFileNameW(sound_module, sound_path, ARRAYSIZE(sound_path));
  if (length == 0 || length >= ARRAYSIZE(sound_path)) {
    return 0;
  }

  separator = wcsrchr(sound_path, L'\\');
  if (separator == NULL) {
    return 0;
  }

  ++separator;
  remaining = ARRAYSIZE(sound_path) - (size_t)(separator - sound_path);
  if (wcscpy_s(separator, remaining, L"cj_error.wav") != 0) {
    return 0;
  }

  PlaySoundW(sound_path, NULL, SND_FILENAME | SND_NODEFAULT | SND_ASYNC);
  return 0;
}
