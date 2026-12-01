// launcher_win.cpp - see launcher_win.h. Taken unchanged from the Tempest Collection's launcher (C:\Tempest2k
// src/launcher.cpp): processes, the foreground hand-over, Steam's folders, the Steam Deck's process list.
#include "launcher_win.h"

#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <tlhelp32.h>

namespace fs = std::filesystem;

namespace lwin {

// A running process by program name (opened for waiting on), or nullptr.
HANDLE FindProcess(const wchar_t* exe) {
  HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snap == INVALID_HANDLE_VALUE) return nullptr;
  PROCESSENTRY32W pe{};
  pe.dwSize = sizeof(pe);
  HANDLE found = nullptr;
  for (BOOL ok = Process32FirstW(snap, &pe); ok && !found; ok = Process32NextW(snap, &pe))
    if (_wcsicmp(pe.szExeFile, exe) == 0)
      found = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_SUSPEND_RESUME | PROCESS_TERMINATE,
                          FALSE, pe.th32ProcessID);   // (also frozen / ended by the launcher's menu over it)
  CloseHandle(snap);
  return found;
}

std::string ReadFile(const fs::path& p) {
  std::string s;
  if (FILE* f = _wfopen(p.c_str(), L"rb")) {
    char buf[4096];
    for (size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;) s.append(buf, n);
    std::fclose(f);
  }
  return s;
}

// The value of the first "key" "value" pair after `from` in a Steam .vdf / .acf text.
std::string VdfValue(const std::string& s, const std::string& key, size_t from) {
  const size_t k = s.find("\"" + key + "\"", from);
  if (k == std::string::npos) return "";
  const size_t a = s.find('"', k + key.size() + 2);
  if (a == std::string::npos) return "";
  std::string v;   // up to the closing quote; \" and \\ escaped (launch options: WINEDLLOVERRIDES=\"d3d9=n,b\")
  for (size_t i = a + 1; i < s.size(); ++i) {
    if (s[i] == '"') return v;
    if (s[i] == '\\' && i + 1 < s.size()) ++i;
    v += s[i];
  }
  return "";
}

// Running under Wine / Proton (the Steam Deck): ntdll has wine_get_version. LAUNCHER_FAKE_WINE=1: act so on Windows
// (tests).
bool UnderWine() {
  static const bool wine = GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "wine_get_version") != nullptr ||
                           std::getenv("LAUNCHER_FAKE_WINE") != nullptr;
  return wine;
}

// Under Proton a Steam game runs in its own Wine prefix, out of our process list - but Linux's own list is on Wine's
// Z: drive: true while some process's command line (Z:\proc\<pid>\cmdline) names `exe`. LAUNCHER_PROC_DIR replaces
// Z:\proc (tests). False also when the list can't be read (then we never see the game).
bool LinuxProcessRunning(const wchar_t* exe) {
  const char* dir_env = std::getenv("LAUNCHER_PROC_DIR");
  const std::wstring dir = dir_env ? fs::path(dir_env).wstring() : L"Z:\\proc";
  std::string want;
  for (const wchar_t* c = exe; *c; ++c) want += char(std::tolower(char(*c)));
  WIN32_FIND_DATAW fd;
  HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
  if (h == INVALID_HANDLE_VALUE) return false;
  bool found = false;
  do {
    if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] < L'0' || fd.cFileName[0] > L'9') continue;
    if (FILE* f = _wfopen((dir + L"\\" + fd.cFileName + L"\\cmdline").c_str(), L"rb")) {
      char buf[4096];
      const size_t n = std::fread(buf, 1, sizeof buf, f);
      std::fclose(f);
      std::string s(buf, n);
      for (auto& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
      found = s.find(want) != std::string::npos;
    }
  } while (!found && FindNextFileW(h, &fd));
  FindClose(h);
  return found;
}

// A path as Steam wrote it, for this process: Linux paths ("/home/deck/...", "/run/media/...") are on Wine's Z:
// drive (LAUNCHER_LINUX_DRIVE overrides it, for tests on Windows); Windows paths stay.
fs::path HostPath(std::string p) {
  if (p.empty() || p[0] != '/') return fs::path(p);
  const char* drive = std::getenv("LAUNCHER_LINUX_DRIVE");
  for (auto& c : p) if (c == '/') c = '\\';
  return fs::path(std::string(drive ? drive : "Z:") + p);
}

// Steam's own folders: Windows Steam's (registry), and under Proton the real Steam client's, which Steam passes to
// every Proton game (a non-Steam shortcut too) as STEAM_COMPAT_CLIENT_INSTALL_PATH (a Linux path).
// LAUNCHER_NO_REGISTRY=1 skips the registry (tests of the Deck path on Windows).
std::vector<fs::path> SteamRoots() {
  std::vector<fs::path> roots;
  if (const char* p = std::getenv("STEAM_COMPAT_CLIENT_INSTALL_PATH"); p && *p) roots.push_back(HostPath(p));
  char steam[MAX_PATH] = {};
  DWORD size = sizeof(steam);
  if (!std::getenv("LAUNCHER_NO_REGISTRY") &&
      RegGetValueA(HKEY_CURRENT_USER, "Software\\Valve\\Steam", "SteamPath", RRF_RT_REG_SZ, nullptr, steam, &size) ==
          ERROR_SUCCESS)
    roots.push_back(fs::path(steam));
  return roots;
}

