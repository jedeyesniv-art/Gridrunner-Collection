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
//   loopback = 1      (the music visualiser hears what the PC plays - its own music - instead of the default
//                     recording device, today a microphone: silence. 0 = the microphone, as it was)
//   score_name =          (a high score's name, filled in and confirmed at once - no letter picker; empty = the
//                        game's own picker. Owner 2026-12-04. Up to 40 characters, upper case.)
//   sony_layout = 1      (a PlayStation pad - DualSense, DualSense Edge, DualShock 4 - read as an Xbox pad: Cross
//                        confirms, Circle backs out, the right stick turns; 0 = as DirectInput gives it)
//   crisp_sprites = 0    (1: sprites, text and pictures drawn with the nearest pixel - no smoothing; the game's
//                        render targets (glow, trails, the screen's effects) keep theirs. Owner 2026-12-04: "an
//                        ugly filter on sprites ... have them in their crispy glory as an option")
//   pad_blocks_mouse = 1 (while a pad is connected and read, the game gets no mouse input and its bee pointer is
//                        hidden: it moved the level select and the ship jumped to the mouse - owner 2026-12-04;
//                        no pad = the mouse and pointer work)
//   input_log = 0     (1: log each pad button press with its index. The owner's Xbox pad: A 0, B 1, Back 6)
//   max_fps = 60      (frame cap; 0 = none. 60 by default: the game's logic steps once a frame - at 120 it ran
//                     fast (owner) - so it is held to 60, each frame shown for two refreshes of a 120 Hz screen)
//   dpi_aware = 1
//   rotate_analog = 1    (the right stick rotates the ship at a speed that follows the push - see "Analog rotation";
//                        0 = the game's own: a fixed speed past a ~28% deadzone)
//   rotate_mode = aim    (aim: twin-stick - the ship turns to face where the right stick points, at up to
//                        rotate_aim_speed; speed: the push sets the turn speed, rotate_curve / rotate_speed)
//   rotate_aim_speed = 198 (aim: the fastest turn, percent of the game's own speed - 110% x 1.8, owner 2026-12-04;
//                        0 = instant, the ship points where the stick does)
//   rotate_aim_threshold = 50 (aim: how far the stick must be pushed, percent, for its direction to count - the
//                        spring-back of a flick passes the centre and overshoots, and was read as an aim the
//                        other way: "it will spin out for a moment"; after a flick the ship finishes its turn)
//   rotate_deadzone = 10 (percent of the stick's travel, 0..25)
//   rotate_curve = 2.0   (response: speed = push ^ curve; 1 = linear, higher = finer near the centre)
//   rotate_speed = 110   (percent of the game's own rotation speed, reached at a full push; no limit in the game)
//   dump_image = 0    (investigation: 1 = at the first pad read, write the game's decrypted image to grrev_image.bin
//                     and log where it reads the pad from and which DirectInput properties it sets; with input_log
//                     the stick axes are logged as they change; 2 = hardware watchpoints on the turn values; 3 = F9
//                     memory snapshots; 4 = the pictures copied into its textures, saved as grrev_upd_*.bmp; 5 = F10
//                     logs one frame's drawing and saves it as grrev_shot_*.bmp, F11 switches crisp_sprites)
// Steam Deck / Proton: launch option  WINEDLLOVERRIDES="d3d9=n,b" %command%
// Log: grrev_helper.log next to the exe.
#define NOMINMAX
#include <windows.h>
#include <d3d9.h>
#include <mmsystem.h>
#include <dsound.h>
#include <mmdeviceapi.h>
#include <audioclient.h>

#include <intrin.h>
#include <tlhelp32.h>

#include <cctype>
#include <cstdarg>
#include <unordered_set>
#include <cmath>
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
int g_loopback = 1;      // the music visualiser hears what the PC plays (WASAPI loopback), not the microphone
char g_score_name[48] = "";   // (empty: the game's own name entry)
int g_sony_layout = 1;   // PlayStation pads rearranged into the Xbox layout the game expects
int g_crisp_sprites = 0;   // nearest-pixel filtering for the game's own textures (not its render targets)
int g_pad_blocks_mouse = 1;   // no mouse input to the game while a pad is in use
int g_input_log = 0;     // log each pad button press (its index; 1 to find a pad's numbers)
int g_rotate_analog = 1;
int g_rotate_aim = 1;          // rotate_mode: 1 aim (twin-stick), 0 speed
int g_rotate_aim_speed = 198;  // percent of the game's turn speed; 0 = instant
int g_rotate_aim_threshold = 50;   // percent: a push this far sets the aim (less: the aim is kept)
int g_rotate_deadzone = 10;
float g_rotate_curve = 2.0f;   // (owner 2026-12-04: 1.6 "a bit too shallow")
int g_rotate_speed = 110;   // (owner 2026-12-04: the game's own +10% at the top end)
int g_dump_image = 0;    // investigation: dump the decrypted exe image + log the pad's callers / properties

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
    g_score_name[0] = 0;   // (a file without it: the game's own entry)
    while (std::fgets(line, sizeof line, f)) {
      if (!std::strncmp(line, "score_name", 10) && std::strchr(line, '=')) {   // the rest of the line (spaces too)
        const char* v = std::strchr(line, '=') + 1;
        while (*v == ' ' || *v == '\t') ++v;
        size_t n = 0;
        for (; v[n] && v[n] != '\r' && v[n] != '\n' && n < 40; ++n)
          g_score_name[n] = static_cast<char>(std::toupper(static_cast<unsigned char>(v[n])));
        while (n > 0 && g_score_name[n - 1] == ' ') --n;
        g_score_name[n] = 0;
        continue;
      }
      char key[64] = {}, val[128] = {};
      if (line[0] == '#' || std::sscanf(line, " %63[a-z_] = %127s", key, val) != 2) continue;
      if (!std::strcmp(key, "borderless")) g_borderless = std::atoi(val);
      else if (!std::strcmp(key, "vsync")) g_vsync = std::atoi(val);
      else if (!std::strcmp(key, "dpi_aware")) g_dpi_aware = std::atoi(val);
      else if (!std::strcmp(key, "max_fps")) g_max_fps = std::atoi(val);
      else if (!std::strcmp(key, "esc_button")) g_esc_button = std::atoi(val);
      else if (!std::strcmp(key, "hide_button")) g_hide_button = std::atoi(val);
      else if (!std::strcmp(key, "input_log")) g_input_log = std::atoi(val);
      else if (!std::strcmp(key, "pad_blocks_mouse")) g_pad_blocks_mouse = std::atoi(val);
      else if (!std::strcmp(key, "crisp_sprites")) g_crisp_sprites = std::atoi(val);
      else if (!std::strcmp(key, "sony_layout")) g_sony_layout = std::atoi(val);
      else if (!std::strcmp(key, "loopback")) g_loopback = std::atoi(val);
      else if (!std::strcmp(key, "dump_image")) g_dump_image = std::atoi(val);
      else if (!std::strcmp(key, "rotate_analog")) g_rotate_analog = std::atoi(val);
      else if (!std::strcmp(key, "rotate_deadzone")) g_rotate_deadzone = std::atoi(val);
      else if (!std::strcmp(key, "rotate_mode")) g_rotate_aim = std::strcmp(val, "speed") != 0;
      else if (!std::strcmp(key, "rotate_aim_speed")) g_rotate_aim_speed = std::atoi(val);
      else if (!std::strcmp(key, "rotate_aim_threshold")) g_rotate_aim_threshold = std::atoi(val);
      else if (!std::strcmp(key, "rotate_curve")) g_rotate_curve = static_cast<float>(std::atof(val));
      else if (!std::strcmp(key, "rotate_speed")) g_rotate_speed = std::atoi(val);
    }
    std::fclose(f);
  }
  Log("settings%s: borderless %d, vsync %d, dpi_aware %d, max_fps %d, esc_button %d, hide_button %d, input_log %d, loopback %d, dump_image %d\n",
      f ? "" : " (no grrev_helper.txt: defaults)", g_borderless, g_vsync, g_dpi_aware, g_max_fps, g_esc_button,
      g_hide_button, g_input_log, g_loopback, g_dump_image);
  if (g_rotate_deadzone < 0) g_rotate_deadzone = 0;
  if (g_rotate_deadzone > 25) g_rotate_deadzone = 25;   // (above the game's own ~28% its digital turn would show)
  if (g_rotate_curve < 0.2f || g_rotate_curve > 5.0f) g_rotate_curve = 2.0f;
  if (g_rotate_speed < 10 || g_rotate_speed > 300) g_rotate_speed = 110;
  if (g_rotate_aim_speed < 0 || g_rotate_aim_speed > 1000) g_rotate_aim_speed = 198;
  if (g_rotate_aim_threshold < 0 || g_rotate_aim_threshold > 95) g_rotate_aim_threshold = 50;
  Log("sony_layout %d\n", g_sony_layout);
  Log("crisp_sprites %d\n", g_crisp_sprites);
  Log("pad_blocks_mouse %d, score_name \"%s\"\n", g_pad_blocks_mouse, g_score_name);
  Log("rotate: analog %d, mode %s, aim speed %d%%, deadzone %d%%, curve %.2f, speed %d%%\n", g_rotate_analog,
      g_rotate_aim ? "aim" : "speed", g_rotate_aim_speed, g_rotate_deadzone, g_rotate_curve, g_rotate_speed);
}

// The settings again whenever grrev_helper.txt changes (the launcher writes it when its Gridrunner Revolution settings
// change - our menu over the game: applied as it resumes). Display settings (borderless, vsync, dpi) take effect only
// at the game's next start; the controls ones at once.
DWORD WINAPI SettingsWatchThread(void*) {
  const std::wstring path = ExeDir() + L"grrev_helper.txt";
  FILETIME last{};
  WIN32_FILE_ATTRIBUTE_DATA a{};
  if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &a)) last = a.ftLastWriteTime;
  for (;;) {
    Sleep(500);
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &a)) continue;
    if (CompareFileTime(&a.ftLastWriteTime, &last) == 0) continue;
    last = a.ftLastWriteTime;
    Sleep(100);   // (the writer done)
    Log("grrev_helper.txt changed: settings read again\n");
    LoadSettings();
  }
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
// ---- audit (owner 2026-12-01: "any effects missing that I'm not picking up on"): every failed Direct3D call the
// game makes - the first 3 of each logged with the error, counts in the 5 s line. A refused texture, render target,
// shader or draw = something not shown.
struct FailCount {
  const char* name;
  int count;
};
FailCount g_fails[24];
int g_fail_kinds = 0, g_fails_new = 0;
HRESULT Check(const char* name, HRESULT hr) {
  if (SUCCEEDED(hr)) return hr;
  int i = 0;
  for (; i < g_fail_kinds && std::strcmp(g_fails[i].name, name) != 0; ++i) {}
  if (i == g_fail_kinds && g_fail_kinds < 24) g_fails[g_fail_kinds++] = {name, 0};
  if (i < 24 && ++g_fails[i].count <= 3) Log("FAILED: %s -> %08lx\n", name, hr);
  ++g_fails_new;
  return hr;
}
std::string FailSummary() {
  std::string out;
  for (int i = 0; i < g_fail_kinds; ++i) out += std::string(out.empty() ? "" : ", ") + g_fails[i].name + " x" +
                                                std::to_string(g_fails[i].count);
  return out;
}

