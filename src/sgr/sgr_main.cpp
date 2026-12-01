// sgr_main.cpp - sgr.exe: Super Gridrunner (Atari ST, Llamasoft 1989), the game from Llamasoft on the Atari
// (C:\LlamatronRecomp, "Gridrunner" there) on its own: the original 68000 program (GRIDRUNR.PRG on the Llamatron disk)
// runs on Musashi in an ST emulated at a high level (machine.cpp: shifter, MFP, IKBD, YM2149, TOS's calls), with that
// project's Gridrunner work kept - pad controls (gridrunner.cpp), 50 drawn frames a second in play on a faster CPU,
// the remaster (smooth 4x sprites between the game's frames, remaster.cpp / remaster_grid.cpp) with run-ahead, the
// entry lane, save states, rumble - and the collection's own Back menu (menu.cpp), CRT looks (crt.cpp), settings,
// volume, controller choice and run log in place of Llamatron's panel. Its frame loop and pacing are Llamatron's
// main.cpp RunGame, for this one game.
//
// The disk: "Llamatron ST.msa" (any .msa / .st holding GRIDRUNR.PRG) in game\ next to the program, next to it, or the
// repo root. Its high scores (HISCORES.COW) are written to userdata\sgr\ and read from there over the disk's.
// Settings userdata\sgr_settings.txt; save states userdata\states\sgr\slot<N>.state.
//
// Options: --from-launcher, --userdata=<dir>, --disk=<image>, --window=WxH, --set=key=value, --cpu=N (CPU multiple in
// play, 8). Tests: --headless --frames=N, --shot=N:<bmp> (the ST frame), --rshot=N:<bmp> (the window),
// --save-state=N / --load-state=N (slot state_slot before frame N), --menu[=all]
// (open at the start; --rshot then shows it), --press=N:<what>[:frames] (mleft, mright, mx<dx>, my<dy>, gl<deg>@<push>,
// gry<v>, glt, grt, ga, gb, gx, gy, glb, grb, gstart, gup, gdown, gleft, gright; an SDL key name), --log=<file> (the
// log; else stderr - userdata\logs\sgr.log when the launcher starts it).
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../controls.h"
#include "../crt.h"
#include "../crt_menu.h"
#include "../menu.h"
#include "../pads.h"
#include "../pixfont.h"
#include "../runlog.h"
#include "../settings.h"
#include "../volume.h"
#include "cpu.h"
#include "crash.h"
#include "disk.h"
#include "gridrunner.h"
#include "log.h"
#include "machine.h"
#include "remaster.h"
#include "remaster_grid.h"
#include "rumble.h"
#include "savestate.h"
#include "sgr_pad.h"

namespace fs = std::filesystem;

namespace {

constexpr int kRate = 48000;
constexpr const char* kProgram = "GRIDRUNR.PRG";
constexpr const char* kStateId = "sgr";

const char* kDefaults = R"(# Gridrunner Collection - Super Gridrunner (sgr.exe) settings.

# 1 = start fullscreen (F11 toggles and saves it).
fullscreen = 1
# The game's own volume, 0..1.5 (times the launcher's master volume).
volume = 1
# The remaster: the moving things drawn at 4x and moved smoothly between the game's frames (1), or as the ST drew
# them (0).
remaster = 1
# Run-ahead (0..3 frames): the remaster shows the game that many frames on, as it will be if the controls stay as they
# are - presses show sooner (the game itself is untouched).
remaster_ahead = 2
# 50 drawn frames a second in play (1), or the original 25 (0).
grid_50fps = 1
# The entry lane under the top rail: snakes hidden until they can be shot, shown 1.5 s before (1), or the original
# (0: their lowest rows show while they can't be hit).
entry_lane_hidden = 1
# STOCK ST: the ST as it was - 8 MHz on every screen, the game's own 25 frames a second, no remaster (1).
stock = 0
# The level select starts where you died (1), or the original (0: the level before, from level 6).
grid_unlock_level_died = 1
# Which way a flick of the right stick turns the nosecone shot (1 = swapped).
grid_fire_mode_swap = 0
# Ship speed: pixels a frame with the stick pushed all the way (the screen is 320 wide).
grid_stick_speed = 6
# Rumble when a life is lost (1).
rumble = 1
# The CRT look: 0 off, 1 CRT+, 2 CRT++ - and the owner's tuning of CRT++ for Super Gridrunner (Llamasoft on the Atari).
crt = 2
crt_psy_bleed = 0.9
crt_psy_cycle = 0
crt_psy_gain = 1.1
crt_psy_glow = 5.5
crt_psy_hue = 0.64
crt_psy_length = 0.1
crt_psy_saturation = 1.15
crt_psy_tint = 0.3
crt_psy_trails = 0.1
crt_psy_zoom = 0.65
)";

struct Press {
  int frame;
  std::string what;
  int length;
};

struct Options {
  bool from_launcher = false, headless = false;
  std::string userdata, disk, log;
  int win_w = 0, win_h = 0;
  int frames = 0;
  int cpu = 8;
  int menu_test = 0;
  int save_at = -1, load_at = -1;   // tests: the menu's slot saved / loaded before that frame
  std::vector<std::pair<std::string, std::string>> sets;
  std::map<int, std::string> shots, rshots;
  std::vector<Press> presses;
};

