// Minotaur Arcade Volume 1 - OpenGL beta graphics fix (opengl32.dll next to MinotaurArcade.exe).
//
// Forwards every opengl32.dll export unchanged to the real one in System32, and wraps glShaderSource /
// glCompileShader (handed out through wglGetProcAddress, which is how GLEW loads them).
//
// The bug: two of the game's vertex shaders (the tilemap instancing ones - text, tiles, the title) read the
// palette with texture(sampler, uv, 0). In GLSL the third argument is a bias, allowed in fragment shaders only;
// the comment next to it says what was meant (tex2Dlod, i.e. textureLod at level 0). Older NVIDIA drivers took
// it, current ones refuse to compile it ("error C5248: Use of 'bias' argument in 'texture'"), and the game falls
// back to a shader without the palette: everything textured comes out as flat blocks of colour.
//
// The fix: when a shader fails to compile with that error, its three-argument texture() calls become
// textureLod() and it is compiled again. Shaders that compile as they are are never touched.
//
// Also: the game moves on one step per frame drawn, timed by vsync, so at 120 Hz it ran at double speed. Each
// frame waits refresh / 60 (rounded) refreshes instead of one, for the monitor the window is on (rechecked every
// second in wglSwapBuffers): 60 frames a second at 60 or 120 Hz, fullscreen or in a window (see below).
// Also skips the launcher: presses "Normal" (the screen mode and "Start FullScreen" box are the launcher's own,
// remembered from last time). Hold Shift until the launcher appears to get it as usual.
// Gridrunner Collection (2026-12-05): gr2018_launch.txt sets the mode, the fullscreen box and Normal / VR Mode first
// (../launch_choice.h, shared with d3d11.dll). The dialog (resource 0x20F5E0 in this build): Normal 1, VR Mode 1011,
// 3DTV 1012, Looking Glass 1014, the mode list 2004 ("%u x %u @%-d Hz"), Start FullScreen 1013, Use Arcade Controls
// Mapping 2005, Configure Keyboard 3, Configure 3DTV 1015.
// Log: %TEMP%\MinotaurArcadeGLFix.log.

#include <windows.h>
#include <dwmapi.h>
#include <GL/gl.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <regex>
#include <string>

static const char* const kNames[] = {
#include "names.inc"
};
constexpr int kCount = sizeof(kNames) / sizeof(kNames[0]);
extern "C" void* g_real[kCount] = {};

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

using GLchar = char;
using WglGetProcAddressFn = PROC(WINAPI*)(LPCSTR);
using ShaderSourceFn = void(APIENTRY*)(GLuint, GLsizei, const GLchar* const*, const GLint*);
using CompileShaderFn = void(APIENTRY*)(GLuint);
using GetShaderivFn = void(APIENTRY*)(GLuint, GLenum, GLint*);
using GetShaderInfoLogFn = void(APIENTRY*)(GLuint, GLsizei, GLsizei*, GLchar*);
constexpr GLenum kCompileStatus = 0x8B81;

static WglGetProcAddressFn real_wglGetProcAddress = nullptr;
static ShaderSourceFn real_ShaderSource = nullptr;
static CompileShaderFn real_CompileShader = nullptr;
static GetShaderivFn real_GetShaderiv = nullptr;
static GetShaderInfoLogFn real_GetShaderInfoLog = nullptr;

static std::map<GLuint, std::string> g_sources;  // each shader's latest source (the game uses one thread for GL)

static void APIENTRY ShaderSourceHook(GLuint shader, GLsizei count, const GLchar* const* strings, const GLint* lengths) {
  std::string text;
  for (GLsizei i = 0; i < count; ++i)
    text += lengths && lengths[i] >= 0 ? std::string(strings[i], lengths[i]) : std::string(strings[i]);
  g_sources[shader] = std::move(text);
  real_ShaderSource(shader, count, strings, lengths);
}