// ---- One frame's drawing, logged (investigation, dump_image = 5: F10 in the game; the next frame is logged whole,
// its textures saved as grrev_tex_*.bmp and the frame as grrev_shot_*.bmp; F11 switches crisp_sprites):
// render targets (size), textures bound (size, ours = a render target), filters, draws, StretchRects, shaders.
bool g_cap = false;
int g_cap_lines = 0;
void CapLog(const char* fmt, ...) {
  if (!g_cap || ++g_cap_lines > 4000) return;
  char buf[512];
  va_list a;
  va_start(a, fmt);
  std::vsnprintf(buf, sizeof buf, fmt, a);
  va_end(a);
  Log("cap %s", buf);
}
std::string SurfDesc(IDirect3DSurface9* s) {
  if (!s) return "null";
  D3DSURFACE_DESC d{};
  if (FAILED(s->GetDesc(&d))) return "?";
  char b[64];
  std::snprintf(b, sizeof b, "%ux%u f%d u%lx", d.Width, d.Height, d.Format, d.Usage);
  return b;
}
std::string TexDesc(IDirect3DBaseTexture9* t) {
  if (!t) return "null";
  char b[96];
  if (t->GetType() == D3DRTYPE_TEXTURE) {
    D3DSURFACE_DESC d{};
    static_cast<IDirect3DTexture9*>(t)->GetLevelDesc(0, &d);
    std::snprintf(b, sizeof b, "%p %ux%u f%d u%lx lv%lu", static_cast<void*>(t), d.Width, d.Height, d.Format, d.Usage,
                  t->GetLevelCount());
  } else {
    std::snprintf(b, sizeof b, "%p type %d", static_cast<void*>(t), t->GetType());
  }
  return b;
}

// ---- Crisp sprites (crisp_sprites; owner 2026-12-04: "a kind of ugly filter on sprites to smooth them out ...
// have them in their crispy glory as an option"). The game samples its textures with linear filtering. It binds
// them mostly without SetTexture (a frame logged with F10: ~875 draws, no SetTexture / SetSamplerState - state
// blocks), so the filter is set at each draw: the texture really bound on stages 0 and 1 (GetTexture); one of its
// own (not a render target: sprites - mostly point sprites -, fonts, pictures) is drawn with POINT MIN / MAG, the
// game's values put back after the draw. Its render targets (512x512: glow, trails, the screen's effects) keep
// their filtering. A first try at SetTexture only made the text crisp (owner: "the ship and sheep ... still
// appear bilinear filtered").
std::unordered_set<void*> g_rt_textures;   // the game's render-target textures
using SetTextureFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, DWORD, IDirect3DBaseTexture9*);   // 65
using SetSamplerFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, DWORD, D3DSAMPLERSTATETYPE, DWORD);  // 69
SetTextureFn g_set_texture = nullptr;
SetSamplerFn g_set_sampler = nullptr;

struct CrispDraw {
  IDirect3DDevice9* dev;
  bool changed[2] = {};
  DWORD saved[2][2] = {};
  explicit CrispDraw(IDirect3DDevice9* d) : dev(d) {
    if (!g_crisp_sprites || !g_set_sampler) return;
    for (DWORD st = 0; st < 2; ++st) {
      IDirect3DBaseTexture9* t = nullptr;
      if (FAILED(dev->GetTexture(st, &t)) || !t) continue;
      const bool rt = g_rt_textures.count(t) != 0;
      t->Release();
      if (rt) continue;
      if (FAILED(dev->GetSamplerState(st, D3DSAMP_MAGFILTER, &saved[st][0]))) saved[st][0] = D3DTEXF_LINEAR;
      if (FAILED(dev->GetSamplerState(st, D3DSAMP_MINFILTER, &saved[st][1]))) saved[st][1] = D3DTEXF_LINEAR;
      if (saved[st][0] == D3DTEXF_POINT && saved[st][1] == D3DTEXF_POINT) continue;
      g_set_sampler(dev, st, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
      g_set_sampler(dev, st, D3DSAMP_MINFILTER, D3DTEXF_POINT);
      changed[st] = true;
    }
  }
  ~CrispDraw() {
    for (DWORD st = 0; st < 2; ++st) {
      if (!changed[st]) continue;
      g_set_sampler(dev, st, D3DSAMP_MAGFILTER, saved[st][0]);
      g_set_sampler(dev, st, D3DSAMP_MINFILTER, saved[st][1]);
    }
  }
};
HRESULT STDMETHODCALLTYPE HookSetTexture(IDirect3DDevice9* dev, DWORD stage, IDirect3DBaseTexture9* tex) {
  if (g_cap) CapLog("  tex %lu %s\n", stage, TexDesc(tex).c_str());
  return g_set_texture(dev, stage, tex);
}
HRESULT STDMETHODCALLTYPE HookSetSampler(IDirect3DDevice9* dev, DWORD stage, D3DSAMPLERSTATETYPE type, DWORD value) {
  if (g_cap && (type == D3DSAMP_MAGFILTER || type == D3DSAMP_MINFILTER))
    CapLog("  filter %lu %s %lu\n", stage, type == D3DSAMP_MAGFILTER ? "mag" : "min", value);
  return g_set_sampler(dev, stage, type, value);
}
// (capture: each texture of its own the frame draws, saved once as grrev_tex_<address>.bmp in the game's folder -
// level 0, A8R8G8B8 / X8R8G8B8 only; the alpha kept in a 32-bit BMP)
std::unordered_set<void*> g_tex_dumped;
void DumpTexture(IDirect3DBaseTexture9* base) {
  if (!base || base->GetType() != D3DRTYPE_TEXTURE || g_rt_textures.count(base) || !g_tex_dumped.insert(base).second) return;
  auto* t = static_cast<IDirect3DTexture9*>(base);
  D3DSURFACE_DESC d{};
  if (FAILED(t->GetLevelDesc(0, &d)) || (d.Format != D3DFMT_A8R8G8B8 && d.Format != D3DFMT_X8R8G8B8)) return;
  D3DLOCKED_RECT lr{};
  if (FAILED(t->LockRect(0, &lr, nullptr, D3DLOCK_READONLY))) {
    Log("cap (texture %p: not lockable)\n", static_cast<void*>(base));
    return;
  }
  wchar_t name[64];
  std::swprintf(name, 64, L"grrev_tex_%p.bmp", static_cast<void*>(base));
  if (FILE* f = _wfopen((ExeDir() + name).c_str(), L"wb")) {
    const DWORD row = d.Width * 4, size = row * d.Height;
    BITMAPFILEHEADER fh{};
    BITMAPINFOHEADER ih{};
    fh.bfType = 0x4d42;
    fh.bfOffBits = sizeof fh + sizeof ih;
    fh.bfSize = fh.bfOffBits + size;
    ih.biSize = sizeof ih;
    ih.biWidth = static_cast<LONG>(d.Width);
    ih.biHeight = -static_cast<LONG>(d.Height);
    ih.biPlanes = 1;
    ih.biBitCount = 32;
    std::fwrite(&fh, sizeof fh, 1, f);
    std::fwrite(&ih, sizeof ih, 1, f);
    for (UINT y = 0; y < d.Height; ++y) std::fwrite(static_cast<BYTE*>(lr.pBits) + y * lr.Pitch, row, 1, f);
    std::fclose(f);
  }
  t->UnlockRect(0);
}
// (investigation, dump_image = 4: the pictures copied into its video-memory textures - UpdateTexture /
// UpdateSurface from a readable copy - saved as grrev_upd_<n>_<w>x<h>.bmp)
void SaveSurfaceBmp(IDirect3DSurface9* src, const wchar_t* tag) {
  D3DSURFACE_DESC d{};
  if (!src || FAILED(src->GetDesc(&d))) return;
  if (d.Format != D3DFMT_A8R8G8B8 && d.Format != D3DFMT_X8R8G8B8) {
    Log("upd: %ux%u format %d (not saved)\n", d.Width, d.Height, d.Format);
    return;
  }
  D3DLOCKED_RECT lr{};
  if (FAILED(src->LockRect(&lr, nullptr, D3DLOCK_READONLY))) {
    Log("upd: %ux%u not lockable\n", d.Width, d.Height);
    return;
  }
  static int n = 0;
  wchar_t name[96];
  std::swprintf(name, 96, L"grrev_upd_%02d_%ux%u%s.bmp", n++, d.Width, d.Height, tag);
  if (FILE* f = _wfopen((ExeDir() + name).c_str(), L"wb")) {
    const DWORD row = d.Width * 4, size = row * d.Height;
    BITMAPFILEHEADER fh{};
    BITMAPINFOHEADER ih{};
    fh.bfType = 0x4d42;
    fh.bfOffBits = sizeof fh + sizeof ih;
    fh.bfSize = fh.bfOffBits + size;
    ih.biSize = sizeof ih;
    ih.biWidth = static_cast<LONG>(d.Width);
    ih.biHeight = -static_cast<LONG>(d.Height);
    ih.biPlanes = 1;
    ih.biBitCount = 32;
    std::fwrite(&fh, sizeof fh, 1, f);
    std::fwrite(&ih, sizeof ih, 1, f);
    for (UINT y = 0; y < d.Height; ++y) std::fwrite(static_cast<BYTE*>(lr.pBits) + y * lr.Pitch, row, 1, f);
    std::fclose(f);
  }
  src->UnlockRect();
}
using UpdSurfFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, IDirect3DSurface9*, const RECT*, IDirect3DSurface9*,
                                              const POINT*);   // 30
using UpdTexFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, IDirect3DBaseTexture9*, IDirect3DBaseTexture9*);  // 31
UpdSurfFn g_upd_surf = nullptr;
UpdTexFn g_upd_tex = nullptr;
HRESULT STDMETHODCALLTYPE HookUpdSurf(IDirect3DDevice9* dev, IDirect3DSurface9* src, const RECT* r, IDirect3DSurface9* dst,
                                      const POINT* p) {
  if (g_dump_image == 4) SaveSurfaceBmp(src, L"_s");
  return g_upd_surf(dev, src, r, dst, p);
}
HRESULT STDMETHODCALLTYPE HookUpdTex(IDirect3DDevice9* dev, IDirect3DBaseTexture9* src, IDirect3DBaseTexture9* dst) {
  if (g_dump_image == 4 && src && src->GetType() == D3DRTYPE_TEXTURE) {
    IDirect3DSurface9* lvl = nullptr;
    if (SUCCEEDED(static_cast<IDirect3DTexture9*>(src)->GetSurfaceLevel(0, &lvl))) {
      SaveSurfaceBmp(lvl, L"_t");
      lvl->Release();
    }
  }
  return g_upd_tex(dev, src, dst);
}
void CapDrawTex(IDirect3DDevice9* dev) {
  if (!g_cap) return;
  IDirect3DBaseTexture9* t = nullptr;
  DWORD mag = 99, mn = 99;
  dev->GetTexture(0, &t);
  dev->GetSamplerState(0, D3DSAMP_MAGFILTER, &mag);
  dev->GetSamplerState(0, D3DSAMP_MINFILTER, &mn);
  IDirect3DPixelShader9* ps = nullptr;
  IDirect3DVertexShader9* vs = nullptr;
  dev->GetPixelShader(&ps);
  dev->GetVertexShader(&vs);
  DWORD psize = 0, sprite = 0;
  dev->GetRenderState(D3DRS_POINTSPRITEENABLE, &sprite);
  dev->GetRenderState(D3DRS_POINTSIZE, &psize);
  CapLog("    uses %s%s mag %lu min %lu ps %p vs %p sprite %lu size %.1f\n", TexDesc(t).c_str(),
         t && g_rt_textures.count(t) ? " (RT)" : "", mag, mn, static_cast<void*>(ps), static_cast<void*>(vs), sprite,
         *reinterpret_cast<float*>(&psize));
  if (ps) ps->Release();
  if (vs) vs->Release();
  DumpTexture(t);
  if (t) t->Release();
}

