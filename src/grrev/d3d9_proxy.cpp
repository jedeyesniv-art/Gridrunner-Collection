// d3d9_proxy.cpp - Gridrunner Revolution helper (Steam app 27810, Llamasoft 2010, the Neon engine): the game as a
// borderless window covering the monitor at the desktop's resolution and refresh rate, instead of its exclusive
// fullscreen. From the Tempest Collection's Space Giraffe helper (C:\Tempest2k src/sg/d3d9_proxy.cpp: the same engine),
// without its start-up dialog answers and DirectInput deadzone.
//
// Why (owner 2026-12-01): in exclusive fullscreen the game set its own display mode (60 Hz) - our menu over it (the
// launcher's Back menu) and every switch away made the TV re-sync for a second or two; and it ran at 60 frames a
// second. Borderless at the desktop's mode: no mode change. Its frame rate stays 60 (max_fps): unlike Space Giraffe
// on the same engine ("speed normal at 120 fps"), Revolution's game runs faster above 60 - its logic steps per frame.
//
// Built 32-bit as d3d9.dll (tools/build_grrev_helper.bat -> build\grrev\d3d9.dll); the launcher copies it next to
// GridRunnerRev_PC.exe before Steam starts the game. It forwards Direct3D 9 to the system DLL. The exe is Steam-DRM
// wrapped (.bind section): nothing patched on disk; IDirect3D9::CreateDevice and IDirect3DDevice9::Reset are hooked
// (vtable) to apply the window / size / vsync settings; Present is counted for a frames-per-second log.
// Settings: grrev_helper.txt next to the exe (key = value lines; optional - defaults below):
//   borderless = 1    (window without a frame covering the monitor; 0 = the game's own mode)
//   vsync = 1         (present once per display refresh; 0 = as fast as possible; -1 = the game's)
//   esc_button = 1    (the pad button that presses Esc - backs out of menus; DirectInput index, B on an Xbox pad;
//                     -1 = none)
//   hide_button = 6   (a pad button the game never sees - Back, the launcher's menu; -1 = none)
//   input_log = 0     (1: log each pad button press with its index. The owner's Xbox pad: A 0, B 1, Back 6)
//   max_fps = 60      (frame cap; 0 = none. 60 by default: the game's logic steps once a frame - at 120 it ran
//                     fast (owner) - so it is held to 60, each frame shown for two refreshes of a 120 Hz screen)
//   dpi_aware = 1
// Steam Deck / Proton: launch option  WINEDLLOVERRIDES="d3d9=n,b" %command%
// Log: grrev_helper.log next to the exe.
#define NOMINMAX
#include <windows.h>
#include <d3d9.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <string>

