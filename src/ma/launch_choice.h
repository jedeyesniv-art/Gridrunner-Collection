// launch_choice.h - Gridrunner Collection, for both Minotaur Arcade mods (d3d11.dll for the DirectX 11 version,
// opengl32.dll for the OpenGL one): how the game's own launcher dialog is set before the mod presses its start
// button (owner 2026-12-05: "add options in the launcher to set [the resolution and fps] ... the ability to launch
// into VR mode ... these hooks should also work for both versions").
// gr2018_launch.txt next to MinotaurArcade.exe, written by the collection's launcher before each start:
//   mode = 3840x2160@120   the dialog's mode list set to it (the nearest entry if not exact); "last" = its own choice.
//                          The collection writes the display's current mode unless one was picked.
//   fullscreen = 1 / 0 / last   its fullscreen box (if it has one); the d3d11 mod's F1 is skipped for 0
//   start = normal / vr          the "VR" button pressed instead of the normal start
// No file = as before: the dialog's own choices. The controls are found by kind and label, not by ID (the OpenGL
// version's dialog: Normal, VR Mode, 3DTV, Looking Glass, a ListBox of "%u x %u @%-d Hz", Start FullScreen, Use
// Arcade Controls Mapping; the DirectX 11 version's: Start Normal, a mode list, VR - its IDs never seen here), so
// one header serves both. Include once per DLL, after its Log().
#pragma once

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <cwctype>