HRESULT STDMETHODCALLTYPE HookCreateTexture(IDirect3DDevice9* dev, UINT w, UINT h, UINT levels, DWORD usage, D3DFORMAT fmt,
                                            D3DPOOL pool, IDirect3DTexture9** tex, HANDLE* shared) {
  ++g_textures;
  const HRESULT hr = g_create_texture(dev, w, h, levels, usage, fmt, pool, tex, shared);
  if (SUCCEEDED(hr) && tex && *tex) {
    if (usage & D3DUSAGE_RENDERTARGET) {
      g_rt_textures.insert(*tex);
      Log("render-target texture %p %ux%u format %d levels %u\n", static_cast<void*>(*tex), w, h, fmt, levels);
    }
    else g_rt_textures.erase(*tex);   // (an address used again)
  }
  if (FAILED(hr)) Log("  (texture %ux%u levels %u usage %lx format %d pool %d)\n", w, h, levels, usage, fmt, pool);
  else if (g_dump_image == 4 && tex && *tex)
    Log("texture %p %ux%u levels %u usage %lx format %d pool %d\n", static_cast<void*>(*tex), w, h, levels, usage, fmt, pool);
  return Check("CreateTexture", hr);
}
HRESULT STDMETHODCALLTYPE HookSetRenderTarget(IDirect3DDevice9* dev, DWORD index, IDirect3DSurface9* surface) {
  ++g_rt_switches;
  if (g_cap) CapLog("RT %lu %p %s\n", index, static_cast<void*>(surface), SurfDesc(surface).c_str());
  return Check("SetRenderTarget", g_set_rt(dev, index, surface));
}

// The rest of the audited device calls (vtable indices: IDirect3DDevice9).
#define DEV IDirect3DDevice9* dev
using TestCoopFn = HRESULT(STDMETHODCALLTYPE*)(DEV);                                                     // 3
using CreateVBFn = HRESULT(STDMETHODCALLTYPE*)(DEV, UINT, DWORD, DWORD, D3DPOOL, IDirect3DVertexBuffer9**, HANDLE*);  // 26
using CreateIBFn = HRESULT(STDMETHODCALLTYPE*)(DEV, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DIndexBuffer9**, HANDLE*);  // 27
using CreateRTFn = HRESULT(STDMETHODCALLTYPE*)(DEV, UINT, UINT, D3DFORMAT, D3DMULTISAMPLE_TYPE, DWORD, BOOL,
                                               IDirect3DSurface9**, HANDLE*);                           // 28, 29
using StretchFn = HRESULT(STDMETHODCALLTYPE*)(DEV, IDirect3DSurface9*, const RECT*, IDirect3DSurface9*, const RECT*,
                                              D3DTEXTUREFILTERTYPE);                                     // 34
using SceneFn = HRESULT(STDMETHODCALLTYPE*)(DEV);                                                        // 41, 42
using DrawFn = HRESULT(STDMETHODCALLTYPE*)(DEV, D3DPRIMITIVETYPE, UINT, UINT);                          // 81
using DrawIdxFn = HRESULT(STDMETHODCALLTYPE*)(DEV, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT);      // 82
using DrawUPFn = HRESULT(STDMETHODCALLTYPE*)(DEV, D3DPRIMITIVETYPE, UINT, const void*, UINT);           // 83
using DrawIdxUPFn = HRESULT(STDMETHODCALLTYPE*)(DEV, D3DPRIMITIVETYPE, UINT, UINT, UINT, const void*, D3DFORMAT,
                                                const void*, UINT);                                     // 84
using CreateVSFn = HRESULT(STDMETHODCALLTYPE*)(DEV, const DWORD*, IDirect3DVertexShader9**);            // 91
using CreatePSFn = HRESULT(STDMETHODCALLTYPE*)(DEV, const DWORD*, IDirect3DPixelShader9**);             // 106
TestCoopFn g_test_coop = nullptr;
CreateVBFn g_create_vb = nullptr;
CreateIBFn g_create_ib = nullptr;
CreateRTFn g_create_rt = nullptr, g_create_ds = nullptr;
StretchFn g_stretch = nullptr;
SceneFn g_begin_scene = nullptr, g_end_scene = nullptr;
DrawFn g_draw = nullptr;
DrawIdxFn g_draw_idx = nullptr;
DrawUPFn g_draw_up = nullptr;
DrawIdxUPFn g_draw_idx_up = nullptr;
CreateVSFn g_create_vs = nullptr;
CreatePSFn g_create_ps = nullptr;
HRESULT STDMETHODCALLTYPE HookTestCoop(DEV) {
  const HRESULT hr = g_test_coop(dev);
  static HRESULT last = S_OK;
  if (hr != last) Log("device state: %08lx%s\n", hr, hr == D3DERR_DEVICELOST ? " (lost)" : hr == D3DERR_DEVICENOTRESET
                                                                                            ? " (needs a reset)" : "");
  last = hr;
  return hr;
}
HRESULT STDMETHODCALLTYPE HookCreateVB(DEV, UINT len, DWORD usage, DWORD fvf, D3DPOOL pool, IDirect3DVertexBuffer9** out,
                                       HANDLE* sh) {
  return Check("CreateVertexBuffer", g_create_vb(dev, len, usage, fvf, pool, out, sh));
}
HRESULT STDMETHODCALLTYPE HookCreateIB(DEV, UINT len, DWORD usage, D3DFORMAT fmt, D3DPOOL pool, IDirect3DIndexBuffer9** out,
                                       HANDLE* sh) {
  return Check("CreateIndexBuffer", g_create_ib(dev, len, usage, fmt, pool, out, sh));
}
HRESULT STDMETHODCALLTYPE HookCreateRT(DEV, UINT w, UINT h, D3DFORMAT f, D3DMULTISAMPLE_TYPE ms, DWORD q, BOOL lock,
                                       IDirect3DSurface9** out, HANDLE* sh) {
  return Check("CreateRenderTarget", g_create_rt(dev, w, h, f, ms, q, lock, out, sh));
}
HRESULT STDMETHODCALLTYPE HookCreateDS(DEV, UINT w, UINT h, D3DFORMAT f, D3DMULTISAMPLE_TYPE ms, DWORD q, BOOL discard,
                                       IDirect3DSurface9** out, HANDLE* sh) {
  return Check("CreateDepthStencilSurface", g_create_ds(dev, w, h, f, ms, q, discard, out, sh));
}
HRESULT STDMETHODCALLTYPE HookStretch(DEV, IDirect3DSurface9* src, const RECT* sr, IDirect3DSurface9* dst, const RECT* dr,
                                      D3DTEXTUREFILTERTYPE filter) {
  if (g_cap) CapLog("StretchRect %s -> %s filter %d\n", SurfDesc(src).c_str(), SurfDesc(dst).c_str(), filter);
  return Check("StretchRect", g_stretch(dev, src, sr, dst, dr, filter));
}
HRESULT STDMETHODCALLTYPE HookBeginScene(DEV) { return Check("BeginScene", g_begin_scene(dev)); }
HRESULT STDMETHODCALLTYPE HookEndScene(DEV) { return Check("EndScene", g_end_scene(dev)); }
HRESULT STDMETHODCALLTYPE HookDraw(DEV, D3DPRIMITIVETYPE t, UINT a, UINT b) {
  if (g_cap) CapLog("  draw t%d n%u\n", t, b);
  CapDrawTex(dev);
  CrispDraw crisp(dev);
  return Check("DrawPrimitive", g_draw(dev, t, a, b)); }
HRESULT STDMETHODCALLTYPE HookDrawIdx(DEV, D3DPRIMITIVETYPE t, INT a, UINT b, UINT c, UINT d, UINT e) {
  if (g_cap) CapLog("  drawidx t%d verts %u n%u\n", t, c, e);
  CapDrawTex(dev);
  CrispDraw crisp(dev);
  return Check("DrawIndexedPrimitive", g_draw_idx(dev, t, a, b, c, d, e));
}
HRESULT STDMETHODCALLTYPE HookDrawUP(DEV, D3DPRIMITIVETYPE t, UINT n, const void* v, UINT stride) {
  if (g_cap) {
    const float* f = static_cast<const float*>(v);
    const float* g2 = reinterpret_cast<const float*>(static_cast<const BYTE*>(v) + stride * 2);
    CapLog("  drawUP t%d n%u stride %u v0 %.1f %.1f %.2f v2 %.1f %.1f %.2f\n", t, n, stride, f[0], f[1], f[2], g2[0], g2[1],
           g2[2]);
  }
  CapDrawTex(dev);
  CrispDraw crisp(dev);
  return Check("DrawPrimitiveUP", g_draw_up(dev, t, n, v, stride));
}
HRESULT STDMETHODCALLTYPE HookDrawIdxUP(DEV, D3DPRIMITIVETYPE t, UINT a, UINT b, UINT c, const void* i, D3DFORMAT f,
                                        const void* v, UINT stride) {
  CrispDraw crisp(dev);
  return Check("DrawIndexedPrimitiveUP", g_draw_idx_up(dev, t, a, b, c, i, f, v, stride));
}
HRESULT STDMETHODCALLTYPE HookCreateVS(DEV, const DWORD* code, IDirect3DVertexShader9** out) {
  return Check("CreateVertexShader", g_create_vs(dev, code, out));
}
HRESULT STDMETHODCALLTYPE HookCreatePS(DEV, const DWORD* code, IDirect3DPixelShader9** out) {
  return Check("CreatePixelShader", g_create_ps(dev, code, out));
}
#undef DEV

// ---- the music visualiser's input (audit): the game listens to the Windows default RECORDING device through
// DirectSound capture (its readme) - not its own music. What it gets is measured where it reads the buffer (Unlock:
// the region it just read): bytes, peak and RMS of the 16-bit samples, in the 5 s line. Near 0 while music plays =
// its music-reactive effects hear nothing.
double g_cap_sumsq = 0;
long long g_cap_samples = 0;
int g_cap_peak = 0;
long long g_cap_bytes = 0;
bool g_cap_16bit = true;
void Measure(const void* p, DWORD bytes) {
  if (!p || !bytes) return;
  g_cap_bytes += bytes;
  if (!g_cap_16bit) return;
  const auto* v = static_cast<const short*>(p);
  for (DWORD i = 0; i < bytes / 2; ++i) {
    const int a = v[i] < 0 ? -v[i] : v[i];
    if (a > g_cap_peak) g_cap_peak = a;
    g_cap_sumsq += double(v[i]) * v[i];
  }
  g_cap_samples += bytes / 2;
}