static void APIENTRY CompileShaderHook(GLuint shader) {
  real_CompileShader(shader);
  if (!real_GetShaderiv || !real_GetShaderInfoLog)
    return;
  GLint ok = 0;
  real_GetShaderiv(shader, kCompileStatus, &ok);
  if (ok)
    return;
  char info[1024] = {};
  real_GetShaderInfoLog(shader, sizeof info, nullptr, info);
  if (!strstr(info, "'bias' argument"))
    return;  // some other problem: leave it to the game
  static const std::regex call(R"(\btexture\s*\(\s*([A-Za-z_]\w*)\s*,\s*([^,()]+?)\s*,\s*([^,()]+?)\s*\))");
  const std::string fixed = std::regex_replace(g_sources[shader], call, "textureLod($1, $2, float($3))");
  const char* text = fixed.c_str();
  real_ShaderSource(shader, 1, &text, nullptr);
  real_CompileShader(shader);
  real_GetShaderiv(shader, kCompileStatus, &ok);
  info[0] = 0;
  if (!ok)
    real_GetShaderInfoLog(shader, sizeof info, nullptr, info);
  Log("shader %u: texture() with a bias in a vertex shader -> textureLod(): %s %s", shader,
      ok ? "fixed" : "still fails:", info);
}

// ---- 60 frames a second at any refresh rate -----------------------------------------------------------------

// The game asks for vsync every frame (glfwSwapInterval(1)). GLFW passes that on in fullscreen; in a window it
// sets interval 0 instead and waits for the compositor itself, one DwmFlush per frame before SwapBuffers. So the
// missing waits are added here, before each SwapBuffers: with interval 0 (a window) more DwmFlush waits, with
// interval 1 (fullscreen) waits for the display's vertical blank (D3DKMTWaitForVerticalBlankEvent) - the NVIDIA
// driver ignores swap intervals above 1 there.
using SwapIntervalFn = BOOL(WINAPI*)(int);
using SwapBuffersFn = BOOL(WINAPI*)(HDC);
static SwapIntervalFn real_SwapInterval = nullptr;
static SwapBuffersFn real_wglSwapBuffers = nullptr;
static int g_requested_interval = -1;  // what GLFW last asked for (-1: nothing yet)
static bool g_interval_changed = false;
using GlFinishFn = void(APIENTRY*)();
static GlFinishFn real_glFinish = nullptr;
static LONGLONG g_waited = 0;  // performance-counter ticks spent in the fullscreen waits (for the log)

static BOOL WINAPI SwapIntervalHook(int interval) {
  if (interval != g_requested_interval) {
    g_requested_interval = interval;
    g_interval_changed = true;  // passed on (multiplied) at the next frame
  }
  return TRUE;
}

// Vertical blank waits (gdi32's D3DKMT functions; the structures as in d3dkmthk.h).
struct D3dkmtOpenAdapterFromHdc {
  HDC hDc;
  UINT hAdapter;
  LUID AdapterLuid;
  UINT VidPnSourceId;
};
struct D3dkmtWaitForVerticalBlankEvent {
  UINT hAdapter;
  UINT hDevice;
  UINT VidPnSourceId;
};
using OpenAdapterFromHdcFn = LONG(APIENTRY*)(D3dkmtOpenAdapterFromHdc*);
using WaitForVerticalBlankFn = LONG(APIENTRY*)(const D3dkmtWaitForVerticalBlankEvent*);
using CloseAdapterFn = LONG(APIENTRY*)(const UINT*);
static WaitForVerticalBlankFn g_wait_vblank = nullptr;
static D3dkmtWaitForVerticalBlankEvent g_vblank{};  // hAdapter 0 = none