Options ParseArgs(int argc, char** argv) {
  Options o;
  auto frame_file = [](const std::string& v, std::map<int, std::string>* out) {
    const size_t c = v.find(':');
    if (c != std::string::npos) (*out)[std::atoi(v.c_str())] = v.substr(c + 1);
  };
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    auto val = [&](const char* name) -> const char* {
      const size_t n = std::strlen(name);
      return a.compare(0, n, name) == 0 ? a.c_str() + n : nullptr;
    };
    if (a == "--from-launcher") o.from_launcher = true;
    else if (a == "--headless") o.headless = true;
    else if (a == "--menu") o.menu_test = 1;
    else if (a == "--menu=all") o.menu_test = 2;
    else if (const char* v = val("--userdata=")) o.userdata = v;
    else if (const char* v = val("--disk=")) o.disk = v;
    else if (const char* v = val("--log=")) o.log = v;
    else if (const char* v = val("--frames=")) o.frames = std::atoi(v);
    else if (const char* v = val("--cpu=")) o.cpu = std::max(1, std::atoi(v));
    else if (const char* v = val("--save-state=")) o.save_at = std::atoi(v);
    else if (const char* v = val("--load-state=")) o.load_at = std::atoi(v);
    else if (const char* v = val("--window=")) std::sscanf(v, "%dx%d", &o.win_w, &o.win_h);
    else if (const char* v = val("--shot=")) frame_file(v, &o.shots);
    else if (const char* v = val("--rshot=")) frame_file(v, &o.rshots);
    else if (const char* v = val("--set=")) {
      const std::string kv = v;
      const size_t eq = kv.find('=');
      if (eq != std::string::npos) o.sets.push_back({kv.substr(0, eq), kv.substr(eq + 1)});
    } else if (const char* v = val("--press=")) {   // N:what[:frames]
      const std::string s = v;
      const size_t c1 = s.find(':'), c2 = s.find(':', c1 + 1);
      if (c1 == std::string::npos) continue;
      Press p{std::atoi(s.c_str()), s.substr(c1 + 1, c2 == std::string::npos ? std::string::npos : c2 - c1 - 1), 1};
      if (c2 != std::string::npos) p.length = std::max(1, std::atoi(s.c_str() + c2 + 1));
      o.presses.push_back(p);
    }
  }
  return o;
}

// ST scancodes for the PC's keys (Llamasoft on the Atari's input.cpp).
uint8_t StScancode(SDL_Scancode k) {
  if (k >= SDL_SCANCODE_1 && k <= SDL_SCANCODE_9) return uint8_t(2 + (k - SDL_SCANCODE_1));
  if (k >= SDL_SCANCODE_F1 && k <= SDL_SCANCODE_F10) return uint8_t(0x3B + (k - SDL_SCANCODE_F1));
  switch (k) {
    case SDL_SCANCODE_ESCAPE: return 0x01;
    case SDL_SCANCODE_0: return 0x0B;
    case SDL_SCANCODE_MINUS: return 0x0C;
    case SDL_SCANCODE_EQUALS: return 0x0D;
    case SDL_SCANCODE_BACKSPACE: return 0x0E;
    case SDL_SCANCODE_TAB: return 0x0F;
    case SDL_SCANCODE_Q: return 0x10; case SDL_SCANCODE_W: return 0x11; case SDL_SCANCODE_E: return 0x12;
    case SDL_SCANCODE_R: return 0x13; case SDL_SCANCODE_T: return 0x14; case SDL_SCANCODE_Y: return 0x15;
    case SDL_SCANCODE_U: return 0x16; case SDL_SCANCODE_I: return 0x17; case SDL_SCANCODE_O: return 0x18;
    case SDL_SCANCODE_P: return 0x19;
    case SDL_SCANCODE_LEFTBRACKET: return 0x1A;
    case SDL_SCANCODE_RIGHTBRACKET: return 0x1B;
    case SDL_SCANCODE_RETURN: return 0x1C;
    case SDL_SCANCODE_LCTRL: case SDL_SCANCODE_RCTRL: return 0x1D;
    case SDL_SCANCODE_A: return 0x1E; case SDL_SCANCODE_S: return 0x1F; case SDL_SCANCODE_D: return 0x20;
    case SDL_SCANCODE_F: return 0x21; case SDL_SCANCODE_G: return 0x22; case SDL_SCANCODE_H: return 0x23;
    case SDL_SCANCODE_J: return 0x24; case SDL_SCANCODE_K: return 0x25; case SDL_SCANCODE_L: return 0x26;
    case SDL_SCANCODE_SEMICOLON: return 0x27;
    case SDL_SCANCODE_APOSTROPHE: return 0x28;
    case SDL_SCANCODE_GRAVE: return 0x29;
    case SDL_SCANCODE_LSHIFT: return 0x2A;
    case SDL_SCANCODE_BACKSLASH: return 0x2B;
    case SDL_SCANCODE_Z: return 0x2C; case SDL_SCANCODE_X: return 0x2D; case SDL_SCANCODE_C: return 0x2E;
    case SDL_SCANCODE_V: return 0x2F; case SDL_SCANCODE_B: return 0x30; case SDL_SCANCODE_N: return 0x31;
    case SDL_SCANCODE_M: return 0x32;
    case SDL_SCANCODE_COMMA: return 0x33;
    case SDL_SCANCODE_PERIOD: return 0x34;
    case SDL_SCANCODE_SLASH: return 0x35;
    case SDL_SCANCODE_RSHIFT: return 0x36;
    case SDL_SCANCODE_LALT: case SDL_SCANCODE_RALT: return 0x38;
    case SDL_SCANCODE_SPACE: return 0x39;
    case SDL_SCANCODE_CAPSLOCK: return 0x3A;
    case SDL_SCANCODE_HOME: return 0x47;
    case SDL_SCANCODE_UP: return 0x48;
    case SDL_SCANCODE_KP_MINUS: return 0x4A;
    case SDL_SCANCODE_LEFT: return 0x4B;
    case SDL_SCANCODE_RIGHT: return 0x4D;
    case SDL_SCANCODE_KP_PLUS: return 0x4E;
    case SDL_SCANCODE_DOWN: return 0x50;
    case SDL_SCANCODE_INSERT: return 0x52;
    case SDL_SCANCODE_DELETE: return 0x53;
    case SDL_SCANCODE_PAGEUP: return 0x62;    // Help
    case SDL_SCANCODE_PAGEDOWN: return 0x61;  // Undo
    case SDL_SCANCODE_KP_DIVIDE: return 0x65;
    case SDL_SCANCODE_KP_MULTIPLY: return 0x66;
    case SDL_SCANCODE_KP_7: return 0x67; case SDL_SCANCODE_KP_8: return 0x68; case SDL_SCANCODE_KP_9: return 0x69;
    case SDL_SCANCODE_KP_4: return 0x6A; case SDL_SCANCODE_KP_5: return 0x6B; case SDL_SCANCODE_KP_6: return 0x6C;
    case SDL_SCANCODE_KP_1: return 0x6D; case SDL_SCANCODE_KP_2: return 0x6E; case SDL_SCANCODE_KP_3: return 0x6F;
    case SDL_SCANCODE_KP_0: return 0x70;
    case SDL_SCANCODE_KP_PERIOD: return 0x71;
    case SDL_SCANCODE_KP_ENTER: return 0x72;
    default: return 0;
  }
}