namespace launch_choice {

struct Choice {
  int w = 0, h = 0, hz = 0;   // 0: the dialog's own
  int fullscreen = -1;        // -1: the dialog's own
  bool vr = false;
};

static Choice Read() {
  Choice c;
  wchar_t path[MAX_PATH];
  GetModuleFileNameW(nullptr, path, MAX_PATH);
  if (wchar_t* slash = wcsrchr(path, L'\\')) slash[1] = 0;
  wcscat_s(path, L"gr2018_launch.txt");
  FILE* f = _wfopen(path, L"r");
  if (!f) {
    Log("gr2018_launch.txt: none - the launcher's own choices");
    return c;
  }
  char line[256];
  while (fgets(line, sizeof line, f)) {
    char key[64] = {}, val[128] = {};
    if (sscanf(line, " %63[a-z_] = %127s", key, val) != 2) continue;
    if (strcmp(key, "mode") == 0) {
      if (sscanf(val, "%dx%d@%d", &c.w, &c.h, &c.hz) != 3) c.w = c.h = c.hz = 0;
    } else if (strcmp(key, "fullscreen") == 0) {
      c.fullscreen = strcmp(val, "1") == 0 ? 1 : strcmp(val, "0") == 0 ? 0 : -1;
    } else if (strcmp(key, "start") == 0) {
      c.vr = strcmp(val, "vr") == 0;
    }
  }
  fclose(f);
  Log("gr2018_launch.txt: mode %dx%d@%d, fullscreen %d, start %s", c.w, c.h, c.hz, c.fullscreen, c.vr ? "VR" : "normal");
  return c;
}

static bool ClassIs(HWND w, const wchar_t* name) {
  wchar_t cls[32] = {};
  GetClassNameW(w, cls, 32);
  return _wcsicmp(cls, name) == 0;
}
static bool TextHas(HWND w, const wchar_t* part) {   // (case ignored)
  wchar_t text[128] = {}, low[128] = {};
  GetWindowTextW(w, text, 128);
  for (int i = 0; text[i] && i < 127; ++i) low[i] = static_cast<wchar_t>(towlower(text[i]));
  return wcsstr(low, part) != nullptr;
}
static bool IsCheckBox(HWND w) {
  const LONG style = GetWindowLongW(w, GWL_STYLE) & BS_TYPEMASK;
  return style == BS_CHECKBOX || style == BS_AUTOCHECKBOX;
}
// The first child of the dialog that fits.
template <typename Fits>
static HWND FindChild(HWND dialog, Fits fits) {
  for (HWND c = GetWindow(dialog, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT))
    if (fits(c)) return c;
  return nullptr;
}
// The width, height and rate in a mode's text: its first three numbers ("3840 x 2160 @120 Hz").
static bool ParseMode(const wchar_t* text, int* w, int* h, int* hz) {
  int n[3] = {}, k = 0;
  for (const wchar_t* p = text; *p && k < 3;) {
    if (iswdigit(*p)) {
      n[k++] = static_cast<int>(wcstol(p, const_cast<wchar_t**>(&p), 10));
    } else {
      ++p;
    }
  }
  if (k < 2) return false;
  *w = n[0], *h = n[1], *hz = k == 3 ? n[2] : 0;
  return true;
}

// The dialog set as asked (from the mod's thread: SendMessage runs on the dialog's). Returns false if it has no
// fullscreen box (the d3d11 mod then keeps its F1).
static bool Apply(HWND dialog, const Choice& c) {
  if (c.w > 0) {
    HWND list = FindChild(dialog, [](HWND w) { return ClassIs(w, L"ListBox") || ClassIs(w, L"ComboBox"); });
    const bool combo = list && ClassIs(list, L"ComboBox");
    const UINT get_count = combo ? CB_GETCOUNT : LB_GETCOUNT, get_len = combo ? CB_GETLBTEXTLEN : LB_GETTEXTLEN,
               get_text = combo ? CB_GETLBTEXT : LB_GETTEXT, set_sel = combo ? CB_SETCURSEL : LB_SETCURSEL;
    const int n = list ? static_cast<int>(SendMessageW(list, get_count, 0, 0)) : 0;
    int best = -1;
    long long best_cost = 0;
    wchar_t best_text[96] = {};
    for (int i = 0; i < n; ++i) {
      wchar_t text[96] = {};
      if (SendMessageW(list, get_len, i, 0) >= 95) continue;
      SendMessageW(list, get_text, i, reinterpret_cast<LPARAM>(text));
      int w = 0, h = 0, hz = 0;
      if (!ParseMode(text, &w, &h, &hz)) continue;
      const long long area = llabs(static_cast<long long>(w) * h - static_cast<long long>(c.w) * c.h);
      const long long cost = (w == c.w && h == c.h ? 0 : 1000000000LL + area) + llabs(static_cast<long long>(hz - c.hz));
      if (best < 0 || cost < best_cost) best = i, best_cost = cost, wcscpy_s(best_text, text);
    }
    if (best >= 0) {
      SendMessageW(list, set_sel, best, 0);
      SendMessageW(dialog, WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(list), combo ? CBN_SELCHANGE : LBN_SELCHANGE),
                   reinterpret_cast<LPARAM>(list));
      Log("launcher: mode %ls%s", best_text, best_cost ? " (the nearest)" : "");
    } else {
      Log("launcher: no mode list found (%d entries)", n);
    }
  }
  HWND box = FindChild(dialog, [](HWND w) { return ClassIs(w, L"Button") && IsCheckBox(w) && TextHas(w, L"full"); });
  if (box && c.fullscreen >= 0) {
    const bool on = SendMessageW(box, BM_GETCHECK, 0, 0) == BST_CHECKED;
    if (on != (c.fullscreen == 1)) SendMessageW(box, BM_CLICK, 0, 0);
    Log("launcher: fullscreen box %s", c.fullscreen ? "on" : "off");
  }
  return box != nullptr;
}

// The button to press: "VR ..." when asked for (if there is one), else the normal start.
static HWND StartButton(HWND dialog, HWND normal, const Choice& c) {
  if (!c.vr) return normal;
  HWND vr = FindChild(dialog, [](HWND w) { return ClassIs(w, L"Button") && !IsCheckBox(w) && TextHas(w, L"vr"); });
  if (!vr) Log("launcher: no VR button - the normal start");
  return vr ? vr : normal;
}

}  // namespace launch_choice
