// Minotaur Arcade Volume 1 - 4K launcher mod (d3d11.dll next to MinotaurArcade.exe).
//
// Forwards every d3d11.dll export unchanged to the real one in System32 (that is only how the mod gets loaded;
// it hooks nothing in Direct3D - the Steam overlay hooks the swap chain, and two hooks there recursed into a
// stack overflow), and:
//  1. Lists every display mode: the launcher walks only the first 256 modes DXGI reports (sorted small to large),
//     so on a TV with more than 256 the 4K modes never appear and fullscreen fell back to 2048x1536 (4:3,
//     stretched). The limit belongs to the launcher's 256-line text table: one byte in memory moves the check
//     there (cmp r14d, 0x100 -> cmp r13d, 0x100 at RVA 0x101E10), only if the bytes are exactly as expected.
//  2. Skips the launcher: presses "Start Normal" (the mode chosen last time). Hold Shift until the launcher
//     appears to get it as usual.
//  3. Starts fullscreen: once the game window is up, sends it F1 (its own fullscreen key, a WM_KEYDOWN in its
//     window procedure) and checks that the window then covers the monitor; tries up to 4 times.
//  Gridrunner Collection (2026-12-05): gr2018_launch.txt (../launch_choice.h, shared with opengl32.dll) sets the
//  mode list, a fullscreen box if the dialog has one, and presses its VR button instead when asked; F1 is skipped
//  for fullscreen = 0 and for VR. ../dualsense_glfw.h: the DualSense added to GLFW's pad list.
// Log: %TEMP%\MinotaurArcade4K.log.

#include <windows.h>

#include <cstdio>
#include <cstring>

extern "C" void* g_real[51] = {};
static const char* const kNames[] = {
#include "names.inc"
};