// The refresh rate of the monitor `dc` draws on, and that monitor's vertical blank for g_vblank.
static int RefreshRate(HDC dc) {
  MONITORINFOEXW info{};
  info.cbSize = sizeof(info);
  HWND window = WindowFromDC(dc);
  if (!window || !GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &info))
    return 0;
  DEVMODEW mode{};
  mode.dmSize = sizeof(mode);
  const int refresh = EnumDisplaySettingsW(info.szDevice, ENUM_CURRENT_SETTINGS, &mode) ? int(mode.dmDisplayFrequency) : 0;

  static wchar_t device[CCHDEVICENAME] = {};
  if (wcscmp(device, info.szDevice) != 0) {  // (re)open the adapter for this monitor
    HMODULE gdi = GetModuleHandleW(L"gdi32.dll");
    auto open = (OpenAdapterFromHdcFn)GetProcAddress(gdi, "D3DKMTOpenAdapterFromHdc");
    auto close = (CloseAdapterFn)GetProcAddress(gdi, "D3DKMTCloseAdapter");
    g_wait_vblank = (WaitForVerticalBlankFn)GetProcAddress(gdi, "D3DKMTWaitForVerticalBlankEvent");
    if (g_vblank.hAdapter != 0 && close) {
      close(&g_vblank.hAdapter);
      g_vblank.hAdapter = 0;
    }
    if (HDC monitor_dc = CreateDCW(info.szDevice, nullptr, nullptr, nullptr)) {
      D3dkmtOpenAdapterFromHdc adapter{monitor_dc};
      if (open && open(&adapter) == 0)
        g_vblank = {adapter.hAdapter, 0, adapter.VidPnSourceId};
      DeleteDC(monitor_dc);
    }
    wcscpy_s(device, info.szDevice);
  }
  return refresh;
}

extern "C" BOOL WINAPI wglSwapBuffers(HDC dc) {
  static DWORD last_check = 0, frames = 0;
  static int refresh = 0, multiple = 1, reports = 0;
  const DWORD now = GetTickCount();
  ++frames;
  if (last_check == 0 || now - last_check >= 1000) {  // the refresh rate, once a second
    if (last_check != 0 && reports < 8) {  // the first few seconds' frame rate, for checking
      ++reports;
      LARGE_INTEGER frequency;
      QueryPerformanceFrequency(&frequency);
      Log("%.1f frames a second (%.1f ms a frame in added waits)", frames * 1000.0 / (now - last_check),
          frames ? g_waited * 1000.0 / frequency.QuadPart / frames : 0.0);
    }
    g_waited = 0;
    const int r = RefreshRate(dc);
    const int m = r > 0 && (r + 30) / 60 > 1 ? (r + 30) / 60 : 1;
    if (r != refresh || m != multiple) {
      refresh = r, multiple = m;
      g_interval_changed = true;
    }
    last_check = now;
    frames = 0;
  }
  if (g_interval_changed && real_SwapInterval && g_requested_interval >= 0) {
    g_interval_changed = false;
    real_SwapInterval(g_requested_interval);
    Log("display %d Hz, swap interval %d: %d %s wait(s) added per frame", refresh, g_requested_interval,
        multiple - 1, g_requested_interval == 0 ? "compositor" : "vertical blank");
  }
  if (g_requested_interval == 0) {  // a window: GLFW waited for the compositor once already
    for (int i = 1; i < multiple; ++i)
      DwmFlush();
    return real_wglSwapBuffers(dc);
  }
  if (multiple == 1 || g_requested_interval < 0 || !g_wait_vblank || g_vblank.hAdapter == 0 || !real_glFinish)
    return real_wglSwapBuffers(dc);
  // Fullscreen: SwapBuffers only queues the frame, so a vertical blank wait before it would overlap the queue
  // draining. Wait for this frame's flip (glFinish), then for the extra blank(s).
  const BOOL result = real_wglSwapBuffers(dc);
  LARGE_INTEGER t0, t1;
  QueryPerformanceCounter(&t0);
  real_glFinish();
  for (int i = 1; i < multiple; ++i)
    g_wait_vblank(&g_vblank);
  QueryPerformanceCounter(&t1);
  g_waited += t1.QuadPart - t0.QuadPart;
  return result;
}