namespace {

HMODULE g_real = nullptr;
FILE* g_log = nullptr;

int g_borderless = 1;
int g_vsync = 1;
int g_dpi_aware = 1;
int g_max_fps = 60;   // (the game steps once a frame: faster above 60 - owner)
int g_esc_button = 1;    // the pad button that presses Esc instead (DirectInput index: B on an Xbox pad); -1 = none
int g_hide_button = 6;   // a pad button the game doesn't see (Back: the launcher's menu); -1 = none
int g_input_log = 0;     // log each pad button press (its index; 1 to find a pad's numbers)

HWND g_window = nullptr;

LARGE_INTEGER g_freq{}, g_start{};   // (log lines: seconds since the helper loaded)

void Log(const char* fmt, ...) {
  if (!g_log) return;
  LARGE_INTEGER now;
  QueryPerformanceCounter(&now);
  std::fprintf(g_log, "%7.2f ", g_freq.QuadPart ? double(now.QuadPart - g_start.QuadPart) / double(g_freq.QuadPart) : 0.0);
  va_list ap;
  va_start(ap, fmt);
  std::vfprintf(g_log, fmt, ap);
  va_end(ap);
  std::fflush(g_log);
}

std::wstring ExeDir() {
  wchar_t path[MAX_PATH];
  GetModuleFileNameW(nullptr, path, MAX_PATH);
  if (wchar_t* slash = wcsrchr(path, L'\\')) slash[1] = 0;
  return path;
}

void LoadSettings() {
  FILE* f = _wfopen((ExeDir() + L"grrev_helper.txt").c_str(), L"r");
  if (f) {
    char line[256];
    while (std::fgets(line, sizeof line, f)) {
      char key[64] = {}, val[128] = {};
      if (line[0] == '#' || std::sscanf(line, " %63[a-z_] = %127s", key, val) != 2) continue;
      if (!std::strcmp(key, "borderless")) g_borderless = std::atoi(val);
      else if (!std::strcmp(key, "vsync")) g_vsync = std::atoi(val);
      else if (!std::strcmp(key, "dpi_aware")) g_dpi_aware = std::atoi(val);
      else if (!std::strcmp(key, "max_fps")) g_max_fps = std::atoi(val);
      else if (!std::strcmp(key, "esc_button")) g_esc_button = std::atoi(val);
      else if (!std::strcmp(key, "hide_button")) g_hide_button = std::atoi(val);
      else if (!std::strcmp(key, "input_log")) g_input_log = std::atoi(val);
    }
    std::fclose(f);
  }
  Log("settings%s: borderless %d, vsync %d, dpi_aware %d, max_fps %d, esc_button %d, hide_button %d, input_log %d\n",
      f ? "" : " (no grrev_helper.txt: defaults)", g_borderless, g_vsync, g_dpi_aware, g_max_fps, g_esc_button,
      g_hide_button, g_input_log);
}

HMODULE Real() {
  if (!g_real) {
    wchar_t sys[MAX_PATH];
    GetSystemDirectoryW(sys, MAX_PATH);   // 32-bit process: SysWOW64
    g_real = LoadLibraryW((std::wstring(sys) + L"\\d3d9.dll").c_str());
    if (!g_real) Log("real d3d9.dll not loaded (error %lu)\n", GetLastError());
  }
  return g_real;
}

// ---- Direct3D ----

void** Vtbl(void* com) { return *static_cast<void***>(com); }

void PatchVtbl(void* com, int index, void* hook, void** real) {
  void** v = Vtbl(com);
  if (v[index] == hook) return;
  DWORD old = 0;
  VirtualProtect(&v[index], sizeof(void*), PAGE_READWRITE, &old);
  *real = v[index];
  v[index] = hook;
  VirtualProtect(&v[index], sizeof(void*), old, &old);
}

RECT MonitorRect(HWND w) {
  MONITORINFO mi{sizeof(mi)};
  GetMonitorInfoW(MonitorFromWindow(w, MONITOR_DEFAULTTOPRIMARY), &mi);
  return mi.rcMonitor;
}

void LogParams(const char* what, const D3DPRESENT_PARAMETERS* p) {
  Log("%s: %ux%u fmt %d count %u ms %d swap %d win %p windowed %d depth %d/%d flags %lx rate %u interval %x\n", what,
      p->BackBufferWidth, p->BackBufferHeight, p->BackBufferFormat, p->BackBufferCount, p->MultiSampleType,
      p->SwapEffect, p->hDeviceWindow, p->Windowed, p->EnableAutoDepthStencil, p->AutoDepthStencilFormat, p->Flags,
      p->FullScreen_RefreshRateInHz, p->PresentationInterval);
}

void Adjust(D3DPRESENT_PARAMETERS* p, HWND focus) {
  HWND w = p->hDeviceWindow ? p->hDeviceWindow : focus;
  if (w) g_window = w;
  if (g_borderless && g_window) {
    const RECT m = MonitorRect(g_window);
    SetWindowLongA(g_window, GWL_STYLE, WS_POPUP | WS_VISIBLE);
    SetWindowLongA(g_window, GWL_EXSTYLE, 0);
    SetWindowPos(g_window, HWND_TOP, m.left, m.top, m.right - m.left, m.bottom - m.top, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    // To the front: started by Steam, the game is not the foreground program (the launcher allows any to take it).
    const BOOL front = SetForegroundWindow(g_window);
    Log("to the front: %s\n", front ? "ok" : "refused");
    p->Windowed = TRUE;
    p->FullScreen_RefreshRateInHz = 0;
    // The picture at the window's own size (the game may ask for a mode the monitor doesn't have).
    p->BackBufferWidth = UINT(m.right - m.left);
    p->BackBufferHeight = UINT(m.bottom - m.top);
    Log("borderless: window %ldx%ld at %ld,%ld\n", m.right - m.left, m.bottom - m.top, m.left, m.top);
  }
  if (g_vsync >= 0) p->PresentationInterval = g_vsync ? D3DPRESENT_INTERVAL_ONE : D3DPRESENT_INTERVAL_IMMEDIATE;
}

using ResetFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
using PresentFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*);
using CreateDeviceFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3D9*, UINT, D3DDEVTYPE, HWND, DWORD, D3DPRESENT_PARAMETERS*,
                                                   IDirect3DDevice9**);