// The disk: the given one, else the first .msa / .st holding GRIDRUNR.PRG in game\, next to the program, or the repo
// root (the program in build\). Its files in *files.
std::string FindDisk(const fs::path& base, const std::string& given, std::map<std::string, disk::Bytes>* files) {
  auto try_image = [&](const fs::path& p) {
    std::string error;
    disk::Bytes image = disk::LoadImage(p.string(), &error);
    if (image.empty()) return false;
    auto f = disk::ReadFiles(image);
    if (!f.count(kProgram)) return false;
    *files = std::move(f);
    return true;
  };
  if (!given.empty()) return try_image(given) ? given : std::string();
  std::error_code ec;
  for (const fs::path& dir : {base / "game", base, base.parent_path().parent_path()}) {
    if (!fs::is_directory(dir, ec)) continue;
    std::vector<fs::path> found;
    for (const auto& e : fs::directory_iterator(dir, ec)) {
      std::string ext = e.path().extension().string();
      for (char& ch : ext) ch = char(std::tolower(static_cast<unsigned char>(ch)));
      if (ext == ".msa" || ext == ".st") found.push_back(e.path());
    }
    std::sort(found.begin(), found.end());   // ("Llamatron ST.msa" first among alike)
    for (const fs::path& p : found)
      if (try_image(p)) return p.string();
  }
  return {};
}

// The disk's files with the saved ones (high scores the game wrote: the save folder) over them.
std::map<std::string, disk::Bytes> WithSaves(std::map<std::string, disk::Bytes> files, const fs::path& save_dir) {
  std::error_code ec;
  for (const auto& e : fs::directory_iterator(save_dir, ec)) {
    std::string name = e.path().filename().string();
    for (char& ch : name) ch = char(std::toupper(static_cast<unsigned char>(ch)));
    disk::Bytes d = disk::ReadHostFile(e.path().string());
    if (!d.empty()) {
      LOG("using saved %s", name.c_str());
      files[name] = std::move(d);
    }
  }
  return files;
}

// The remaster's colour 0: what the machine shows (calmed flashes) when that isn't the register.
void SetRemasterColour0(const st::Machine& m) {
  const float* c = m.CalmColour();
  auto b = [](float v) { return uint32_t(std::clamp(v, 0.0f, 1.0f) * 255 + 0.5f); };
  remaster::SetShownColour0(m.CalmBackground(), 0xFF000000u | b(c[0]) << 16 | b(c[1]) << 8 | b(c[2]));
}