// ---- loopback (owner 2026-12-01, after the audit: the visualiser got pure silence from the headset microphone): a
// thread records what the PC plays on its default output (WASAPI loopback - the game's own music among it, as "Stereo
// Mix" gave it in 2010), converted to the game's capture format (its rate, 2 channels, 16 bit) into a 1 s ring; each
// Lock of the game's capture buffer gets the ring's latest samples written into the region before the game reads it.
CRITICAL_SECTION g_ring_lock;
short g_ring[2 * 96000];   // stereo frames (up to 96 kHz a second)
long long g_ring_written = 0;   // frames written in all
int g_ring_frames = 44100;
int g_out_rate = 44100;
bool g_loop_started = false;

void RingPut(short l, short r) {
  const int i = int(g_ring_written % g_ring_frames);
  g_ring[2 * i] = l, g_ring[2 * i + 1] = r;
  ++g_ring_written;
}

// The latest `frames` frames into `out` (16-bit, `channels` 1 or 2).
void RingTake(short* out, DWORD frames, int channels) {
  EnterCriticalSection(&g_ring_lock);
  const long long have = g_ring_written < g_ring_frames ? g_ring_written : g_ring_frames;
  for (DWORD k = 0; k < frames; ++k) {
    const long long back = (long long)frames - k;   // k = 0 is the oldest of them
    short l = 0, r = 0;
    if (back <= have) {
      const int i = int((g_ring_written - back) % g_ring_frames);
      l = g_ring[2 * i], r = g_ring[2 * i + 1];
    }
    if (channels == 2) out[2 * k] = l, out[2 * k + 1] = r;
    else out[k] = short((l + r) / 2);
  }
  LeaveCriticalSection(&g_ring_lock);
}

DWORD WINAPI LoopbackThread(LPVOID) {
  CoInitializeEx(nullptr, COINIT_MULTITHREADED);
  for (int attempt = 0;; ++attempt) {   // (again after the output device changes or goes away)
    IMMDeviceEnumerator* en = nullptr;
    IMMDevice* dev = nullptr;
    IAudioClient* client = nullptr;
    IAudioCaptureClient* cap = nullptr;
    WAVEFORMATEX* mix = nullptr;
    HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator),
                                  reinterpret_cast<void**>(&en));
    if (SUCCEEDED(hr)) hr = en->GetDefaultAudioEndpoint(eRender, eConsole, &dev);
    if (SUCCEEDED(hr)) hr = dev->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&client));
    if (SUCCEEDED(hr)) hr = client->GetMixFormat(&mix);
    if (SUCCEEDED(hr)) hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK, 2000000, 0, mix,
                                               nullptr);
    if (SUCCEEDED(hr)) hr = client->GetService(__uuidof(IAudioCaptureClient), reinterpret_cast<void**>(&cap));
    if (SUCCEEDED(hr)) hr = client->Start();
    bool is_float = false;
    if (SUCCEEDED(hr)) {
      const WORD tag = mix->wFormatTag == WAVE_FORMAT_EXTENSIBLE
                           ? WORD(reinterpret_cast<WAVEFORMATEXTENSIBLE*>(mix)->SubFormat.Data1)
                           : mix->wFormatTag;
      is_float = tag == WAVE_FORMAT_IEEE_FLOAT && mix->wBitsPerSample == 32;
      const bool ok = is_float || (tag == WAVE_FORMAT_PCM && mix->wBitsPerSample == 16);
      Log("loopback: the PC's output, %lu Hz, %u ch, %u bit %s%s\n", mix->nSamplesPerSec, mix->nChannels,
          mix->wBitsPerSample, is_float ? "float" : "PCM", ok ? "" : " - a format we don't read: off");
      if (!ok) hr = E_FAIL;
    } else {
      Log("loopback: not started (%08lx)%s\n", hr, attempt ? "" : " - the visualiser stays on the microphone");
    }
    // Resampling: the output's frames to g_out_rate, linear between neighbours.
    double pos = 0;
    float prev_l = 0, prev_r = 0;
    const double step = SUCCEEDED(hr) ? double(mix->nSamplesPerSec) / g_out_rate : 1;
    while (SUCCEEDED(hr)) {
      Sleep(10);
      UINT32 packet = 0;
      hr = cap->GetNextPacketSize(&packet);
      while (SUCCEEDED(hr) && packet) {
        BYTE* data = nullptr;
        UINT32 frames = 0;
        DWORD flags = 0;
        hr = cap->GetBuffer(&data, &frames, &flags, nullptr, nullptr);
        if (FAILED(hr)) break;
        EnterCriticalSection(&g_ring_lock);
        for (UINT32 f = 0; f < frames; ++f) {
          float l = 0, r = 0;
          if (!(flags & AUDCLNT_BUFFERFLAGS_SILENT)) {
            const int ch = mix->nChannels;
            if (is_float) {
              const float* v = reinterpret_cast<const float*>(data) + size_t(f) * ch;
              l = v[0], r = ch > 1 ? v[1] : v[0];
            } else {
              const short* v = reinterpret_cast<const short*>(data) + size_t(f) * ch;
              l = v[0] / 32768.f, r = (ch > 1 ? v[1] : v[0]) / 32768.f;
            }
          }
          // emit the output frames that fall between the previous input frame and this one
          while (pos <= 1.0) {
            const float a = float(pos);
            const float ol = prev_l + (l - prev_l) * a, orr = prev_r + (r - prev_r) * a;
            auto clip = [](float x) { return short(x > 1.f ? 32767 : x < -1.f ? -32768 : int(x * 32767.f)); };
            RingPut(clip(ol), clip(orr));
            pos += step;
          }
          pos -= 1.0;
          prev_l = l, prev_r = r;
        }
        LeaveCriticalSection(&g_ring_lock);
        cap->ReleaseBuffer(frames);
        hr = cap->GetNextPacketSize(&packet);
      }
    }
    if (client) client->Stop();
    if (cap) cap->Release();
    if (client) client->Release();
    if (dev) dev->Release();
    if (en) en->Release();
    if (mix) CoTaskMemFree(mix);
    if (attempt < 3) Log("loopback: stopped (%08lx) - trying again in 2 s\n", hr);
    Sleep(2000);
  }
}

void StartLoopback(int rate) {
  if (!g_loopback || g_loop_started) return;
  g_loop_started = true;
  g_out_rate = rate > 8000 && rate <= 96000 ? rate : 44100;
  g_ring_frames = g_out_rate;
  InitializeCriticalSection(&g_ring_lock);
  if (HANDLE t = CreateThread(nullptr, 0, LoopbackThread, nullptr, 0, nullptr)) CloseHandle(t);
}

int g_cap_channels = 2;
using CapLockFn = HRESULT(STDMETHODCALLTYPE*)(IDirectSoundCaptureBuffer*, DWORD, DWORD, void**, DWORD*, void**, DWORD*,
                                              DWORD);   // 8
CapLockFn g_cap_lock = nullptr;
HRESULT STDMETHODCALLTYPE HookCapLock(IDirectSoundCaptureBuffer* b, DWORD offset, DWORD bytes, void** p1, DWORD* n1,
                                      void** p2, DWORD* n2, DWORD flags) {
  const HRESULT hr = g_cap_lock(b, offset, bytes, p1, n1, p2, n2, flags);
  if (SUCCEEDED(hr) && g_loop_started && g_cap_16bit) {   // the game is about to read these: the PC's sound in them
    const int frame_bytes = 2 * g_cap_channels;
    const DWORD f1 = p1 && n1 && *p1 ? *n1 / frame_bytes : 0, f2 = p2 && n2 && *p2 ? *n2 / frame_bytes : 0;
    static short tmp[2 * 96000];
    const DWORD total = f1 + f2 <= 96000 ? f1 + f2 : 0;
    if (total) {
      RingTake(tmp, total, g_cap_channels);
      if (f1) std::memcpy(*p1, tmp, size_t(f1) * frame_bytes);
      if (f2) std::memcpy(*p2, tmp + size_t(f1) * g_cap_channels, size_t(f2) * frame_bytes);
    }
  }
  return hr;
}

using CapUnlockFn = HRESULT(STDMETHODCALLTYPE*)(IDirectSoundCaptureBuffer*, void*, DWORD, void*, DWORD);   // 11
using CapCreateBufFn = HRESULT(STDMETHODCALLTYPE*)(IDirectSoundCapture*, LPCDSCBUFFERDESC, IDirectSoundCaptureBuffer**,
                                                   IUnknown*);   // 3