// The game's install folder (Steam's library folders, each with steamapps\appmanifest_<id>.acf); empty if not found.
// Also the installed check for the Steam entries (Windows and the Deck alike).
fs::path SteamGameDir(const char* app) {
  std::vector<fs::path> libs;
  for (const auto& root : SteamRoots()) {
    libs.push_back(root);
    const std::string vdf = ReadFile(root / "steamapps" / "libraryfolders.vdf");
    for (size_t at = 0; (at = vdf.find("\"path\"", at)) != std::string::npos; at += 6)
      libs.push_back(HostPath(VdfValue(vdf, "path", at)));
  }
  std::error_code ec;
  for (const auto& lib : libs) {
    const std::string acf = ReadFile(lib / "steamapps" / (std::string("appmanifest_") + app + ".acf"));
    const std::string dir = acf.empty() ? "" : VdfValue(acf, "installdir");
    if (!dir.empty() && fs::exists(lib / "steamapps" / "common" / dir, ec)) return lib / "steamapps" / "common" / dir;
  }
  return {};
}

// Windows Steam's program (registry SteamPath), or empty.
fs::path SteamExePath() {
  char steam[MAX_PATH] = {};
  DWORD size = sizeof(steam);
  if (RegGetValueA(HKEY_CURRENT_USER, "Software\\Valve\\Steam", "SteamPath", RRF_RT_REG_SZ, nullptr, steam, &size) !=
      ERROR_SUCCESS)
    return {};
  const fs::path exe = fs::path(steam) / "steam.exe";
  return fs::exists(exe) ? exe : fs::path{};
}

// Runs a program with arguments and does not wait; false on failure.
bool RunDetached(const fs::path& exe, const std::wstring& args) {
  STARTUPINFOW si{};
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi{};
  std::wstring cmd = L"\"" + exe.wstring() + L"\" " + args;
  if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, exe.parent_path().c_str(), &si, &pi))
    return false;
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return true;
}

// A process's visible top-level window, if it has one yet.
HWND FindProcessWindow(DWORD pid) {
  struct Want { DWORD pid; HWND hwnd; } want{pid, nullptr};
  EnumWindows(
      [](HWND h, LPARAM p) -> BOOL {
        auto* w = reinterpret_cast<Want*>(p);
        DWORD owner = 0;
        GetWindowThreadProcessId(h, &owner);
        if (owner == w->pid && IsWindowVisible(h) && !GetWindow(h, GW_OWNER)) {
          w->hwnd = h;
          return FALSE;
        }
        return TRUE;
      },
      reinterpret_cast<LPARAM>(&want));
  return want.hwnd;
}

// The window fills its monitor (fullscreen - exclusive or not).
bool CoversMonitor(HWND w) {
  RECT r;
  MONITORINFO m{sizeof(m)};
  if (!GetWindowRect(w, &r) || !GetMonitorInfoW(MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST), &m)) return false;
  return r.left <= m.rcMonitor.left && r.top <= m.rcMonitor.top && r.right >= m.rcMonitor.right &&
         r.bottom >= m.rcMonitor.bottom;
}

// The game's own window (its menu's picture, what minimises): the one in front when it belongs to the process,
// else its largest visible, not minimised top-level window (a program can have several: Minotaur Arcade's beta keeps
// its launcher dialog), else any visible one.
HWND FindGameWindow(DWORD pid) {
  const HWND fg = GetForegroundWindow();
  DWORD fg_pid = 0;
  if (fg) GetWindowThreadProcessId(fg, &fg_pid);
  if (fg && fg_pid == pid) return fg;
  struct Want { DWORD pid; HWND hwnd; long long area; } want{pid, nullptr, -1};
  EnumWindows(
      [](HWND h, LPARAM p) -> BOOL {
        auto* w = reinterpret_cast<Want*>(p);
        DWORD owner = 0;
        GetWindowThreadProcessId(h, &owner);
        RECT r{};
        if (owner != w->pid || !IsWindowVisible(h) || IsIconic(h) || !GetWindowRect(h, &r)) return TRUE;
        const long long area = (long long)(r.right - r.left) * (r.bottom - r.top);
        if (area > w->area) w->hwnd = h, w->area = area;
        return TRUE;
      },
      reinterpret_cast<LPARAM>(&want));
  return want.hwnd ? want.hwnd : FindProcessWindow(pid);
}