// A save state's picture: the frame as shown, the remaster's sprites composed in.
savestate::Info StatePicture(const st::Machine& m) {
  savestate::Info pic;
  pic.w = m.FrameWidth(), pic.h = m.FrameHeight();
  if (remaster::Active() && m.FrameWidth() == st::kScreenW) {
    SetRemasterColour0(m);
    remaster::ComposeSoftware(m.Frame(), m.LinePalettes(), m.SteColours(), &pic.pixels);
  }
  if (pic.pixels.size() != size_t(pic.w) * size_t(pic.h)) pic.pixels.assign(m.Frame(), m.Frame() + pic.w * pic.h);
  return pic;
}

void SaveBmp(const uint32_t* px, int w, int h, const std::string& path) {
  if (SDL_Surface* s = SDL_CreateSurfaceFrom(w, h, SDL_PIXELFORMAT_ARGB8888, const_cast<uint32_t*>(px), w * 4)) {
    SDL_SaveBMP(s, path.c_str());
    SDL_DestroySurface(s);
  }
}

// The whole window (with the logical presentation off).
void SaveRenderShot(SDL_Renderer* r, const std::string& path) {
  int lw = 0, lh = 0;
  SDL_RendererLogicalPresentation mode = SDL_LOGICAL_PRESENTATION_DISABLED;
  SDL_GetRenderLogicalPresentation(r, &lw, &lh, &mode);
  SDL_SetRenderLogicalPresentation(r, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
  if (SDL_Surface* s = SDL_RenderReadPixels(r, nullptr)) {
    SDL_SaveBMP(s, path.c_str());
    SDL_DestroySurface(s);
  }
  SDL_SetRenderLogicalPresentation(r, lw, lh, mode);
}

float DisplayRefresh(SDL_Window* window) {
  const SDL_DisplayMode* m = window ? SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window)) : nullptr;
  return m ? m->refresh_rate : 0.0f;
}

std::string SlotInfo(const fs::path& udir) {
  const int slot = int(settings::Num("state_slot", 1));
  savestate::Info info;
  std::string s = "slot " + std::to_string(slot);
  if (!savestate::Peek(savestate::SlotPath(udir, kStateId, slot), kStateId, &info)) return s + ": empty";
  char buf[64];
  std::strftime(buf, sizeof buf, "%d %b %H:%M", std::localtime(&info.when));
  return s + ": " + buf;
}

// --- menu ----------------------------------------------------------------------------------------------------------

enum Action { kRestart = menu::kGameAction };

void InstallMenu(bool from_launcher) {
  menu::SetAccent(1.f, 220 / 255.f, 70 / 255.f);   // the launcher's Super Gridrunner colour
  menu::Page p;
  p.Button("Resume", menu::kClose, true);
  p.Header("GAME");
  p.Choice("Volume", "volume", {"0", "0.25", "0.5", "0.75", "1", "1.25", "1.5"},
           {"Off", "25%", "50%", "75%", "100%", "125%", "150%"})->def_value = "1";
  p.Button("Restart the game", kRestart, true);
  p.Choice("Save slot", "state_slot", {"1", "2", "3", "4", "5"}, {"1", "2", "3", "4", "5"});
  p.Button("  Save state", menu::kSaveState)->slot_info = true;
  p.Button("  Load state", menu::kLoadState, true)->slot_info = true;
  p.Choice("Restart where you died", "grid_unlock_level_died", {"1", "0"}, {"On", "Off (the level before)"});
  p.Choice("Entry lane", "entry_lane_hidden", {"1", "0"},
           {"Hidden until they can be shot", "Original (their edges show)"});
  p.Choice("STOCK ST", "stock", {"0", "1"}, {"Off", "On (8 MHz, 25 fps, no remaster)"});
  p.Header("CONTROLS");
  p.Choice("Controller", "controller", {"auto"}, {"Any (last used)"})->refresh = pads::FillChoice;
  p.Number("Ship speed (pixels a frame)", "grid_stick_speed", 2.0, 12.0, 0.5, "%.1f", 6.0);
  p.Choice("Nosecone flick", "grid_fire_mode_swap", {"0", "1"}, {"Up = shot up", "Swapped"});
  p.Choice("Rumble", "rumble", {"1", "0"}, {"On", "Off"});
  p.Binds();
  p.Header("PICTURE");
  p.Button("Fullscreen", menu::kToggleFullscreen);
  p.Choice("Remaster (smooth sprites)", "remaster", {"1", "0"}, {"On", "Off (as the ST drew them)"});
  p.Number("Run-ahead (frames)", "remaster_ahead", 0.0, 3.0, 1.0, "%.0f", 2.0);
  p.Choice("Frames a second in play", "grid_50fps", {"1", "0"}, {"50", "25 (the original)"});
  crt_menu::Add(p, 2, 2);   // CRT++ by default (the owner's tuning: kDefaults)
  p.Header("");
  p.Button(from_launcher ? "Return to launcher" : "Quit", menu::kQuit, true);
  menu::SetPage("SUPER GRIDRUNNER - SETTINGS", std::move(p));
}