ResetFn g_reset = nullptr;
PresentFn g_present = nullptr;
CreateDeviceFn g_create = nullptr;

// Logged every 5 s: textures made, render targets switched, the frames' own work time (before the cap's wait).
// (2026-12-01, "preparing graphics" seemed slow with the cap: the game spends ONE frame of ~7.3 s on it, as it was
// too - borderless 0 / vsync -1 / max_fps 0 measured the same - then the title at ~10 s; the cap only waits when a
// frame is quicker than 1/60 s. A minute-long load seen once was a cold start.)
int g_textures = 0, g_rt_switches = 0;
using CreateTextureFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL,
                                                    IDirect3DTexture9**, HANDLE*);
using SetRenderTargetFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, DWORD, IDirect3DSurface9*);
CreateTextureFn g_create_texture = nullptr;
SetRenderTargetFn g_set_rt = nullptr;
HRESULT STDMETHODCALLTYPE HookCreateTexture(IDirect3DDevice9* dev, UINT w, UINT h, UINT levels, DWORD usage, D3DFORMAT fmt,
                                            D3DPOOL pool, IDirect3DTexture9** tex, HANDLE* shared) {
  ++g_textures;
  return g_create_texture(dev, w, h, levels, usage, fmt, pool, tex, shared);
}
HRESULT STDMETHODCALLTYPE HookSetRenderTarget(IDirect3DDevice9* dev, DWORD index, IDirect3DSurface9* surface) {
  ++g_rt_switches;
  return g_set_rt(dev, index, surface);
}

HRESULT STDMETHODCALLTYPE HookReset(IDirect3DDevice9* dev, D3DPRESENT_PARAMETERS* p) {
  LogParams("Reset (game)", p);
  Adjust(p, nullptr);
  LogParams("Reset (used)", p);
  const HRESULT hr = g_reset(dev, p);
  Log("Reset -> %08lx\n", hr);
  return hr;
}

// Frame cap (max_fps): each present waits until 1 / max_fps after the previous one's slot (Sleep to ~1 ms before,
// then spin). Windowed Direct3D 9 refuses an interval of two refreshes, so this is how a lower rate is had.
void Cap() {
  if (g_max_fps <= 0) return;
  static LARGE_INTEGER freq{}, next{};
  if (!freq.QuadPart) {
    QueryPerformanceFrequency(&freq);
    timeBeginPeriod(1);
  }
  const LONGLONG period = freq.QuadPart / g_max_fps;
  LARGE_INTEGER now;
  QueryPerformanceCounter(&now);
  if (!next.QuadPart || now.QuadPart - next.QuadPart > period) next.QuadPart = now.QuadPart;   // first, or fell behind
  for (;;) {
    QueryPerformanceCounter(&now);
    const LONGLONG left = next.QuadPart - now.QuadPart;
    if (left <= 0) break;
    const LONGLONG ms = left * 1000 / freq.QuadPart;
    if (ms >= 2) Sleep(DWORD(ms - 1)); else YieldProcessor();
  }
  next.QuadPart += period;
}

