// hide_cursor.h - Gridrunner Collection, for both Minotaur Arcade mods (d3d11.dll, opengl32.dll): the mouse pointer
// hidden over the game (owner 2026-12-01: "the mouse appears over the game window"). The game never hides it. A
// thread waits for the game's window (the OpenGL beta's GLFW30, the DirectX 11 version's OVRAppWindow - a visible
// top-level window of this process) and subclasses it: WM_SETCURSOR over the picture sets no cursor while the mouse
// has been still for 2 s (moving it shows the pointer again, as the collection's own games do); a 250 ms timer, set
// from the window's own thread on its first message, hides it once the 2 s are up. Elsewhere (title bar, borders,
// other windows) the cursor is left alone. Include once per DLL, after its Log(); start with StartHideCursor().
#pragma once

#include <windows.h>

namespace hide_cursor {

constexpr UINT_PTR kTimer = 0x4D41;   // ("MA")
constexpr DWORD kIdleMs = 2000;
static WNDPROC g_old = nullptr;
static HWND g_window = nullptr;
static DWORD g_moved = 0;     // GetTickCount of the last real mouse movement over the window
static POINT g_last{-1, -1};
static bool g_timer = false;

static bool Idle() { return GetTickCount() - g_moved >= kIdleMs; }

static bool OverPicture(HWND w) {
  POINT p;
  if (!GetCursorPos(&p) || WindowFromPoint(p) != w) return false;
  ScreenToClient(w, &p);
  RECT c;
  return GetClientRect(w, &c) && PtInRect(&c, p);
}

static LRESULT CALLBACK Proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
  if (!g_timer) g_timer = SetTimer(w, kTimer, 250, nullptr) != 0;   // (the window's own thread)
  switch (msg) {
    case WM_MOUSEMOVE: {
      POINT p{(short)LOWORD(lp), (short)HIWORD(lp)};
      if (p.x != g_last.x || p.y != g_last.y) {   // (a real move, not a repeat for the same place)
        if (g_last.x != -1) g_moved = GetTickCount();
        g_last = p;
      }
      break;
    }
    case WM_SETCURSOR:
      if (LOWORD(lp) == HTCLIENT && Idle()) {
        SetCursor(nullptr);
        return TRUE;
      }
      break;
    case WM_TIMER:
      if (wp == kTimer) {
        if (Idle() && OverPicture(w)) SetCursor(nullptr);
        return 0;
      }
      break;
    case WM_NCDESTROY:
      if (g_timer) KillTimer(w, kTimer), g_timer = false;
      SetWindowLongPtrW(w, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(g_old));
      break;
  }
  return CallWindowProcW(g_old, w, msg, wp, lp);
}

struct Search {
  HWND found = nullptr;
};
static BOOL CALLBACK FindWindowCb(HWND w, LPARAM l) {
  DWORD pid = 0;
  GetWindowThreadProcessId(w, &pid);
  wchar_t cls[64] = {};
  GetClassNameW(w, cls, 64);
  if (pid == GetCurrentProcessId() && IsWindowVisible(w) &&
      (lstrcmpW(cls, L"GLFW30") == 0 || lstrcmpW(cls, L"OVRAppWindow") == 0)) {
    reinterpret_cast<Search*>(l)->found = w;
    return FALSE;
  }
  return TRUE;
}

static DWORD WINAPI Thread(LPVOID) {
  for (int i = 0; i < 6000 && !g_window; ++i) {   // (up to 10 minutes: the game's launcher may stay up a while)
    Search s;
    EnumWindows(FindWindowCb, reinterpret_cast<LPARAM>(&s));
    if (s.found) {
      g_window = s.found;
      g_moved = GetTickCount() - kIdleMs;   // hidden from the start
      g_old = reinterpret_cast<WNDPROC>(
          SetWindowLongPtrW(g_window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&Proc)));
      Log(g_old ? "mouse pointer: hidden over the game (moving the mouse shows it for 2 s)"
                : "mouse pointer: couldn't take the game's window - left as it is");
      if (!g_old) g_window = nullptr;
      return 0;
    }
    Sleep(100);
  }
  return 0;
}

}  // namespace hide_cursor

static void StartHideCursor() {
  if (HANDLE t = CreateThread(nullptr, 0, hide_cursor::Thread, nullptr, 0, nullptr)) CloseHandle(t);
}