// Brings our window to the front even when Windows' foreground lock refuses a plain SetForegroundWindow (after a
// Steam game exits, Steam's own window has the front, so the pad drives Steam - its UI sounds - not us). Joins the
// foreground window's input queue for the call; if that is still refused, a synthetic Alt tap makes us the
// process that received the last input, which the lock allows. Returns true when we have the front.
bool ForceForeground(HWND me) {
  if (!me) return false;
  if (GetForegroundWindow() == me) return true;
  if (IsIconic(me)) ShowWindow(me, SW_RESTORE);
  const HWND fg = GetForegroundWindow();
  const DWORD fg_thread = fg ? GetWindowThreadProcessId(fg, nullptr) : 0;
  const DWORD my_thread = GetCurrentThreadId();
  const bool attached = fg_thread && fg_thread != my_thread && AttachThreadInput(my_thread, fg_thread, TRUE);
  BringWindowToTop(me);
  SetForegroundWindow(me);
  SetActiveWindow(me);
  SetFocus(me);
  if (attached) AttachThreadInput(my_thread, fg_thread, FALSE);
  if (GetForegroundWindow() != me) {
    INPUT in[2]{};
    in[0].type = in[1].type = INPUT_KEYBOARD;
    in[0].ki.wVk = in[1].ki.wVk = VK_MENU;
    in[1].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(2, in, sizeof(INPUT));
    SetForegroundWindow(me);
  }
  return GetForegroundWindow() == me;
}

// A file copied unless the destination already has the same bytes (the Steam games' helpers: Tempest Collection's).
bool CopyIfDifferent(const fs::path& src, const fs::path& dst) {
  std::error_code ec;
  if (fs::exists(dst, ec) && ReadFile(src) == ReadFile(dst)) return true;
  fs::copy_file(src, dst, fs::copy_options::overwrite_existing, ec);
  return !ec;
}

// The Steam launch options the player set for `app` (Steam's userdata/<id>/config/localconfig.vdf, apps/<app>/
// LaunchOptions), or "?" when Steam's settings can't be read. Read only: Steam keeps that file in memory while it
// runs and writes it back, so the launcher can't set the options - it tells the player instead. (Tempest
// Collection's launcher.cpp.)
std::string SteamLaunchOptions(const char* app) {
  bool any_config = false;
  for (const auto& root : SteamRoots()) {
    std::error_code ec;
    for (fs::directory_iterator it(root / "userdata", ec), end; !ec && it != end; it.increment(ec)) {
      const std::string s = ReadFile(it->path() / "config" / "localconfig.vdf");
      if (s.empty()) continue;
      any_config = true;
      const std::string key = std::string("\"") + app + "\"";
      for (size_t at = s.find(key); at != std::string::npos; at = s.find(key, at + 1)) {
        const size_t open = s.find_first_not_of(" \t\r\n", at + key.size());
        if (open == std::string::npos || s[open] != '{') continue;
        int depth = 0;
        size_t close = open;
        for (; close < s.size(); ++close) {
          if (s[close] == '{') ++depth;
          else if (s[close] == '}' && --depth == 0) break;
        }
        const std::string block = s.substr(open, close - open);
        if (block.find("\"LaunchOptions\"") != std::string::npos) return VdfValue(block, "LaunchOptions");
      }
    }
  }
  return any_config ? "" : "?";
}

// A process frozen / thawed whole (every thread: its game loop, sound, input): ntdll's NtSuspendProcess /
// NtResumeProcess. The launcher's in-game menu for programs that have none of ours (Gridrunner iOS).
static bool CallProcessFn(HANDLE process, const char* name) {
  using Fn = LONG(NTAPI*)(HANDLE);
  static HMODULE nt = GetModuleHandleW(L"ntdll.dll");
  const Fn fn = nt ? reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(nt, name))) : nullptr;
  return fn && process && fn(process) >= 0;
}
bool SuspendProcess(HANDLE process) { return CallProcessFn(process, "NtSuspendProcess"); }
bool ResumeProcess(HANDLE process) { return CallProcessFn(process, "NtResumeProcess"); }

// The screen under a window (its rectangle as shown, 32-bit BGRA rows top down): what the game showed when its
// menu opened, for the menu's backdrop.
bool CaptureWindow(HWND w, std::vector<uint32_t>* px, int* width, int* height) {
  RECT r{};
  if (!w || !GetWindowRect(w, &r)) return false;
  const int cw = r.right - r.left, ch = r.bottom - r.top;
  if (cw <= 0 || ch <= 0) return false;
  HDC screen = GetDC(nullptr);
  HDC mem = CreateCompatibleDC(screen);
  HBITMAP bmp = CreateCompatibleBitmap(screen, cw, ch);
  HGDIOBJ old = SelectObject(mem, bmp);
  const bool ok = BitBlt(mem, 0, 0, cw, ch, screen, r.left, r.top, SRCCOPY) != 0;
  SelectObject(mem, old);
  BITMAPINFO bi{};
  bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
  bi.bmiHeader.biWidth = cw;
  bi.bmiHeader.biHeight = -ch;   // top down
  bi.bmiHeader.biPlanes = 1;
  bi.bmiHeader.biBitCount = 32;
  bi.bmiHeader.biCompression = BI_RGB;
  px->assign(size_t(cw) * size_t(ch), 0);
  const bool got = ok && GetDIBits(mem, bmp, 0, UINT(ch), px->data(), &bi, DIB_RGB_COLORS) == ch;
  DeleteObject(bmp);
  DeleteDC(mem);
  ReleaseDC(nullptr, screen);
  *width = cw, *height = ch;
  return got;
}

}  // namespace lwin