HRESULT STDMETHODCALLTYPE HookPresent(IDirect3DDevice9* dev, const RECT* src, const RECT* dst, HWND w, const RGNDATA* rgn) {
  static LARGE_INTEGER freq, t0, last_end;
  static int frames = 0;
  static double work = 0, work_max = 0;   // the frames' own time (from the last present's return to this call), ms
  if (!freq.QuadPart) { QueryPerformanceFrequency(&freq); QueryPerformanceCounter(&t0); }
  ++frames;
  LARGE_INTEGER now;
  QueryPerformanceCounter(&now);
  if (last_end.QuadPart) {
    const double ms = double(now.QuadPart - last_end.QuadPart) * 1000.0 / double(freq.QuadPart);
    work += ms;
    if (ms > work_max) work_max = ms;
  }
  const double s = double(now.QuadPart - t0.QuadPart) / double(freq.QuadPart);
  if (s >= 5.0) {
    Log("%.1f presents/s, textures made %d, render target switches %d, frame work %.1f ms (max %.1f)\n", frames / s,
        g_textures, g_rt_switches, frames ? work / frames : 0.0, work_max);
    frames = 0, work = work_max = 0, g_textures = g_rt_switches = 0;
    t0 = now;
  }
  Cap();
  const HRESULT hr = g_present(dev, src, dst, w, rgn);
  QueryPerformanceCounter(&last_end);
  return hr;
}

HRESULT STDMETHODCALLTYPE HookCreateDevice(IDirect3D9* d3d, UINT adapter, D3DDEVTYPE type, HWND focus, DWORD flags,
                                           D3DPRESENT_PARAMETERS* p, IDirect3DDevice9** out) {
  LogParams("CreateDevice (game)", p);
  Adjust(p, focus);
  LogParams("CreateDevice (used)", p);
  const HRESULT hr = g_create(d3d, adapter, type, focus, flags, p, out);
  Log("CreateDevice -> %08lx\n", hr);
  if (SUCCEEDED(hr) && out && *out) {
    PatchVtbl(*out, 16, reinterpret_cast<void*>(&HookReset), reinterpret_cast<void**>(&g_reset));
    PatchVtbl(*out, 17, reinterpret_cast<void*>(&HookPresent), reinterpret_cast<void**>(&g_present));
    PatchVtbl(*out, 23, reinterpret_cast<void*>(&HookCreateTexture), reinterpret_cast<void**>(&g_create_texture));
    PatchVtbl(*out, 37, reinterpret_cast<void*>(&HookSetRenderTarget), reinterpret_cast<void**>(&g_set_rt));
  }
  return hr;
}

// ---- the pad (DirectInput 8: the game polls GetDeviceState; from the Space Giraffe helper's investigation hooks) ----
// B presses Esc (owner 2026-12-01: in the game's menus any button confirms, so there was no way back on the pad): the
// esc_button is cleared from what the game reads and an Esc key is sent instead (SendInput, scan code 1: the game sees
// it whether it reads the keyboard through DirectInput or messages) while the game's window is in front. The
// hide_button (Back: the launcher's menu over the game) is cleared too, so it confirms nothing. The vtable is shared
// by the game's devices (keyboard, mouse, pads): only the joysticks' states are touched (by device).
// Vtable indices: IDirectInput8 CreateDevice 3; IDirectInputDevice8 GetDeviceState 9, SetDataFormat 11.

void* g_joys[8] = {};   // the game's joystick devices
int g_joy_count = 0;
bool g_esc_down = false;
using CreateDevFn = HRESULT(STDMETHODCALLTYPE*)(void*, REFGUID, void**, void*);
using GetStateFn = HRESULT(STDMETHODCALLTYPE*)(void*, DWORD, void*);
using SetFmtFn = HRESULT(STDMETHODCALLTYPE*)(void*, const void*);
CreateDevFn g_di_create = nullptr;
GetStateFn g_di_getstate = nullptr;
SetFmtFn g_di_setfmt = nullptr;