CapUnlockFn g_cap_unlock = nullptr;
CapCreateBufFn g_cap_create_buf = nullptr;
HRESULT STDMETHODCALLTYPE HookCapUnlock(IDirectSoundCaptureBuffer* b, void* p1, DWORD n1, void* p2, DWORD n2) {
  Measure(p1, n1);
  Measure(p2, n2);
  return g_cap_unlock(b, p1, n1, p2, n2);
}
HRESULT STDMETHODCALLTYPE HookCapCreateBuf(IDirectSoundCapture* c, LPCDSCBUFFERDESC d, IDirectSoundCaptureBuffer** out,
                                           IUnknown* outer) {
  const HRESULT hr = g_cap_create_buf(c, d, out, outer);
  if (d && d->lpwfxFormat) {
    const WAVEFORMATEX* f = d->lpwfxFormat;
    g_cap_16bit = f->wBitsPerSample == 16;
    g_cap_channels = f->nChannels == 1 ? 1 : 2;
    if (g_cap_16bit && f->nChannels <= 2) StartLoopback(int(f->nSamplesPerSec));
    Log("capture buffer: %lu bytes, %u ch, %lu Hz, %u bit -> %08lx\n", d->dwBufferBytes, f->nChannels, f->nSamplesPerSec,
        f->wBitsPerSample, hr);
  }
  if (SUCCEEDED(hr) && out && *out)
    PatchVtbl(*out, 11, reinterpret_cast<void*>(&HookCapUnlock), reinterpret_cast<void**>(&g_cap_unlock));
  if (SUCCEEDED(hr) && out && *out && g_loopback)
    PatchVtbl(*out, 8, reinterpret_cast<void*>(&HookCapLock), reinterpret_cast<void**>(&g_cap_lock));
  return hr;
}
void ListCaptureDevices();
void HookCapture(IDirectSoundCapture* c, const GUID* device) {
  ListCaptureDevices();   // (here, not in DllMain: no library loading under the loader lock)
  Log("DirectSound capture created (device: %s)\n", device ? "a chosen one" : "the Windows default recording device");
  PatchVtbl(c, 3, reinterpret_cast<void*>(&HookCapCreateBuf), reinterpret_cast<void**>(&g_cap_create_buf));
}
using DSCCreateFn = HRESULT(WINAPI*)(LPCGUID, LPDIRECTSOUNDCAPTURE*, LPUNKNOWN);
using DSCCreate8Fn = HRESULT(WINAPI*)(LPCGUID, LPDIRECTSOUNDCAPTURE8*, LPUNKNOWN);
DSCCreateFn g_dsc_create = nullptr;
DSCCreate8Fn g_dsc_create8 = nullptr;
HRESULT WINAPI HookDSCCreate(LPCGUID g, LPDIRECTSOUNDCAPTURE* out, LPUNKNOWN outer) {
  const HRESULT hr = g_dsc_create(g, out, outer);
  if (SUCCEEDED(hr) && out && *out) HookCapture(*out, g);
  return hr;
}
HRESULT WINAPI HookDSCCreate8(LPCGUID g, LPDIRECTSOUNDCAPTURE8* out, LPUNKNOWN outer) {
  const HRESULT hr = g_dsc_create8(g, out, outer);
  if (SUCCEEDED(hr) && out && *out) HookCapture(*out, g);
  return hr;
}
BOOL CALLBACK ListCaptureDevice(LPGUID guid, LPCSTR desc, LPCSTR, LPVOID) {
  Log("  recording device: %s%s\n", desc, guid ? "" : " (the default)");
  return TRUE;
}
void ListCaptureDevices() {
  HMODULE ds = LoadLibraryW(L"dsound.dll");
  using EnumFn = HRESULT(WINAPI*)(LPDSENUMCALLBACKA, LPVOID);
  auto e = ds ? reinterpret_cast<EnumFn>(GetProcAddress(ds, "DirectSoundCaptureEnumerateA")) : nullptr;
  if (e) e(ListCaptureDevice, nullptr);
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

// (capture: the frame as drawn, saved as grrev_shot_<n>_crisp<0|1>.bmp - 24-bit)
void SaveBackBuffer(IDirect3DDevice9* dev) {
  IDirect3DSurface9* bb = nullptr;
  if (FAILED(dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) || !bb) return;
  D3DSURFACE_DESC d{};
  bb->GetDesc(&d);
  IDirect3DSurface9* sys = nullptr;
  if (SUCCEEDED(dev->CreateOffscreenPlainSurface(d.Width, d.Height, d.Format, D3DPOOL_SYSTEMMEM, &sys, nullptr)) &&
      SUCCEEDED(dev->GetRenderTargetData(bb, sys))) {
    D3DLOCKED_RECT lr{};
    if (SUCCEEDED(sys->LockRect(&lr, nullptr, D3DLOCK_READONLY))) {
      static int n = 0;
      wchar_t name[64];
      std::swprintf(name, 64, L"grrev_shot_%d_crisp%d.bmp", n++, g_crisp_sprites);
      if (FILE* f = _wfopen((ExeDir() + name).c_str(), L"wb")) {
        const DWORD row = d.Width * 4, size = row * d.Height;
        BITMAPFILEHEADER fh{};
        BITMAPINFOHEADER ih{};
        fh.bfType = 0x4d42;
        fh.bfOffBits = sizeof fh + sizeof ih;
        fh.bfSize = fh.bfOffBits + size;
        ih.biSize = sizeof ih;
        ih.biWidth = static_cast<LONG>(d.Width);
        ih.biHeight = -static_cast<LONG>(d.Height);
        ih.biPlanes = 1;
        ih.biBitCount = 32;
        std::fwrite(&fh, sizeof fh, 1, f);
        std::fwrite(&ih, sizeof ih, 1, f);
        for (UINT y = 0; y < d.Height; ++y) std::fwrite(static_cast<BYTE*>(lr.pBits) + y * lr.Pitch, row, 1, f);
        std::fclose(f);
        Log("cap: frame saved (%ux%u format %d)\n", d.Width, d.Height, d.Format);
      }
      sys->UnlockRect();
    }
  } else {
    Log("cap: frame not saved\n");
  }
  if (sys) sys->Release();
  bb->Release();
}

HRESULT STDMETHODCALLTYPE HookPresent(IDirect3DDevice9* dev, const RECT* src, const RECT* dst, HWND w, const RGNDATA* rgn) {
  {
    static bool f10 = false;
    const bool down = g_dump_image == 5 && (GetAsyncKeyState(VK_F10) & 0x8000) != 0;
    static bool f11 = false;   // (dump_image = 5 only: F10 logs a frame + saves it, F11 switches crisp_sprites)
    const bool down11 = g_dump_image == 5 && (GetAsyncKeyState(VK_F11) & 0x8000) != 0;
    if (down11 && !f11) {
      g_crisp_sprites = !g_crisp_sprites;
      Log("F11: crisp_sprites %d\n", g_crisp_sprites);
    }
    f11 = down11;
    if (g_cap) {
      g_cap = false;
      Log("cap end of frame (%d lines)\n", g_cap_lines);
      SaveBackBuffer(dev);
    } else if (down && !f10) {
      g_cap = true;
      g_cap_lines = 0;
      Log("cap frame start\n");
    }
    f10 = down;
  }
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
    if (g_cap_bytes || g_cap_create_buf)
      Log("  visualiser input: %.0f bytes/s, peak %.1f%%, rms %.2f%%\n", g_cap_bytes / s, g_cap_peak * 100.0 / 32768,
          g_cap_samples ? std::sqrt(g_cap_sumsq / double(g_cap_samples)) * 100.0 / 32768 : 0.0);
    if (g_fails_new) Log("  failed calls so far: %s\n", FailSummary().c_str());
    frames = 0, work = work_max = 0, g_textures = g_rt_switches = 0;
    g_cap_bytes = 0, g_cap_peak = 0, g_cap_sumsq = 0, g_cap_samples = 0, g_fails_new = 0;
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
    PatchVtbl(*out, 65, reinterpret_cast<void*>(&HookSetTexture), reinterpret_cast<void**>(&g_set_texture));
    PatchVtbl(*out, 30, reinterpret_cast<void*>(&HookUpdSurf), reinterpret_cast<void**>(&g_upd_surf));
    PatchVtbl(*out, 31, reinterpret_cast<void*>(&HookUpdTex), reinterpret_cast<void**>(&g_upd_tex));
    PatchVtbl(*out, 69, reinterpret_cast<void*>(&HookSetSampler), reinterpret_cast<void**>(&g_set_sampler));
    PatchVtbl(*out, 37, reinterpret_cast<void*>(&HookSetRenderTarget), reinterpret_cast<void**>(&g_set_rt));
    PatchVtbl(*out, 3, reinterpret_cast<void*>(&HookTestCoop), reinterpret_cast<void**>(&g_test_coop));
    PatchVtbl(*out, 26, reinterpret_cast<void*>(&HookCreateVB), reinterpret_cast<void**>(&g_create_vb));
    PatchVtbl(*out, 27, reinterpret_cast<void*>(&HookCreateIB), reinterpret_cast<void**>(&g_create_ib));
    PatchVtbl(*out, 28, reinterpret_cast<void*>(&HookCreateRT), reinterpret_cast<void**>(&g_create_rt));
    PatchVtbl(*out, 29, reinterpret_cast<void*>(&HookCreateDS), reinterpret_cast<void**>(&g_create_ds));
    PatchVtbl(*out, 34, reinterpret_cast<void*>(&HookStretch), reinterpret_cast<void**>(&g_stretch));
    PatchVtbl(*out, 41, reinterpret_cast<void*>(&HookBeginScene), reinterpret_cast<void**>(&g_begin_scene));
    PatchVtbl(*out, 42, reinterpret_cast<void*>(&HookEndScene), reinterpret_cast<void**>(&g_end_scene));
    PatchVtbl(*out, 81, reinterpret_cast<void*>(&HookDraw), reinterpret_cast<void**>(&g_draw));
    PatchVtbl(*out, 82, reinterpret_cast<void*>(&HookDrawIdx), reinterpret_cast<void**>(&g_draw_idx));
    PatchVtbl(*out, 83, reinterpret_cast<void*>(&HookDrawUP), reinterpret_cast<void**>(&g_draw_up));
    PatchVtbl(*out, 84, reinterpret_cast<void*>(&HookDrawIdxUP), reinterpret_cast<void**>(&g_draw_idx_up));
    PatchVtbl(*out, 91, reinterpret_cast<void*>(&HookCreateVS), reinterpret_cast<void**>(&g_create_vs));
    PatchVtbl(*out, 106, reinterpret_cast<void*>(&HookCreatePS), reinterpret_cast<void**>(&g_create_ps));
  }
  return hr;
}

// ---- Analog rotation (owner 2026-12-04: "the right stick ... wide deadzone, no analog effect from distance of
// pushes"; once it rotated the wrong way at the start, then flipped) ----
// What the game does (its decrypted code, base 0x400000, no relocation; NOTES "Gridrunner Revolution"): the engine
// reads the pad (0x416740: per axis 20% deadzone, then linear 0..1) and the profile maps rotate X to an axis (pad 0:
// index at G+0x155370, G = [0x54d54c]; the Xbox default 3 = lRx). The rotation code (0x468f90) then sets the turn rate
// [0x89f238] (radians a frame, added to the ship's angle by 0x44d6c0): in pad mode ([mode+0x32a4] != 0) |x| <= 0.1
// -> 0, else a FIXED -/+0.1 (x > 0 -> -0.1) - digital, its dead area ~28% of the travel. Out of pad mode (keys / mouse
// buttons) the stick's sign is the OTHER way round (x < -0.1 -> -0.1). Owner's pad test: the out-of-pad-mode way is
// the right one (with the pad-mode sign "left / right was reversed for the whole run").
// Ours: 0x469046 (the "pad mode?" test, 9 bytes) jumps to RotateStub. With the right stick (the RAW axis the profile
// names, from our GetDeviceState hook) past rotate_deadzone it sets the rate itself - sign(x) x 0.1 x speed x
// ((|x| - dz) / (1 - dz)) ^ curve, the same sign whatever the mode - and skips the game's choice; else the game's
// own code runs as it was (keys, mouse buttons, a centred stick). One more reader, 0x459756 (a thrust: the ship
// pushed along its angle while |rate| > 0.1), compares with a tiny number instead (0x45975e: fcomp qword [0x4c56e0]
// -> our g_turn_threshold), as any turn counted there before.
// Aim mode (rotate_mode = aim, owner 2026-12-04: "a traditional twin stick control ... rotate quickly"): the ship
// (esi at 0x469046; its angle at +0x153c, radians in -pi..pi, wrapped by 0x44d6c0) turns toward the stick's
// direction - target atan2(x, -y) of the raw rotate X / Y axes (profile G+0x155370 / +0x155374): the game moves a
// ship along (sin a, -cos a) (its thrust, 0x459785), so 0 = up the screen and a larger angle = clockwise, as a push
// right turns it (owner-checked) - at up to rotate_aim_speed, exactly onto it in the last frame; let go = it keeps
// its heading. Past the radial deadzone the thrust check sees a turn even when lined up (threshold -1).
volatile LONG g_raw_axes[6] = {};   // pad 0 (the game's first joystick): lX lY lZ lRx lRy lRz, as read
volatile LONG g_raw_valid = 0;
double g_turn_threshold = 1e-6;   // the thrust check's (was 0.1; -1 while the aim stick is held)
__declspec(align(16)) BYTE g_fx_save[512];
int g_rotate_took = 0;

float RawAxis(LONG idx) {
  float v = static_cast<float>(g_raw_axes[idx]) / 1000.0f;   // (the game sets the range -1000..1000)
  return v > 1.0f ? 1.0f : v < -1.0f ? -1.0f : v;
}