// The in-game hint (grid::Hint: shortcuts on the point-and-click screens) at the picture's bottom, our font.
void DrawHint(SDL_Renderer* ren, const char* hint, int ww, int wh) {
  if (!hint || !*hint) return;
  std::vector<std::string> lines;
  for (const char* p = hint; *p;) {
    const char* nl = std::strchr(p, '\n');
    lines.emplace_back(p, nl ? nl : p + std::strlen(p));
    p = nl ? nl + 1 : p + std::strlen(p);
  }
  const float u = std::max(1.5f, wh / 360.f);
  float y = wh - u * 12.f * float(lines.size()) - u * 6;
  for (std::string& line : lines) {
    for (char& ch : line) ch = char(std::toupper(static_cast<unsigned char>(ch)));
    const float w = pixfont::TextWidth(line, u);
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 190);
    const SDL_FRect box{ww / 2.f - w / 2 - u * 3, y - u * 2, w + u * 6, u * 11};
    SDL_RenderFillRect(ren, &box);
    pixfont::Text(ren, line, ww / 2.f, y, u, {1.f, 0.62f, 0.3f}, 1.f, 0, 0.6f);
    y += u * 12;
  }
}

}  // namespace

int main(int argc, char** argv) {
  Options opt = ParseArgs(argc, argv);
  if (!SDL_Init(SDL_INIT_VIDEO | (opt.headless ? 0 : SDL_INIT_AUDIO | SDL_INIT_GAMEPAD))) {
    std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
    return 1;
  }
  const fs::path base(SDL_GetBasePath());
  std::error_code ec;
  const fs::path udir = opt.userdata.empty() ? base / "userdata" : fs::absolute(opt.userdata);
  const fs::path save_dir = udir / "sgr";
  fs::create_directories(save_dir, ec);
  if (opt.from_launcher) runlog::Start(udir, "sgr");
  if (!opt.log.empty()) logging::Open(opt.log.c_str());   // (else stderr: the run log when the launcher starts us)
  InstallCrashHandler();
  settings::SetDefaultText(kDefaults);
  settings::Load((udir / "sgr_settings.txt").string());
  for (auto& [k, v] : opt.sets) settings::Set(k, v);
  volume::Init(udir, "sgr");
  sgrpad::Setup();
  InstallMenu(opt.from_launcher);
  menu::SetSlotInfo([&] { return SlotInfo(udir); });

  std::map<std::string, disk::Bytes> disk_files;
  const std::string disk_path = FindDisk(base, opt.disk, &disk_files);
  if (disk_path.empty()) {
    const char* msg = "Put the Llamatron disk (Llamatron ST.msa, with Super Gridrunner on it: GRIDRUNR.PRG) in the "
                      "game folder next to the program.";
    LOG("%s", msg);
    if (!opt.headless) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Super Gridrunner", msg, nullptr);
    SDL_Quit();
    return 1;
  }
  LOG("disk %s", disk_path.c_str());

  // The window (not headless): the picture 320 wide and 217 high in the ST's PAL pixel shape (14.75 / 8 / 2 = 0.92).
  const int view_h = int(std::lround(st::kScreenH * 2.0 * 8.0 / 14.75));
  SDL_Window* window = nullptr;
  SDL_Renderer* renderer = nullptr;
  SDL_Texture* texture = nullptr;
  SDL_AudioStream* audio = nullptr;
  if (!opt.headless) {
    window = SDL_CreateWindow("Super Gridrunner", opt.win_w > 0 ? opt.win_w : st::kScreenW * 4,
                              opt.win_h > 0 ? opt.win_h : st::kScreenH * 4,
                              SDL_WINDOW_RESIZABLE | (opt.win_w > 0 ? 0 : SDL_WINDOW_HIGH_PIXEL_DENSITY));
    renderer = window ? crt::CreateRenderer(window) : nullptr;
    if (!renderer) {
      LOG("window: %s", SDL_GetError());
      return 1;
    }
    crt::SetModeDefault(2, 2);
    if (!crt::Init(renderer)) LOG("crt: unavailable on renderer %s", SDL_GetRendererName(renderer));
    SDL_SetRenderVSync(renderer, 1);
    if (settings::Num("fullscreen", 1) != 0 && opt.win_w <= 0) SDL_SetWindowFullscreen(window, true);
    texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, st::kScreenW,
                                st::kScreenH);
    SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_PIXELART);
    SDL_AudioSpec spec{SDL_AUDIO_S16, 2, kRate};
    audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
    if (audio) SDL_ResumeAudioStreamDevice(audio);
    else LOG("no audio: %s", SDL_GetError());
    SDL_SetWindowRelativeMouseMode(window, true);   // the mouse plays (the original's controller)
  }

  // ---- the machine ----
  std::unique_ptr<st::Machine> machine;
  bool stock = false;
  auto apply_settings = [&] {
    grid::LoadSettings();
    remaster::LoadSettings();
    crt::LoadSettings();
    grid::SetHideEntryLane(settings::Num("entry_lane_hidden", 1) != 0);
    stock = settings::Num("stock", 0) != 0;
    grid::SetStock(stock);
    remaster::SetStock(stock);
  };
  auto start_machine = [&]() -> bool {
    disk::Program program;
    std::string error;
    auto files = WithSaves(disk_files, save_dir);
    if (!disk::LoadPrg(files[kProgram], &program, &error)) {
      LOG("%s: %s", kProgram, error.c_str());
      return false;
    }
    machine = std::make_unique<st::Machine>();
    if (!machine->Load(program, std::move(files), save_dir.string(), &error)) {
      LOG("load failed: %s", error.c_str());
      return false;
    }
    remaster_grid::Start();
    grid::Reset();
    rumble::Start("gridrunner");
    machine->SetSampleRate(kRate);
    remaster::Stop();
    remaster::FreeTextures();
    remaster::SetRenderer(renderer != nullptr);
    apply_settings();
    LOG("started %s: %zu bytes, %zu relocations", kProgram, program.text.size(), program.relocs.size());
    return true;
  };
  if (!start_machine()) {
    SDL_Quit();
    return 1;
  }

  auto set_fullscreen = [&](bool on) {
    SDL_SetWindowFullscreen(window, on);
    settings::Save("fullscreen", on ? "1" : "0");
  };
  // Save states (the menu's slot): between frames.
  auto do_state = [&](bool save) {
    const int slot = int(settings::Num("state_slot", 1));
    const fs::path path = savestate::SlotPath(udir, kStateId, slot);
    std::string error;
    const savestate::Info picture = save ? StatePicture(*machine) : savestate::Info{};
    const bool ok = save ? savestate::Save(path, *machine, kStateId, kProgram, &error, &picture)
                         : savestate::Load(path, *machine, kStateId, kProgram, &error);
    if (ok && !save) {
      rumble::Start("gridrunner");
      machine->Audio().clear(), machine->AudioSide().clear();
      if (audio) SDL_ClearAudioStream(audio);
    }
    if (!ok) LOG("savestate: slot %d not %s: %s", slot, save ? "saved" : "loaded", error.c_str());
    menu::Toast(ok ? std::string(save ? "State saved (" : "State loaded (") + SlotInfo(udir) + ")"
                   : std::string(save ? "Save failed: " : "Load failed: ") + error,
                SDL_GetTicksNS());
    return ok;
  };

  bool running = true, resync = true;
  int frame = 0, presents = 0;
  uint64_t start = SDL_GetTicksNS();
  double frames_due = 0;
  int vsyncs = 0, lock_k = -1;
  float mouse_x = 0, mouse_y = 0;
  SDL_Gamepad* pad = nullptr;
  bool prev_back = false;
  if (opt.menu_test) menu::Open(opt.menu_test == 2);

  // A pad / key event for the game (not the menu's).
  auto game_event = [&](const SDL_Event& e) {
    if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || e.type == SDL_EVENT_GAMEPAD_BUTTON_UP) {
      if (!pad || e.gbutton.which != SDL_GetGamepadID(pad)) return;   // the controller the game reads
      const int b = sgrpad::Logical(e.gbutton.button);
      if (b < 0) return;
      SDL_Event le = e;
      le.gbutton.button = uint8_t(b);
      grid::HandleEvent(le, machine.get());
      return;
    }
    if (e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_KEY_UP) {
      if (grid::HandleEvent(e, machine.get())) return;
      if (!e.key.repeat)
        if (uint8_t code = StScancode(e.key.scancode)) machine->KeyEvent(code, e.type == SDL_EVENT_KEY_DOWN);
    }
  };

  while (running) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      pads::HandleEvent(e);
      if (e.type == SDL_EVENT_QUIT) running = false;
      else if (e.type == SDL_EVENT_GAMEPAD_ADDED) SDL_OpenGamepad(e.gdevice.which);
      else if (e.type == SDL_EVENT_MOUSE_MOTION && !menu::IsOpen()) mouse_x += e.motion.xrel * 0.25f, mouse_y += e.motion.yrel * 0.25f;
      else if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && e.key.scancode == SDL_SCANCODE_F11) set_fullscreen(!(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN));
      else if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && !menu::IsOpen() &&
               (e.key.scancode == SDL_SCANCODE_ESCAPE || e.key.scancode == SDL_SCANCODE_F1)) menu::Open();
      else if (menu::IsOpen()) {
        if (e.type == SDL_EVENT_KEY_UP) game_event(e);   // (no key left held on the ST)
      } else if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && e.gbutton.button == SDL_GAMEPAD_BUTTON_BACK) {
        // (opened below from the held state)
      } else {
        game_event(e);
      }
    }
    pad = pads::Current();
    if (frame % 50 == 0 && settings::Reload()) apply_settings();
    // Back opens the menu (its edge: held state, as retro8).
    const bool back = pad && SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_BACK);
    if (!menu::IsOpen() && back && !prev_back) menu::Open();
    prev_back = back;
    if (menu::IsOpen()) {
      if (window) SDL_SetWindowRelativeMouseMode(window, false);
      menu::Nav nav = menu::ReadNav(pad, SDL_GetKeyboardState(nullptr));
      const uint64_t now = SDL_GetTicksNS();
      switch (menu::Update(nav, now)) {
        case menu::kQuit: running = false; break;
        case menu::kToggleFullscreen: set_fullscreen(!(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN)); break;
        case kRestart:
          if (!start_machine()) running = false;
          menu::Toast("Restarting the game", now);
          break;
        case menu::kSaveState: do_state(true); break;
        case menu::kLoadState: do_state(false); break;
        default: break;
      }
      apply_settings();   // (cheap: the menu may have changed any of them)
      if (!menu::IsOpen()) {
        resync = true;
        mouse_x = mouse_y = 0;
        if (window) SDL_SetWindowRelativeMouseMode(window, true);
      }
    }

    // Pacing (Llamasoft on the Atari's): a display refresh that is a whole multiple k of the game's rate = one frame
    // every k vsyncs; otherwise frames due by the clock (at most a few at once after a stall); the remaster draws the
    // moment between frames either way.
    int run = 1;
    if (menu::IsOpen()) {
      run = 0;
    } else if (!opt.headless) {
      const double hz = machine->FrameHz();
      const double refresh = DisplayRefresh(window);
      int k = refresh > 0 ? int(std::lround(refresh / hz)) : 0;
      if (k < 1 || std::fabs(refresh / k - hz) > hz * 0.005) k = 0;
      const double t = double(SDL_GetTicksNS() - start) / 1e9;
      if (resync) frames_due = t * hz, vsyncs = 0, resync = false;
      if (k != lock_k) {
        LOG("pacing: %s (display %.3f Hz, game %.3f Hz)", k ? "locked to vsync" : "by the clock", refresh, hz);
        lock_k = k, vsyncs = 0, frames_due = t * hz;
      }
      if (k) {
        run = vsyncs++ % k == 0 ? 1 : 0;
      } else {
        if (t * hz - frames_due > 6) frames_due = t * hz;
        run = std::max(0, std::min(int(t * hz - frames_due), 3));
        if (run == 0 && !remaster::Active()) {
          const double wait = (frames_due + 1 - t * hz) / hz;
          if (wait > 0) SDL_DelayPrecise(uint64_t(std::min(wait, 0.02) * 1e9));
          continue;
        }
      }
    }

    for (int i = 0; i < run && running; ++i) {
      frames_due += 1;
      if (frame == opt.save_at) do_state(true);   // (tests)
      if (frame == opt.load_at) do_state(false);
      // The mouse (the original's controller) and scripted input (tests).
      SDL_MouseButtonFlags mb = opt.headless ? 0 : SDL_GetMouseState(nullptr, nullptr);
      uint8_t buttons = uint8_t((mb & SDL_BUTTON_LMASK ? 2 : 0) | (mb & SDL_BUTTON_RMASK ? 1 : 0));
      grid::TestPad tp;
      bool test_pad = false;
      for (const Press& p : opt.presses) {
        if (frame < p.frame || frame >= p.frame + p.length) continue;
        const std::string& w = p.what;
        auto stick = [&](float* x, float* y) {
          const double deg = std::atof(w.c_str() + 2), mag = std::atof(w.c_str() + w.find('@') + 1);
          *x = float(std::cos(deg * 3.14159265 / 180) * mag), *y = float(std::sin(deg * 3.14159265 / 180) * mag);
          test_pad = true;
        };
        const std::map<std::string, SDL_GamepadButton> kBtn = {
            {"ga", SDL_GAMEPAD_BUTTON_SOUTH}, {"gb", SDL_GAMEPAD_BUTTON_EAST}, {"gx", SDL_GAMEPAD_BUTTON_WEST},
            {"gy", SDL_GAMEPAD_BUTTON_NORTH}, {"glb", SDL_GAMEPAD_BUTTON_LEFT_SHOULDER},
            {"grb", SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER}, {"gstart", SDL_GAMEPAD_BUTTON_START},
            {"gup", SDL_GAMEPAD_BUTTON_DPAD_UP}, {"gdown", SDL_GAMEPAD_BUTTON_DPAD_DOWN},
            {"gleft", SDL_GAMEPAD_BUTTON_DPAD_LEFT}, {"gright", SDL_GAMEPAD_BUTTON_DPAD_RIGHT}};
        if (w.rfind("gl", 0) == 0 && w.find('@') != std::string::npos) stick(&tp.lx, &tp.ly);
        else if (w.rfind("gry", 0) == 0) tp.ry = float(std::atof(w.c_str() + 3)), test_pad = true;
        else if (w == "glt") tp.lt = 1, test_pad = true;
        else if (w == "grt") tp.rt = 1, test_pad = true;
        else if (auto it = kBtn.find(w); it != kBtn.end()) {
          tp.buttons |= 1u << it->second, test_pad = true;
          if (frame == p.frame) {   // (the press's event too, for the menu shortcuts / pause)
            SDL_Event be{};
            be.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
            be.gbutton.button = uint8_t(it->second);
            grid::HandleEvent(be, machine.get());
          }
        } else if (w == "mleft") buttons |= 2;
        else if (w == "mright") buttons |= 1;
        else if (w.rfind("mx", 0) == 0) mouse_x += float(std::atof(w.c_str() + 2));
        else if (w.rfind("my", 0) == 0) mouse_y += float(std::atof(w.c_str() + 2));
        else if (frame == p.frame || frame == p.frame + p.length - 1) {   // a key
          SDL_Event ke{};
          ke.type = frame == p.frame ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
          ke.key.scancode = SDL_GetScancodeFromName(w.c_str());
          game_event(ke);
        }
      }
      if (test_pad) grid::SetTestPad(tp);
      const int dx = int(mouse_x), dy = int(mouse_y);
      mouse_x -= float(dx), mouse_y -= float(dy);
      grid::Update(machine.get(), pad, dx, dy, buttons);
      // The faster CPU only in play and the wave intro (the drawing keeps up; the logic is in the 50 Hz VBL either
      // way); other screens are timed by the CPU and keep the original. STOCK ST: 8 MHz everywhere.
      machine->SetCpuSpeed(grid::FastCpu(grid::GameState(*machine)) && !stock ? opt.cpu : 1);
      remaster_grid::Update(machine.get());
      if (!machine->RunFrame()) running = false;
      rumble::Frame(*machine, pad);
      remaster::DrawQueued(machine.get(), "first sight");
      if (running) remaster::RunAhead(machine.get());
      remaster::FrameShown(machine->FrameBase());
      ++frame;
      if (auto s = opt.shots.find(frame); s != opt.shots.end()) {
        if (remaster::Active() && machine->FrameWidth() == st::kScreenW) {
          std::vector<uint32_t> px;
          SetRemasterColour0(*machine);
          remaster::ComposeSoftware(machine->Frame(), machine->LinePalettes(), machine->SteColours(), &px);
          SaveBmp(px.data(), st::kScreenW, st::kScreenH, s->second);
        } else {
          SaveBmp(machine->Frame(), machine->FrameWidth(), machine->FrameHeight(), s->second);
        }
      }
      if (opt.frames && frame >= opt.frames) running = false;
    }

    // Sound: the machine's mono (+ side) at 48 kHz -> stereo, the collection's gain and limiter (volume::Put); ~50 ms
    // kept queued, played up to 0.5% faster or slower (a vsync-locked game runs at the display's rate).
    std::vector<float>& samples = machine->Audio();
    std::vector<float>& side = machine->AudioSide();
    if (audio && !samples.empty()) {
      int queued = SDL_GetAudioStreamQueued(audio) / 4;
      if (queued > kRate / 5) SDL_ClearAudioStream(audio), queued = 0;
      const double target = kRate * 0.05;
      SDL_SetAudioStreamFrequencyRatio(audio, float(std::clamp(1.0 + (queued - target) / target * 0.005, 0.995, 1.005)));
      static std::vector<int16_t> lr;
      lr.resize(samples.size() * 2);
      for (size_t i = 0; i < samples.size(); ++i) {
        const float sd = i < side.size() ? side[i] : 0.0f;
        lr[2 * i] = int16_t(std::clamp(samples[i] + sd, -1.0f, 1.0f) * 32767);
        lr[2 * i + 1] = int16_t(std::clamp(samples[i] - sd, -1.0f, 1.0f) * 32767);
      }
      volume::Put(audio, lr.data(), lr.size());
    }
    samples.clear();
    side.clear();

    if (renderer) {
      int ww = 0, wh = 0;
      SDL_GetRenderOutputSize(renderer, &ww, &wh);
      SDL_SetRenderLogicalPresentation(renderer, st::kScreenW, view_h, SDL_LOGICAL_PRESENTATION_LETTERBOX);
      SDL_UpdateTexture(texture, nullptr, machine->Frame(), machine->FrameWidth() * 4);
      SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
      SDL_RenderClear(renderer);
      const SDL_FRect view{0, 0, float(st::kScreenW), float(view_h)};
      if (remaster::Active()) {
        // Between the last two frames: how far the clock (or the vsyncs) is into the frame shown last.
        float alpha = 1;
        if (lock_k > 0) alpha = float((vsyncs + lock_k - 1) % lock_k) / float(lock_k);
        else if (lock_k == 0) alpha = float(double(SDL_GetTicksNS() - start) / 1e9 * machine->FrameHz() - frames_due);
        if (menu::IsOpen()) alpha = 1;
        SetRemasterColour0(*machine);
        remaster::Draw(renderer, texture, view, std::clamp(alpha, 0.f, 1.f), machine->LinePalettes(),
                       machine->SteColours(), machine->Frame());
      } else {
        crt::DrawPicture(renderer, texture, view);
      }
      SDL_SetRenderLogicalPresentation(renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
      if (!menu::IsOpen()) DrawHint(renderer, remaster::Message() ? remaster::Message() : grid::Hint(machine.get(), pad != nullptr), ww, wh);
      if (menu::Shown()) menu::Draw(renderer, ww, wh);
      menu::DrawToast(renderer, ww, wh, SDL_GetTicksNS());
      if (auto s = opt.rshots.find(presents); s != opt.rshots.end()) SaveRenderShot(renderer, s->second);
      SDL_RenderPresent(renderer);
      ++presents;
      if (!opt.rshots.empty() && presents > opt.rshots.rbegin()->first && opt.frames == 0) running = false;
    }
  }

  LOG("ended after %d frames", frame);
  machine.reset();
  remaster::Shutdown();
  if (audio) SDL_DestroyAudioStream(audio);
  if (texture) SDL_DestroyTexture(texture);
  pixfont::Shutdown();
  crt::Shutdown();
  if (renderer) SDL_DestroyRenderer(renderer);
  if (window) SDL_DestroyWindow(window);
  SDL_Quit();
  return 0;
}
