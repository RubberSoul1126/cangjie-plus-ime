// Native sound bridge for the Cangjie invalid-code notification.
// Resolve the WAV path on the first call and play it asynchronously.
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>
#include <mmsystem.h>
#include <wchar.h>

#pragma comment(lib, "winmm.lib")

static HMODULE sound_module = NULL;
static INIT_ONCE path_init_once = INIT_ONCE_STATIC_INIT;
static wchar_t sound_path[32768];
static BOOL path_ready = FALSE;

static BOOL CALLBACK init_sound_path(PINIT_ONCE once, PVOID parameter, PVOID* context) {
  DWORD length;
  wchar_t* separator;
  size_t remaining;

  (void)once;
  (void)parameter;
  (void)context;

  // If the path cannot be resolved, keep the notification silent until the DLL reloads.
  if (sound_module == NULL) {
    return TRUE;
  }

  length = GetModuleFileNameW(sound_module, sound_path, ARRAYSIZE(sound_path));
  if (length == 0 || length >= ARRAYSIZE(sound_path)) {
    return TRUE;
  }

  separator = wcsrchr(sound_path, L'\\');
  if (separator == NULL) {
    return TRUE;
  }

  ++separator;
  remaining = ARRAYSIZE(sound_path) - (size_t)(separator - sound_path);
  path_ready = wcscpy_s(separator, remaining, L"cj_error.wav") == 0;
  return TRUE;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved) {
  (void)reserved;
  if (reason == DLL_PROCESS_ATTACH) {
    sound_module = instance;
  }
  return TRUE;
}

__declspec(dllexport) int cj_play_error_sound(void* lua_state) {
  (void)lua_state;

  if (!InitOnceExecuteOnce(&path_init_once, init_sound_path, NULL, NULL) || !path_ready) {
    return 0;
  }

  PlaySoundW(sound_path, NULL, SND_FILENAME | SND_NODEFAULT | SND_ASYNC);
  return 0;
}