extern "C" int __cdecl AnalogRotate(BYTE* ship) {
  if (!g_rotate_analog) {   // (the game's own, exactly: its thrust check at 0.1 again)
    g_turn_threshold = 0.1;
    return 0;
  }
  g_turn_threshold = 1e-6;
  if (!g_raw_valid) return 0;
  const DWORD_PTR g = *reinterpret_cast<DWORD_PTR*>(0x54d54c);
  if (!g) return 0;
  const LONG idx = *reinterpret_cast<LONG*>(g + 0x155370);
  if (idx < 0 || idx > 5) return 0;   // (mapped to something we don't read: the game's own)
  const float x = RawAxis(idx);
  const float dz = static_cast<float>(g_rotate_deadzone) / 100.0f;
  const LONG idy = *reinterpret_cast<LONG*>(g + 0x155374);
  if (g_rotate_aim && ship && idy >= 0 && idy <= 5) {
    // The aim: set while the stick is pushed past rotate_aim_threshold; between the deadzone and that it is kept
    // (a flick's spring-back overshoots the centre - read as an aim the other way, it spun the ship); let go, the
    // ship finishes its turn to it, then the game's own (keys, mouse buttons) again. A turn not finished 0.5 s
    // after letting go is dropped (a new life faces up again).
    static float target = 0.0f;
    static bool turning = false;
    static int released = 0;
    const float y = RawAxis(idy);
    const float mag = std::sqrt(x * x + y * y);
    const float aim_at = std::fmax(dz, static_cast<float>(g_rotate_aim_threshold) / 100.0f);
    const bool held = mag > dz;
    if (mag >= aim_at) {
      target = std::atan2(x, -y);
      turning = true;
    }
    released = held ? 0 : released + 1;
    if (released > 30) turning = false;
    if (!turning) return 0;
    const float pi = 3.14159265f;
    const float angle = *reinterpret_cast<float*>(ship + 0x153c);
    float d = target - angle;
    while (d > pi) d -= 2.0f * pi;
    while (d <= -pi) d += 2.0f * pi;
    const float most = 0.1f * static_cast<float>(g_rotate_aim_speed) / 100.0f;
    if (g_rotate_aim_speed > 0 && d > most) d = most;
    else if (g_rotate_aim_speed > 0 && d < -most) d = -most;
    else if (!held) turning = false;   // (lands on it this frame: done)
    *reinterpret_cast<float*>(0x89f238) = d;
    g_turn_threshold = held ? -1.0 : 1e30;   // (finishing a turn after letting go: no turn held, as for the game)
    return 1;
  }
  const float a = std::fabs(x);
  if (a <= dz) return 0;
  float t = (a - dz) / (1.0f - dz);
  if (t > 1.0f) t = 1.0f;
  const float rate = 0.1f * static_cast<float>(g_rotate_speed) / 100.0f * std::pow(t, g_rotate_curve);
  *reinterpret_cast<float*>(0x89f238) = x > 0.0f ? rate : -rate;
  return 1;
}

// At 0x469046 the FPU holds (0.1f, 0.1, 0); ecx = the mode block; the game goes on at 0x469102 with one entry (0).
__declspec(naked) void RotateStub() {
  __asm {
    pushad
    fxsave g_fx_save
    fninit                            // (an empty x87 stack for the C code; fxrstor puts it all back)
    push esi                          // the ship
    call AnalogRotate
    add esp, 4
    mov g_rotate_took, eax
    fxrstor g_fx_save
    popad
    cmp g_rotate_took, 0
    jne ours
    cmp dword ptr [ecx + 0x32a4], 0   // the game's own: pad mode?
    je not_pad
    push 0x46904f
    ret
  not_pad:
    push 0x46908f
    ret
  ours:
    fstp st(0)
    fstp st(0)
    push 0x469102
    ret
  }
}

bool PatchCode(DWORD addr, const BYTE* expect, const BYTE* with, size_t n, const char* what) {
  auto* p = reinterpret_cast<BYTE*>(addr);
  if (std::memcmp(p, expect, n) != 0) {
    Log("%s: code at %lx is not as expected - not patched\n", what, addr);
    return false;
  }
  DWORD old = 0;
  VirtualProtect(p, n, PAGE_EXECUTE_READWRITE, &old);
  std::memcpy(p, with, n);
  VirtualProtect(p, n, old, &old);
  FlushInstructionCache(GetCurrentProcess(), p, n);
  return true;
}

void InstallAnalogRotate() {
  static const BYTE test_old[9] = {0x83, 0xb9, 0xa4, 0x32, 0x00, 0x00, 0x00, 0x74, 0x40};
  BYTE test_new[9] = {0xe9, 0, 0, 0, 0, 0x90, 0x90, 0x90, 0x90};
  const DWORD rel = reinterpret_cast<DWORD>(&RotateStub) - (0x469046 + 5);
  std::memcpy(test_new + 1, &rel, 4);
  static const BYTE thrust_old[6] = {0xdc, 0x1d, 0xe0, 0x56, 0x4c, 0x00};
  BYTE thrust_new[6] = {0xdc, 0x1d, 0, 0, 0, 0};
  const DWORD tiny = reinterpret_cast<DWORD>(&g_turn_threshold);
  std::memcpy(thrust_new + 2, &tiny, 4);
  // both or neither (the thrust check first: harmless alone)
  if (!PatchCode(0x45975e, thrust_old, thrust_new, 6, "analog rotation (thrust check)")) return;
  if (!PatchCode(0x469046, test_old, test_new, 9, "analog rotation")) {
    PatchCode(0x45975e, thrust_new, thrust_old, 6, "analog rotation (thrust check undone)");
    return;
  }
  Log("analog rotation installed\n");
}

// ---- The high-score name filled in (owner 2026-12-04: "the game asks for our name for the scoreboard ... set our
// GRRev name, and have it auto-fill and complete") ----
// A game whose score makes the profile's 8-entry table (0x48d660) opens the name entry: UI state [0x59c690] = 0x3c,
// and every frame 0x435900 calls the letter-picker widget 0x48dad0 (buffer 0x5a0268; argument 18 = 0x5a02e8, the
// "don't send it online" flag; returns 0x1e once confirmed). On confirming, the widget writes the name into the
// buffer, copies it (0x40 bytes) to the profile's last name ([G+0x15691c]+0x3b06, "DAD" in the owner's save), sets
// [0x5a02e8] from its own switch and [0xf136ec] = 0; the game then copies the buffer to 0x5a0300 and inserts it in
// the table (0x48d760), saved as before. With 0x5a02e8 = 0 it would go on to Llamasoft's online scoreboard (state
// 0x12c, "syncronizing") - long gone. Ours: the call at 0x435900 -> NameStub: with a score_name it does what the
// widget's confirm does - the name in the buffer and the profile, the online flag 1 (not sent) - and returns 0x1e
// at once (no picker shown); without one it goes on to the widget as it was. Found from memory snapshots (dump_image
// = 3: the buffer went "" -> "_" -> letters -> JOHN) and the code around them.
void FillScoreName() {
  static bool logged = false;
  char* buf = reinterpret_cast<char*>(0x5a0268);
  std::strcpy(buf, g_score_name);
  const DWORD_PTR g = *reinterpret_cast<DWORD_PTR*>(0x54d54c);
  if (g) {
    if (BYTE* prof = *reinterpret_cast<BYTE**>(g + 0x15691c)) {
      std::memset(prof + 0x3b06, 0, 0x40);
      std::strncpy(reinterpret_cast<char*>(prof + 0x3b06), g_score_name, 0x3f);
    }
  }
  *reinterpret_cast<DWORD*>(0x5a02e8) = 1;   // (not sent online)
  *reinterpret_cast<DWORD*>(0xf136ec) = 0;
  if (!logged) {
    logged = true;
    Log("high score: name \"%s\" filled in\n", g_score_name);
  }
}

__declspec(naked) void NameStub() {
  __asm {
    cmp byte ptr g_score_name, 0
    je game_own
    pushad
    call FillScoreName
    popad
    mov eax, 0x1e
    ret
  game_own:
    push 0x48dad0   // (a tail jump: the widget returns to the game's call)
    ret
  }
}

void InstallNameFill() {
  static const BYTE call_old[5] = {0xe8, 0xcb, 0x81, 0x05, 0x00};   // call 0x48dad0
  BYTE call_new[5] = {0xe8, 0, 0, 0, 0};
  const DWORD rel = reinterpret_cast<DWORD>(&NameStub) - (0x435900 + 5);
  std::memcpy(call_new + 1, &rel, 4);
  if (PatchCode(0x435900, call_old, call_new, 5, "high-score name")) Log("high-score name fill installed\n");
}

// ---- the pad (DirectInput 8: the game polls GetDeviceState; from the Space Giraffe helper's investigation hooks) ----
// B presses Esc (owner 2026-12-01: in the game's menus any button confirms, so there was no way back on the pad): the
// esc_button is cleared from what the game reads and an Esc key is sent instead (SendInput, scan code 1: the game sees
// it whether it reads the keyboard through DirectInput or messages) while the game's window is in front. The
// hide_button (Back: the launcher's menu over the game) is cleared too, so it confirms nothing. The vtable is shared
// by the game's devices (keyboard, mouse, pads): only the joysticks' states are touched (by device).
// Vtable indices: IDirectInput8 CreateDevice 3; IDirectInputDevice8 GetDeviceState 9, SetDataFormat 11.

void* g_joys[8] = {};   // the game's joystick devices
bool g_joy_sony[8] = {};   // a PlayStation pad (USB vendor 054C)
int g_joy_count = 0;

// A PlayStation pad as an Xbox pad (owner 2026-12-04: "the dualsense doesn't work in this game ... without steam
// input"). The game gives every pad its Xbox profile (logged: axes 0 1 3 4 = lX lY lRx lRy; buttons 0..7 = A B X Y
// LB RB Back Start). DirectInput's DualSense (and DualShock 4): the right stick on lZ / lRz, the triggers on lRx /
// lRy (resting at -1000: read as rotation held), buttons Square 0 Cross 1 Circle 2 Triangle 3 L1 4 R1 5 L2 6 R2 7
// Create 8 Options 9 L3 10 R3 11 PS 12 touchpad 13 (owner's presses, in that order). So: Square confirmed, Cross
// backed out, R2 paused (Start), L2 turned the ship, the right stick did nothing. Rearranged here, first thing on
// each read: buttons A <- Cross, B <- Circle, X <- Square, Y <- Triangle, LB / RB <- L1 / R1, Back <- Create,
// Start <- Options, LS / RS <- L3 / R3 (L2 / R2 clicks, PS and touchpad dropped); lRx / lRy <- the right stick, lZ
// <- the triggers as the Xbox pad gives them (L - R, resting at 0), lRz 0. Everything after (B = Esc, Back hidden,
// the analog rotation) sees an Xbox pad.
void SonyAsXbox(BYTE* state) {
  auto* axes = reinterpret_cast<LONG*>(state);   // lX lY lZ lRx lRy lRz (the game's range: -1000..1000)
  BYTE* b = state + 48;
  const LONG right_x = axes[2], right_y = axes[5];
  const LONG l2 = (axes[3] + 1000) / 2, r2 = (axes[4] + 1000) / 2;   // 0..1000
  axes[2] = l2 - r2;
  axes[3] = right_x;
  axes[4] = right_y;
  axes[5] = 0;
  BYTE in[14];
  std::memcpy(in, b, sizeof in);
  static const int kFrom[10] = {1, 2, 0, 3, 4, 5, 8, 9, 10, 11};   // Xbox button k <- Sony button kFrom[k]
  for (int k = 0; k < 10; ++k) b[k] = in[kFrom[k]];
  for (int k = 10; k < 14; ++k) b[k] = 0;
}
bool g_esc_down = false;
using CreateDevFn = HRESULT(STDMETHODCALLTYPE*)(void*, REFGUID, void**, void*);
using GetStateFn = HRESULT(STDMETHODCALLTYPE*)(void*, DWORD, void*);
using SetFmtFn = HRESULT(STDMETHODCALLTYPE*)(void*, const void*);
using SetPropFn = HRESULT(STDMETHODCALLTYPE*)(void*, REFGUID, const void*);
using GetDataFn = HRESULT(STDMETHODCALLTYPE*)(void*, DWORD, void*, DWORD*, DWORD);
SetPropFn g_di_setprop = nullptr;
GetDataFn g_di_getdata = nullptr;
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