const GUID kSysKeyboard = {0x6F1D2B61, 0xD5A0, 0x11CF, {0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
const GUID kSysMouse = {0x6F1D2B60, 0xD5A0, 0x11CF, {0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};

int JoySlot(void* dev) {
  for (int i = 0; i < g_joy_count; ++i)
    if (g_joys[i] == dev) return i;
  return -1;
}

void SendEsc(bool down) {
  INPUT in{};
  in.type = INPUT_KEYBOARD;
  in.ki.wVk = VK_ESCAPE;
  in.ki.wScan = 0x01;
  in.ki.dwFlags = KEYEVENTF_SCANCODE | (down ? 0 : KEYEVENTF_KEYUP);
  SendInput(1, &in, sizeof(in));
}

bool GameInFront() {
  DWORD pid = 0;
  const HWND fg = GetForegroundWindow();
  if (fg) GetWindowThreadProcessId(fg, &pid);
  return pid == GetCurrentProcessId();
}

HRESULT STDMETHODCALLTYPE HookSetFmt(void* dev, const void* fmt) {
  const auto* f = static_cast<const DWORD*>(fmt);   // DIDATAFORMAT: size, objsize, flags, datasize, numobjs, objs
  if (JoySlot(dev) >= 0) Log("pad data format: %lu bytes (buttons from byte 48)\n", f[3]);
  return g_di_setfmt(dev, fmt);
}

HRESULT STDMETHODCALLTYPE HookGetState(void* dev, DWORD size, void* data) {
  const HRESULT hr = g_di_getstate(dev, size, data);
  const int slot = JoySlot(dev);
  if (FAILED(hr) || slot < 0 || size < 80) return hr;
  BYTE* buttons = static_cast<BYTE*>(data) + 48;   // DIJOYSTATE / DIJOYSTATE2: rgbButtons
  const int count = size >= 272 ? 128 : 32;
  if (g_input_log) {   // each press (its index), for setting esc_button / hide_button
    static BYTE last[8][128];
    for (int b = 0; b < count; ++b) {
      const bool now = (buttons[b] & 0x80) != 0, was = (last[slot][b] & 0x80) != 0;
      if (now && !was)
        Log("pad %d: button %d pressed%s\n", slot, b,
            b == g_esc_button ? " (-> Esc)" : b == g_hide_button ? " (hidden: the launcher's menu)" : "");
      last[slot][b] = buttons[b];
    }
  }
  if (g_esc_button >= 0 && g_esc_button < count) {
    const bool pressed = (buttons[g_esc_button] & 0x80) != 0;
    if (pressed != g_esc_down && (!pressed || GameInFront())) {
      SendEsc(pressed);
      g_esc_down = pressed;
    }
    buttons[g_esc_button] = 0;
  }
  if (g_hide_button >= 0 && g_hide_button < count) buttons[g_hide_button] = 0;
  return hr;
}

HRESULT STDMETHODCALLTYPE HookCreateDev(void* di, REFGUID guid, void** out, void* outer) {
  const HRESULT hr = g_di_create(di, guid, out, outer);
  const bool kb = IsEqualGUID(guid, kSysKeyboard), mouse = IsEqualGUID(guid, kSysMouse);
  Log("DirectInput CreateDevice %s -> %08lx dev %p\n", kb ? "keyboard" : mouse ? "mouse" : "joystick", hr,
      out ? *out : nullptr);
  if (SUCCEEDED(hr) && out && *out) {
    if (!kb && !mouse && g_joy_count < 8) g_joys[g_joy_count++] = *out;
    PatchVtbl(*out, 9, reinterpret_cast<void*>(&HookGetState), reinterpret_cast<void**>(&g_di_getstate));
    PatchVtbl(*out, 11, reinterpret_cast<void*>(&HookSetFmt), reinterpret_cast<void**>(&g_di_setfmt));
  }
  return hr;
}

using DI8CreateFn = HRESULT(WINAPI*)(HINSTANCE, DWORD, REFIID, void**, void*);
DI8CreateFn g_di8_create = nullptr;

HRESULT WINAPI HookDirectInput8Create(HINSTANCE inst, DWORD ver, REFIID iid, void** out, void* outer) {
  const HRESULT hr = g_di8_create(inst, ver, iid, out, outer);
  Log("DirectInput8Create(%lx) -> %08lx\n", ver, hr);
  if (SUCCEEDED(hr) && out && *out)
    PatchVtbl(*out, 3, reinterpret_cast<void*>(&HookCreateDev), reinterpret_cast<void**>(&g_di_create));
  return hr;
}

bool HookImport(const char* dll, const char* name, void* hook, void** real) {
  auto* base = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
  auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
  const auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
  for (auto* imp = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress); imp->Name; ++imp) {
    if (_stricmp(reinterpret_cast<char*>(base + imp->Name), dll) != 0) continue;
    auto* names = reinterpret_cast<IMAGE_THUNK_DATA*>(base + (imp->OriginalFirstThunk ? imp->OriginalFirstThunk
                                                                                       : imp->FirstThunk));
    auto* slots = reinterpret_cast<IMAGE_THUNK_DATA*>(base + imp->FirstThunk);
    for (; names->u1.AddressOfData; ++names, ++slots) {
      if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
      auto* by_name = reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData);
      if (std::strcmp(reinterpret_cast<char*>(by_name->Name), name) != 0) continue;
      DWORD old = 0;
      VirtualProtect(&slots->u1.Function, sizeof(slots->u1.Function), PAGE_READWRITE, &old);
      *real = reinterpret_cast<void*>(slots->u1.Function);
      slots->u1.Function = reinterpret_cast<ULONG_PTR>(hook);
      VirtualProtect(&slots->u1.Function, sizeof(slots->u1.Function), old, &old);
      Log("%s hooked\n", name);
      return true;
    }
  }
  Log("%s import not found\n", name);
  return false;
}

}  // namespace