static FILE* g_log = nullptr;
static void Log(const char* format, ...) {
  if (!g_log)
    return;
  SYSTEMTIME t;
  GetLocalTime(&t);
  fprintf(g_log, "%02d:%02d:%02d.%03d [%lu] ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, GetCurrentProcessId());
  va_list args;
  va_start(args, format);
  vfprintf(g_log, format, args);
  va_end(args);
  fputc('\n', g_log);
  fflush(g_log);
}

#include "../hide_cursor.h"   // (Gridrunner Collection: the mouse pointer hidden over the game)

// ---- 1. the mode list ---------------------------------------------------------------------------------------

static void PatchModeList() {
  constexpr DWORD kRva = 0x101E10;
  const BYTE original[] = {0x41, 0x81, 0xFE, 0x00, 0x01, 0x00, 0x00};  // cmp r14d, 0x100
  const BYTE patched[] = {0x41, 0x81, 0xFD, 0x00, 0x01, 0x00, 0x00};   // cmp r13d, 0x100
  BYTE* base = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
  // (Gridrunner Collection: only read there if the program's image reaches that far - loaded into anything else,
  // e.g. a small tool, the read faulted.)
  const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
  const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
  if (nt->OptionalHeader.SizeOfImage < kRva + sizeof(original)) {
    Log("mode list: not the game's program - left alone");
    return;
  }
  BYTE* code = base + kRva;
  if (memcmp(code, patched, sizeof(patched)) == 0) {
    Log("mode list: already patched in the exe");
    return;
  }
  if (memcmp(code, original, sizeof(original)) != 0) {
    Log("mode list: unexpected code (a different game version?) - left alone");
    return;
  }
  DWORD old;
  if (VirtualProtect(code + 2, 1, PAGE_EXECUTE_READWRITE, &old)) {
    code[2] = 0xFD;
    VirtualProtect(code + 2, 1, old, &old);
    FlushInstructionCache(GetCurrentProcess(), code, sizeof(patched));
    Log("mode list: all display modes listed");
  }
}

// ---- 2. and 3. the launcher and fullscreen ------------------------------------------------------------------

// A visible top-level window of this process with the given class (and, for the launcher, its button).
struct Found {
  const wchar_t* cls;
  HWND window = nullptr;
};
static HWND FindOwnWindow(const wchar_t* cls) {
  Found found{cls};
  EnumWindows(
      [](HWND window, LPARAM l) -> BOOL {
        auto* f = reinterpret_cast<Found*>(l);
        DWORD pid = 0;
        GetWindowThreadProcessId(window, &pid);
        wchar_t name[64] = {};
        GetClassNameW(window, name, 64);
        if (pid == GetCurrentProcessId() && wcscmp(name, f->cls) == 0 && IsWindowVisible(window))
          f->window = window;
        return f->window == nullptr;
      },
      reinterpret_cast<LPARAM>(&found));
  return found.window;
}

static bool ShiftHeld() {
  return (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
}

static bool CoversMonitor(HWND window) {
  RECT r;
  MONITORINFO m{sizeof(m)};
  if (!GetWindowRect(window, &r) || !GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &m))
    return false;
  return r.left <= m.rcMonitor.left && r.top <= m.rcMonitor.top && r.right >= m.rcMonitor.right &&
         r.bottom >= m.rcMonitor.bottom;
}

#include "../launch_choice.h"
#include "../dualsense_glfw.h"

static DWORD WINAPI Run(LPVOID shift_at_start) {
  // the launcher (up to 30 s)
  HWND start_normal = nullptr;
  for (int i = 0; i < 600 && !start_normal; ++i) {
    if (HWND dialog = FindOwnWindow(L"#32770"))
      start_normal = FindWindowExW(dialog, nullptr, L"Button", L"Start Normal");
    if (!start_normal)
      Sleep(50);
  }
  if (!start_normal) {
    Log("launcher: not found");
    return 0;
  }
  Sleep(150);  // let it finish filling the mode list (it selects the saved mode)
  if (shift_at_start || ShiftHeld()) {
    Log("launcher: Shift held - left for you");
    return 0;
  }
  HWND dialog = GetParent(start_normal);
  const launch_choice::Choice choice = launch_choice::Read();
  const bool has_box = launch_choice::Apply(dialog, choice);
  HWND start = launch_choice::StartButton(dialog, start_normal, choice);
  PostMessageW(start, BM_CLICK, 0, 0);
  wchar_t label[64] = {};
  GetWindowTextW(start, label, 64);
  Log("launcher: pressed %ls", label);
  if (start != start_normal || choice.fullscreen == 0 || (has_box && choice.fullscreen == 1)) {
    Log("fullscreen: left to the game (%s)", start != start_normal ? "VR" : choice.fullscreen == 0 ? "a window asked for"
                                                                                                   : "its own box");
    return 0;
  }

  // the game window (up to 60 s), then F1 until it covers the monitor
  HWND game = nullptr;
  for (int i = 0; i < 1200 && !game; ++i) {
    game = FindOwnWindow(L"OVRAppWindow");
    if (!game)
      Sleep(50);
  }
  if (!game) {
    Log("fullscreen: game window not found");
    return 0;
  }
  Sleep(1500);  // the F1 handler does nothing until the game has set up its display
  for (int attempt = 1; attempt <= 4; ++attempt) {
    if (CoversMonitor(game)) {
      Log("fullscreen: on");
      return 0;
    }
    PostMessageW(game, WM_KEYDOWN, VK_F1, 0x003B0001);
    PostMessageW(game, WM_KEYUP, VK_F1, 0xC03B0001);
    Log("fullscreen: sent F1 (try %d)", attempt);
    Sleep(3000);  // a mode switch takes a moment; checking sooner could toggle it back
  }
  Log(CoversMonitor(game) ? "fullscreen: on" : "fullscreen: still windowed - giving up");
  return 0;
}

BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID) {
  if (reason == DLL_PROCESS_ATTACH) {
    wchar_t path[MAX_PATH];
    GetSystemDirectoryW(path, MAX_PATH);
    wcscat_s(path, L"\\d3d11.dll");
    HMODULE real = LoadLibraryW(path);
    for (int i = 0; i < 51; ++i)
      g_real[i] = real ? (void*)GetProcAddress(real, kNames[i]) : nullptr;

    wchar_t log_path[MAX_PATH];
    GetTempPathW(MAX_PATH, log_path);
    wcscat_s(log_path, L"MinotaurArcade4K.log");
    g_log = _wfopen(log_path, L"a");
    Log("Minotaur Arcade 4K mod loaded");
    dualsense_glfw::Patch();   // (before the game's glfwInit reads the pad list)
    StartHideCursor();

    PatchModeList();
    const bool shift = ShiftHeld();
    if (HANDLE thread = CreateThread(nullptr, 0, Run, reinterpret_cast<LPVOID>(shift ? 1 : 0), 0, nullptr))
      CloseHandle(thread);
  }
  return TRUE;
}