// (investigation, dump_image) the exe's image as it is in memory - SteamStub has decrypted it by the first pad read -
// written whole to grrev_image.bin (unreadable pages as zeros) for disassembly; base and size logged.
void DumpImage() {
  auto* base = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
  auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
  const DWORD size = nt->OptionalHeader.SizeOfImage;
  FILE* f = _wfopen((ExeDir() + L"grrev_image.bin").c_str(), L"wb");
  if (!f) return;
  static BYTE zero[4096];
  for (DWORD off = 0; off < size; off += 4096) {
    MEMORY_BASIC_INFORMATION mi{};
    const bool ok = VirtualQuery(base + off, &mi, sizeof mi) && mi.State == MEM_COMMIT &&
                    !(mi.Protect & (PAGE_NOACCESS | PAGE_GUARD));
    std::fwrite(ok ? base + off : zero, 1, 4096, f);
  }
  std::fclose(f);
  Log("image dumped: base %p size %lx -> grrev_image.bin\n", static_cast<void*>(base), size);
  const IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
  for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i)
    Log("  section %.8s rva %lx size %lx\n", sec[i].Name, sec[i].VirtualAddress, sec[i].Misc.VirtualSize);
}

// (investigation, dump_image = 2) who reads the pad's move / rotate values in play: hardware data breakpoints
// (DR0-3, read / write, 4 bytes) on every game thread; a vectored handler logs each new instruction that touched
// one (the address after it - data breakpoints are traps) and its exe rva.
// Watched (G = [0x54d54c], the engine's globals; pad 0): G+0x1535bc move X, +0x1535c4 rotate X (after the
// engine's smoothing), +0x1535cc move X, +0x1535d4 rotate X (as read).
const DWORD kWatchOffsets[4] = {0x1535bc, 0x1535c4, 0x1535cc, 0x1535d4};
DWORD_PTR g_watch[4] = {};
volatile LONG g_watch_hits[4][32] = {};
void* volatile g_watch_eip[4][32] = {};

LONG CALLBACK WatchHandler(EXCEPTION_POINTERS* ep) {
  if (ep->ExceptionRecord->ExceptionCode != EXCEPTION_SINGLE_STEP) return EXCEPTION_CONTINUE_SEARCH;
  CONTEXT* c = ep->ContextRecord;
  const DWORD dr6 = static_cast<DWORD>(c->Dr6);
  if (!(dr6 & 0xf)) return EXCEPTION_CONTINUE_SEARCH;
  void* eip = ep->ExceptionRecord->ExceptionAddress;
  for (int w = 0; w < 4; ++w) {
    if (!(dr6 & (1u << w))) continue;
    for (int i = 0; i < 32; ++i) {
      void* cur = g_watch_eip[w][i];
      if (cur == eip) {
        InterlockedIncrement(&g_watch_hits[w][i]);
        break;
      }
      if (!cur && InterlockedCompareExchangePointer(const_cast<void**>(&g_watch_eip[w][i]), eip, nullptr) == nullptr) {
        InterlockedIncrement(&g_watch_hits[w][i]);
        break;
      }
    }
  }
  c->Dr6 = 0;
  return EXCEPTION_CONTINUE_EXECUTION;
}

DWORD WINAPI WatchThread(void*) {
  const DWORD self = GetCurrentThreadId();
  for (int round = 0; round < 3; ++round) {   // again later: threads the game starts after the first pad read
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    THREADENTRY32 te{sizeof te};
    int set = 0;
    for (BOOL ok = Thread32First(snap, &te); ok; ok = Thread32Next(snap, &te)) {
      if (te.th32OwnerProcessID != GetCurrentProcessId() || te.th32ThreadID == self) continue;
      HANDLE t = OpenThread(THREAD_GET_CONTEXT | THREAD_SET_CONTEXT | THREAD_SUSPEND_RESUME, FALSE, te.th32ThreadID);
      if (!t) continue;
      if (SuspendThread(t) != static_cast<DWORD>(-1)) {
        CONTEXT c{};
        c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
        if (GetThreadContext(t, &c)) {
          c.Dr0 = g_watch[0];
          c.Dr1 = g_watch[1];
          c.Dr2 = g_watch[2];
          c.Dr3 = g_watch[3];
          c.Dr6 = 0;
          // L0-L3 enabled, each RW = 11 (read or write), LEN = 11 (4 bytes)
          c.Dr7 = 0x55 | (0xfu << 16) | (0xfu << 20) | (0xfu << 24) | (0xfu << 28);
          if (SetThreadContext(t, &c)) ++set;
        }
        ResumeThread(t);
      }
      CloseHandle(t);
    }
    CloseHandle(snap);
    Log("watch: breakpoints set on %d threads\n", set);
    Sleep(5000);
  }
  // then report every 10 s
  const auto base = reinterpret_cast<ULONG_PTR>(GetModuleHandleW(nullptr));
  for (;;) {
    Sleep(10000);
    for (int w = 0; w < 4; ++w)
      for (int i = 0; i < 32 && g_watch_eip[w][i]; ++i)
        Log("watch G+%lx: after rva %lx (%p) x%ld\n", kWatchOffsets[w],
            static_cast<unsigned long>(reinterpret_cast<ULONG_PTR>(g_watch_eip[w][i]) - base), g_watch_eip[w][i],
            g_watch_hits[w][i]);
  }
}

// (investigation, dump_image = 3) memory snapshots on F9 while the game is in front: the exe's .data (0x514000,
// 0xa05000 bytes) and the engine's globals block (G = [0x54d54c], 0x160000 bytes) -> grrev_snapN_data.bin /
// grrev_snapN_g.bin, for finding the high-score name entry by comparing them.
bool GameInFront();
void WriteRegion(const wchar_t* name, const BYTE* p, DWORD size) {
  FILE* f = _wfopen((ExeDir() + name).c_str(), L"wb");
  if (!f) return;
  static BYTE zero[4096];
  for (DWORD off = 0; off < size; off += 4096) {
    MEMORY_BASIC_INFORMATION mi{};
    const bool ok = VirtualQuery(p + off, &mi, sizeof mi) && mi.State == MEM_COMMIT &&
                    !(mi.Protect & (PAGE_NOACCESS | PAGE_GUARD));
    std::fwrite(ok ? p + off : zero, 1, size - off < 4096 ? size - off : 4096, f);
  }
  std::fclose(f);
}

DWORD WINAPI SnapThread(void*) {
  int n = 0;
  bool was = false;
  for (;;) {
    Sleep(30);
    const bool down = (GetAsyncKeyState(VK_F9) & 0x8000) != 0;
    if (down && !was && GameInFront()) {
      ++n;
      wchar_t name[64];
      std::swprintf(name, 64, L"grrev_snap%d_data.bin", n);
      WriteRegion(name, reinterpret_cast<BYTE*>(0x514000), 0xa05000);
      const DWORD_PTR g = *reinterpret_cast<DWORD_PTR*>(0x54d54c);
      std::swprintf(name, 64, L"grrev_snap%d_g.bin", n);
      if (g) WriteRegion(name, reinterpret_cast<BYTE*>(g), 0x160000);
      Log("snapshot %d (G = %lx)\n", n, static_cast<unsigned long>(g));
      MessageBeep(MB_OK);   // (heard: the snapshot is taken)
    }
    was = down;
  }
}

void StartWatch() {
  const DWORD_PTR g = *reinterpret_cast<DWORD_PTR*>(0x54d54c);
  for (int w = 0; w < 4; ++w) g_watch[w] = g + kWatchOffsets[w];
  Log("watch: G = %lx\n", static_cast<unsigned long>(g));
  AddVectoredExceptionHandler(1, &WatchHandler);
  CloseHandle(CreateThread(nullptr, 0, &WatchThread, nullptr, 0, nullptr));
}

void LogCaller(const char* what, void* ret) {
  static void* seen[16];
  static int count = 0;
  for (int i = 0; i < count; ++i)
    if (seen[i] == ret) return;
  if (count < 16) seen[count++] = ret;
  const auto base = reinterpret_cast<ULONG_PTR>(GetModuleHandleW(nullptr));
  Log("%s called from %p (exe rva %lx)\n", what, ret, static_cast<unsigned long>(reinterpret_cast<ULONG_PTR>(ret) - base));
}

HRESULT STDMETHODCALLTYPE HookSetProp(void* dev, REFGUID prop, const void* hdr) {
  const HRESULT hr = g_di_setprop(dev, prop, hdr);
  if (g_dump_image >= 1 && g_dump_image <= 3 && JoySlot(dev) >= 0) {
    const auto* h = static_cast<const DWORD*>(hdr);   // DIPROPHEADER: size, header size, obj, how; then data
    const ULONG_PTR id = reinterpret_cast<ULONG_PTR>(&prop);   // DIPROP_* are MAKEDIPROP(n): small numbers
    Log("pad SetProperty %lu obj %lu how %lu data %ld %ld -> %08lx\n", static_cast<unsigned long>(id < 0x10000 ? id : 0),
        h[2], h[3], h[0] > 16 ? static_cast<long>(h[4]) : 0, h[0] > 20 ? static_cast<long>(h[5]) : 0, hr);
    LogCaller("pad SetProperty", _ReturnAddress());
  }
  return hr;
}

HRESULT STDMETHODCALLTYPE HookGetData(void* dev, DWORD size, void* data, DWORD* count, DWORD flags) {
  if (g_dump_image >= 1 && g_dump_image <= 3 && JoySlot(dev) >= 0) LogCaller("pad GetDeviceData", _ReturnAddress());
  return g_di_getdata(dev, size, data, count, flags);
}

HRESULT STDMETHODCALLTYPE HookSetFmt(void* dev, const void* fmt) {
  const auto* f = static_cast<const DWORD*>(fmt);   // DIDATAFORMAT: size, objsize, flags, datasize, numobjs, objs
  if (JoySlot(dev) >= 0) Log("pad data format: %lu bytes (buttons from byte 48)\n", f[3]);
  return g_di_setfmt(dev, fmt);
}

// ---- No mouse while a pad is in use (owner 2026-12-04: "the cursor interferes with level select, and using it
// combined with the stick causes the ship to jump to the last mouse position ... if a pad is active, then no mouse
// control. if no pad, then mouse is OK"). The game reads the mouse only from window messages (no GetCursorPos, raw
// input or DirectInput mouse; its imports): PeekMessageA (its message loop) is hooked and a client-area mouse message
// (WM_MOUSEFIRST..WM_MOUSELAST: moves, buttons, wheel) it fetches becomes WM_NULL while a pad is active - one of the
// game has a joystick (from its CreateDevice: before the long first load - it reads the pad only after it) and its
// last read of it succeeded. Unplugged (its reads fail) = the mouse is back.
// The bee pointer (owner: "visible throughout the load screens"): a Windows cursor (the exe's cursor resource 0x90)
// that the game makes its window class's cursor (0x405340) and sets once (0x40720d). While a pad is in use the class
// cursor is cleared and SetCursor(NULL) called (on the game's thread: from its PeekMessageA / DirectInput calls), and
// its own SetCursor calls are held back; when no pad is in use the bee is put back.
// Parked (owner, same day: with every mouse message held back "a single level in the centre of screen is highlighted
// and we can't select with the dpad" - the game keeps the mouse's place from its messages, so it stayed at the
// centre, over the level grid, which takes the d-pad's place; the owner's idea: "hide the mouse in the top corner"):
// when a pad comes into use one WM_MOUSEMOVE to the window's top-left corner (0,0) is posted and let through, so the
// game sees the mouse off the grid; every other mouse message is still held back (a real move passed on as the
// corner could throw the ship there in play - it follows the mouse when the mouse moves).
bool g_pad_present = false;   // a joystick created and its last read succeeded
bool g_mouse_blocked_logged = false;