extern "C" {

IDirect3D9* WINAPI Direct3DCreate9(UINT sdk) {
  using Fn = IDirect3D9*(WINAPI*)(UINT);
  static auto f = Real() ? reinterpret_cast<Fn>(GetProcAddress(Real(), "Direct3DCreate9")) : nullptr;
  IDirect3D9* d3d = f ? f(sdk) : nullptr;
  Log("Direct3DCreate9(%u) -> %p\n", sdk, static_cast<void*>(d3d));
  if (d3d) PatchVtbl(d3d, 16, reinterpret_cast<void*>(&HookCreateDevice), reinterpret_cast<void**>(&g_create));
  return d3d;
}

// Everything else the system d3d9.dll exports by name, forwarded by jump stubs (same arguments, same stack): D3DX
// looks some up at run time (Direct3DShaderValidatorCreate9 when it assembles shaders - missing, a Neon game's engine
// set-up fails: Space Giraffe's "Impossible to initialise the Neon engine").
#define GR_FORWARDS(X) X(Direct3DCreate9Ex) X(Direct3DCreate9On12) X(Direct3DCreate9On12Ex) \
  X(Direct3DShaderValidatorCreate9) X(Direct3D9EnableMaximizedWindowedModeShim) X(DebugSetLevel) X(DebugSetMute) \
  X(PSGPError) X(PSGPSampleTexture) X(D3DPERF_BeginEvent) X(D3DPERF_EndEvent) X(D3DPERF_GetStatus) \
  X(D3DPERF_QueryRepeatFrame) X(D3DPERF_SetMarker) X(D3DPERF_SetOptions) X(D3DPERF_SetRegion)
#define GR_PTR(n) void* g_fwd_##n = nullptr;
GR_FORWARDS(GR_PTR)
#define GR_STUB(n) __declspec(naked) void fwd_##n() { __asm { jmp dword ptr [g_fwd_##n] } }
GR_FORWARDS(GR_STUB)

void ResolveForwards() {
  if (!Real()) return;
#define GR_RESOLVE(n) g_fwd_##n = reinterpret_cast<void*>(GetProcAddress(Real(), #n));
  GR_FORWARDS(GR_RESOLVE)
}

}  // extern "C"

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID) {
  if (reason == DLL_PROCESS_ATTACH) {
    DisableThreadLibraryCalls(inst);
    QueryPerformanceFrequency(&g_freq);
    QueryPerformanceCounter(&g_start);
    g_log = _wfopen((ExeDir() + L"grrev_helper.log").c_str(), L"w");
    LoadSettings();
    // Not DPI aware on its own: with display scaling it would see a scaled-down desktop.
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    using SetCtx = BOOL(WINAPI*)(HANDLE);
    auto set_process = reinterpret_cast<SetCtx>(GetProcAddress(u32, "SetProcessDpiAwarenessContext"));
    if (g_dpi_aware) Log("DPI aware: %s\n", set_process && set_process(reinterpret_cast<HANDLE>(-4)) ? "yes" : "no");
    ResolveForwards();
    HookImport("DINPUT8.dll", "DirectInput8Create", reinterpret_cast<void*>(&HookDirectInput8Create),
               reinterpret_cast<void**>(&g_di8_create));
  }
  return TRUE;
}