extern "C" PROC WINAPI wglGetProcAddress(LPCSTR name) {
  PROC proc = real_wglGetProcAddress(name);
  if (proc == nullptr || (ULONG_PTR)name <= 0xFFFF)
    return proc;
  if (strcmp(name, "wglSwapIntervalEXT") == 0) {
    real_SwapInterval = reinterpret_cast<SwapIntervalFn>(proc);
    return reinterpret_cast<PROC>(SwapIntervalHook);
  }
  if (strcmp(name, "glShaderSource") == 0) {
    real_ShaderSource = reinterpret_cast<ShaderSourceFn>(proc);
    return reinterpret_cast<PROC>(ShaderSourceHook);
  }
  if (strcmp(name, "glCompileShader") == 0) {
    real_CompileShader = reinterpret_cast<CompileShaderFn>(proc);
    real_GetShaderiv = reinterpret_cast<GetShaderivFn>(real_wglGetProcAddress("glGetShaderiv"));
    real_GetShaderInfoLog = reinterpret_cast<GetShaderInfoLogFn>(real_wglGetProcAddress("glGetShaderInfoLog"));
    return reinterpret_cast<PROC>(CompileShaderHook);
  }
  return proc;
}

#include "../launch_choice.h"
#include "../dualsense_glfw.h"

// ---- the launcher -------------------------------------------------------------------------------------------

static bool ShiftHeld() {
  return (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
}

static DWORD WINAPI SkipLauncher(LPVOID shift_at_start) {
  struct Search {
    HWND button = nullptr;
  };
  for (int i = 0; i < 600; ++i) {  // up to 30 s for the launcher to appear
    Search search;
    EnumWindows(
        [](HWND window, LPARAM l) -> BOOL {
          DWORD pid = 0;
          GetWindowThreadProcessId(window, &pid);
          wchar_t cls[32] = {};
          GetClassNameW(window, cls, 32);
          if (pid == GetCurrentProcessId() && wcscmp(cls, L"#32770") == 0 && IsWindowVisible(window))
            reinterpret_cast<Search*>(l)->button = FindWindowExW(window, nullptr, L"Button", L"Normal");
          return reinterpret_cast<Search*>(l)->button == nullptr;
        },
        reinterpret_cast<LPARAM>(&search));
    if (search.button) {
      Sleep(150);  // let it finish setting up (it selects the saved mode)
      if (shift_at_start || ShiftHeld()) {
        Log("launcher: Shift held - left for you");
      } else {
        HWND dialog = GetParent(search.button);
        const launch_choice::Choice c = launch_choice::Read();
        launch_choice::Apply(dialog, c);
        HWND start = launch_choice::StartButton(dialog, search.button, c);
        PostMessageW(start, BM_CLICK, 0, 0);
        wchar_t label[64] = {};
        GetWindowTextW(start, label, 64);
        Log("launcher: pressed %ls", label);
      }
      return 0;
    }
    Sleep(50);
  }
  Log("launcher: not found");
  return 0;
}

BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID) {
  if (reason == DLL_PROCESS_ATTACH) {
    wchar_t path[MAX_PATH];
    GetSystemDirectoryW(path, MAX_PATH);
    wcscat_s(path, L"\\opengl32.dll");
    HMODULE real = LoadLibraryW(path);
    for (int i = 0; i < kCount; ++i)
      g_real[i] = real ? (void*)GetProcAddress(real, kNames[i]) : nullptr;
    real_wglGetProcAddress = real ? (WglGetProcAddressFn)GetProcAddress(real, "wglGetProcAddress") : nullptr;
    real_wglSwapBuffers = real ? (SwapBuffersFn)GetProcAddress(real, "wglSwapBuffers") : nullptr;
    real_glFinish = real ? (GlFinishFn)GetProcAddress(real, "glFinish") : nullptr;

    wchar_t log_path[MAX_PATH];
    GetTempPathW(MAX_PATH, log_path);
    wcscat_s(log_path, L"MinotaurArcadeGLFix.log");
    g_log = _wfopen(log_path, L"a");
    Log("Minotaur Arcade GL fix loaded");
    dualsense_glfw::Patch();   // (before the game's glfwInit reads the pad list)
    StartHideCursor();
    const bool shift = ShiftHeld();
    if (HANDLE thread = CreateThread(nullptr, 0, SkipLauncher, reinterpret_cast<LPVOID>(shift ? 1 : 0), 0, nullptr))
      CloseHandle(thread);
  }
  return TRUE;
}