bool PadActive() { return g_pad_blocks_mouse && g_pad_present; }

using SetCursorFn = HCURSOR(WINAPI*)(HCURSOR);
SetCursorFn g_set_cursor = nullptr;
HCURSOR g_game_cursor = nullptr;      // the cursor the game last asked for
HCURSOR g_class_cursor = nullptr;     // its window class's, set aside while hidden
bool g_cursor_hidden = false;
bool g_park_pending = false;          // a parking move posted, to be let through as (0,0)

void ApplyCursor() {   // (call on the game's thread)
  if (!g_window || !g_set_cursor) return;
  const bool hide = PadActive();
  if (hide == g_cursor_hidden) return;
  g_cursor_hidden = hide;
  if (hide) {
    g_class_cursor = reinterpret_cast<HCURSOR>(SetClassLongPtrA(g_window, GCLP_HCURSOR, 0));
    if (!g_game_cursor) g_game_cursor = g_class_cursor;
    g_set_cursor(nullptr);
    g_park_pending = PostMessageA(g_window, WM_MOUSEMOVE, 0, 0) != 0;
  } else {
    if (g_class_cursor) SetClassLongPtrA(g_window, GCLP_HCURSOR, reinterpret_cast<LONG_PTR>(g_class_cursor));
    g_set_cursor(g_game_cursor ? g_game_cursor : g_class_cursor);
  }
  Log("pointer %s (pad %s)\n", hide ? "hidden" : "shown", hide ? "in use" : "not in use");
}

HCURSOR WINAPI HookSetCursor(HCURSOR c) {
  g_game_cursor = c;
  if (PadActive()) return g_set_cursor(nullptr);
  return g_set_cursor(c);
}

using PeekFn = BOOL(WINAPI*)(MSG*, HWND, UINT, UINT, UINT);
PeekFn g_peek = nullptr;

BOOL WINAPI HookPeekMessageA(MSG* msg, HWND w, UINT lo, UINT hi, UINT remove) {
  static bool name_fill = false;   // (its message loop is running: the code is decrypted)
  if (!name_fill) {
    name_fill = true;
    InstallNameFill();
  }
  ApplyCursor();
  const BOOL got = g_peek(msg, w, lo, hi, remove);
  if (got && msg && g_pad_blocks_mouse && msg->message >= WM_MOUSEFIRST && msg->message <= WM_MOUSELAST &&
      PadActive()) {
    if (msg->message == WM_MOUSEMOVE && g_park_pending && (remove & PM_REMOVE)) {
      g_park_pending = false;
      msg->wParam = 0;
      msg->lParam = 0;   // (the corner)
      Log("mouse parked in the corner for the game\n");
      return got;
    }
    if (msg->message == WM_MOUSEMOVE && g_park_pending) {   // (only peeked: show it as the corner too)
      msg->wParam = 0;
      msg->lParam = 0;
      return got;
    }
    if (!g_mouse_blocked_logged) {
      g_mouse_blocked_logged = true;
      Log("mouse input held back: a pad is in use\n");
    }
    msg->message = WM_NULL;
  }
  return got;
}

HRESULT STDMETHODCALLTYPE HookGetState(void* dev, DWORD size, void* data) {
  const HRESULT hr = g_di_getstate(dev, size, data);
  const int slot = JoySlot(dev);
  if (slot >= 0) {
    g_pad_present = SUCCEEDED(hr);
    ApplyCursor();
  }
  if (SUCCEEDED(hr) && slot >= 0 && size >= 80 && g_joy_sony[slot] && g_sony_layout) SonyAsXbox(static_cast<BYTE*>(data));
  if (FAILED(hr) || slot < 0 || size < 80) return hr;
  if (slot == 0) {
    static bool profile_logged = false;
    if (!profile_logged) {
      profile_logged = true;
      if (const DWORD_PTR g = *reinterpret_cast<DWORD_PTR*>(0x54d54c)) {
        const LONG* prof = reinterpret_cast<const LONG*>(g + 0x155328);   // pad 0's profile (0x70 bytes)
        Log("pad 0 profile: buttons %lx %lx %lx %lx %lx %lx %lx %lx %lx %lx %lx %lx %lx %lx %lx %lx; axes %ld %ld %ld %ld\n",
            prof[0], prof[1], prof[2], prof[3], prof[4], prof[5], prof[6], prof[7], prof[8], prof[9], prof[10],
            prof[11], prof[12], prof[13], prof[14], prof[15], prof[16], prof[17], prof[18], prof[19]);
      }
    }
    const auto* axes = static_cast<const LONG*>(data);
    for (int a = 0; a < 6; ++a) g_raw_axes[a] = axes[a];
    g_raw_valid = 1;
    static bool installed = false;   // (the code is decrypted by now)
    if (!installed) {
      installed = true;
      InstallAnalogRotate();   // (always: rotate_analog = 0 runs the game's own through it, and can change live)
    }
  }
  if (g_dump_image >= 1 && g_dump_image <= 3) {   // (4: the texture dump, at the device)
    static bool dumped = false;
    if (!dumped) {
      dumped = true;
      if (g_dump_image == 2) StartWatch();
      else if (g_dump_image == 3) CloseHandle(CreateThread(nullptr, 0, &SnapThread, nullptr, 0, nullptr));
      else DumpImage();
    }
    LogCaller("pad GetDeviceState", _ReturnAddress());
  }
  if (g_input_log) {   // the axes as they change (DIJOYSTATE: lX lY lZ lRx lRy lRz, then sliders, POVs)
    static LONG last_axes[8][6];
    const auto* axes = static_cast<const LONG*>(data);
    bool moved = false;
    for (int a = 0; a < 6; ++a) moved |= axes[a] != last_axes[slot][a];
    if (moved) {
      Log("pad %d axes X %ld Y %ld Z %ld RX %ld RY %ld RZ %ld\n", slot, axes[0], axes[1], axes[2], axes[3], axes[4],
          axes[5]);
      std::memcpy(last_axes[slot], axes, sizeof last_axes[slot]);
    }
  }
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
    if (!kb && !mouse && g_joy_count < 8) {
      // which pad (its name and USB vendor / product: GetDeviceInfo, vtable 15; DIDEVICEINSTANCEA)
      struct {
        DWORD size;
        GUID inst, product;
        DWORD type;
        char inst_name[260], product_name[260];
        GUID ff;
        WORD usage_page, usage;
      } info{};
      info.size = sizeof info;
      using InfoFn = HRESULT(STDMETHODCALLTYPE*)(void*, void*);
      const HRESULT ih = reinterpret_cast<InfoFn>(Vtbl(*out)[15])(*out, &info);
      // (DirectInput's product GUID: Data1 = PID << 16 | VID for HID pads)
      Log("  pad %d: \"%s\" type %08lx vid %04lx pid %04lx (%08lx)\n", g_joy_count, SUCCEEDED(ih) ? info.product_name : "?",
          info.type, info.product.Data1 & 0xffff, info.product.Data1 >> 16, ih);
      g_joy_sony[g_joy_count] = SUCCEEDED(ih) && (info.product.Data1 & 0xffff) == 0x054c;
      if (g_joy_sony[g_joy_count]) Log("  a PlayStation pad: read as an Xbox pad (sony_layout %d)\n", g_sony_layout);
      g_joys[g_joy_count++] = *out;
      g_pad_present = true;   // (a pad found: no mouse from here on, the first load included)
      ApplyCursor();
    }
    PatchVtbl(*out, 9, reinterpret_cast<void*>(&HookGetState), reinterpret_cast<void**>(&g_di_getstate));
    PatchVtbl(*out, 11, reinterpret_cast<void*>(&HookSetFmt), reinterpret_cast<void**>(&g_di_setfmt));
    PatchVtbl(*out, 6, reinterpret_cast<void*>(&HookSetProp), reinterpret_cast<void**>(&g_di_setprop));
    PatchVtbl(*out, 10, reinterpret_cast<void*>(&HookGetData), reinterpret_cast<void**>(&g_di_getdata));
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

bool HookImport(const char* dll, const char* name, void* hook, void** real, WORD ordinal = 0) {
  auto* base = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
  auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
  const auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
  for (auto* imp = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress); imp->Name; ++imp) {
    if (_stricmp(reinterpret_cast<char*>(base + imp->Name), dll) != 0) continue;
    auto* names = reinterpret_cast<IMAGE_THUNK_DATA*>(base + (imp->OriginalFirstThunk ? imp->OriginalFirstThunk
                                                                                       : imp->FirstThunk));
    auto* slots = reinterpret_cast<IMAGE_THUNK_DATA*>(base + imp->FirstThunk);
    for (; names->u1.AddressOfData; ++names, ++slots) {
      if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) {
        if (!ordinal || IMAGE_ORDINAL(names->u1.Ordinal) != ordinal) continue;
      } else {
        auto* by_name = reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData);
        if (std::strcmp(reinterpret_cast<char*>(by_name->Name), name) != 0) continue;
      }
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
    CloseHandle(CreateThread(nullptr, 0, &SettingsWatchThread, nullptr, 0, nullptr));
    // Not DPI aware on its own: with display scaling it would see a scaled-down desktop.
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    using SetCtx = BOOL(WINAPI*)(HANDLE);
    auto set_process = reinterpret_cast<SetCtx>(GetProcAddress(u32, "SetProcessDpiAwarenessContext"));
    if (g_dpi_aware) Log("DPI aware: %s\n", set_process && set_process(reinterpret_cast<HANDLE>(-4)) ? "yes" : "no");
    ResolveForwards();
    HookImport("DINPUT8.dll", "DirectInput8Create", reinterpret_cast<void*>(&HookDirectInput8Create),
               reinterpret_cast<void**>(&g_di8_create));
    HookImport("USER32.dll", "PeekMessageA", reinterpret_cast<void*>(&HookPeekMessageA),
               reinterpret_cast<void**>(&g_peek));
    HookImport("USER32.dll", "SetCursor", reinterpret_cast<void*>(&HookSetCursor),
               reinterpret_cast<void**>(&g_set_cursor));
    // (audit) the music visualiser's recording device
    HookImport("DSOUND.dll", "DirectSoundCaptureCreate", reinterpret_cast<void*>(&HookDSCCreate),
               reinterpret_cast<void**>(&g_dsc_create), 6);
    HookImport("DSOUND.dll", "DirectSoundCaptureCreate8", reinterpret_cast<void*>(&HookDSCCreate8),
               reinterpret_cast<void**>(&g_dsc_create8), 12);
  }
  return TRUE;
}
