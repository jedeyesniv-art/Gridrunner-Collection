// launcher.cpp - Gridrunner Collection: the game picker (gridrunner.exe = GridrunnerCollection.exe). Built from the
// Tempest Collection's launcher (C:\Tempest2k src/launcher.cpp): the same look, process hand-over and Steam handling.
//
// The series in order of release, one panel each. The 8-bit games (Gridrunner, Matrix, Voidrunner) run in retro8.exe;
// a game with several versions shows one under its panel, Up / Down cycle them (remembered: setting ver_<game>), A
// starts the one shown. Our remasters first (VIC-20, then C64), then the emulated versions. Each game is its own
// process: the launcher stays underneath it (fullscreen, "Starting ..."), hands it the front when its window appears
// and takes the front back when it quits. Steam games (Gridrunner Revolution; Gridrunner 2018 in Minotaur Arcade
// Volume 1) start through Steam (A on one not installed opens its store page). Gridrunner++: Frogacuda's Enhanced
// Edition (grpp\grpp_enhanced.exe, tools/build_grpp.bat), its two editions on Up / Down, each with its own cover.
// Super Gridrunner: sgr.exe (src/sgr). Gridrunner iOS: Minotaur Project Remastered's touchHLE exe in grios/
// (tools/get_grios.sh; its source in third_party/touchhle).
//
// userdata\launcher_settings.txt: fullscreen, volumes, motion, hide_missing, ver_<game>.
// Art: art\ next to the program (the play folder), else the repo's art\panels (<id>.png 3:4 cover, <id>_logo.png);
// missing art is drawn as the title. Sounds: sounds\ or art\sounds (<id>_move.wav, <id>_launch.wav); missing = silent.
// Tests: --shot=<file.bmp> saves the 90th frame and exits; --select=N; --version=K (the selected game's version K
// shown, not saved); --more=N (the MORE LLAMASOFT list, row N); --menu[=all]; --autostart=<version id> starts it at
// once (logs the focus hand-over; a program's edition: <game>/<edition>, e.g. grpp/aof). LAUNCHER_DRY_URL=1: print
// steam:// links instead of opening them. --game-menu-at=S: a hosted game's menu (Gridrunner iOS) opens S seconds
// after it starts; with --shot the menu is saved after 60 frames and "Return to launcher" chosen (environment
// LAUNCHER_GAME_MENU_ACTION=resume / restart: that instead).
// --steam-button presses Y at start (logs the result); LAUNCHER_STEAM_NOT_RUNNING=1 never closes the real Steam.
// Keys: Left / Right choose, Up / Down the version, Enter / A start, Y (keyboard S) add to Steam with its library
// art (Steam is closed for it and started again; in Steam already: the art again), F11 fullscreen, Esc / Back
// settings, B quit.
#include <SDL3/SDL.h>

#include <cstdarg>
#include <SDL3/SDL_main.h>

#include "launcher_win.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "games8.h"
#include "steam_shortcut.h"
#include "launcher_sound.h"
#include "launcher_view.h"
#include "menu.h"
#include "runlog.h"
#include "settings.h"

namespace fs = std::filesystem;

namespace {

const char kDefaults[] =
    "# Gridrunner Collection launcher settings (key = value; '#' starts a comment).\n"
    "\n"
    "# 1 = start fullscreen (F11 toggles and remembers).\n"
    "fullscreen = 1\n"
    "\n"
    "# Sound (the settings menu: Back / Esc): every game's volume, 0 .. 1.5, 1 = the collection's normal level (read\n"
    "# by the games when they start); 1 = every game at the same loudness; the launcher's own sounds, 0 (off) .. 1.\n"
    "master_volume = 1\n"
    "even_loudness = 1\n"
    "sting_volume = 1\n"
    "\n"
    "# How much the backgrounds move: full, reduced or still; 1 = leave out the games that can't start here.\n"
    "motion = full\n"
    "hide_missing = 0\n";

enum class Kind { Versions, Program, Steam, NotYet, Promo };

struct Game {
  const char* id;        // art and look (launcher_view)
  const char* title;
  const char* detail;    // year, platforms
  const char* by;
  Kind kind;
  const char* target = "";              // Program: its exe; Steam: the app ID
  const wchar_t* steam_exe = nullptr;   // Steam: the program it runs as (waited for), when known
  std::string status;                   // why it can't start (empty = ready)
  std::vector<std::string> help;
  bool store = false;                   // Steam, not installed: A opens the store page
  fs::path exe;                         // Steam game from elsewhere (OwnCopy): the launcher runs this program itself
  std::vector<const games8::Version*> versions;   // Versions: the 8-bit versions (games8.cpp)
  struct Edition {
    const char* id;     // the ver_<game> setting's value
    const char* name;   // shown: "ARSE ON FIRE SPECIAL EDITION"
    const char* args;   // given to the program
    const char* art;    // its cover (art\<art>.png)
  };
  std::vector<Edition> editions;   // Program: its editions (Up / Down), when it has several
  std::vector<std::string> missing;   // per edition: the game file it needs that isn't there ("" = there)
  // Program without our menu inside (Gridrunner iOS: touchHLE): the launcher hosts it - Back (or Esc) freezes the
  // program and shows our menu over its last picture (resume, settings for its next start, restart, return here).
  bool host_menu = false;
};

// Gridrunner iOS's command line from the launcher's settings (its menu here; applied when it starts): touchHLE's
// options after its built-in ones. Its exit button (the pause screen's Exit, quit on the title) moves from Back -
// ours now - to LB, the one button the game doesn't use; B still quits from the title.
std::wstring GriosArgs() {
  char buf[256];
  const double vol = std::clamp(settings::Num("grios_volume", 1) * settings::Num("master_volume", 1), 0.0, 1.0);
  std::snprintf(buf, sizeof buf, "--exit-button=LeftShoulder --volume=%.2f --deadzone=%.2f%s%s%s", vol,
                std::clamp(settings::Num("grios_deadzone", 0.18), 0.0, 0.9),
                settings::Str("grios_bezel", "art") == "plain" ? " --plain-bars" : "",
                settings::Num("grios_detail", 1) == 0 ? " --no-enhancements" : "",
                settings::Num("grios_fullscreen", 1) == 0 ? " --windowed" : "");
  return std::wstring(buf, buf + std::strlen(buf));
}

// Gridrunner++ (Frogacuda's Enhanced Edition, our patch's --edition): the front end opens in that edition.
const Game::Edition kGrppEditions[] = {
    {"standard", "STANDARD", "--edition standard", "grpp"},
    {"aof", "ARSE ON FIRE SPECIAL EDITION", "--edition aof", "grpp_aof"},
};

// Super Gridrunner: the Atari ST (the Llamatron disk) and the Amiga (sgr.exe --amiga: its own disk). The Amiga's box
// was the ST's (the same cover).
const Game::Edition kSgrEditions[] = {
    {"st", "ATARI ST", "", "sgr"},
    {"amiga", "AMIGA", "--amiga", "sgr"},
};

// The MORE LLAMASOFT list: Jeff's other games on Steam, then the free ones on GitHub.
struct MoreGame {
  const char* key;   // its picture: art\more_<key>.png (tools/more_art.py)
  const char* title;
  const char* line;
  const char* app;   // Steam app ID, or nullptr
  const char* url;
};
const MoreGame kMore[] = {
    {"tempest_4000", "TEMPEST 4000", "2018 - STEAM", "688140", "https://store.steampowered.com/app/688140/Tempest_4000/"},
    {"polybius", "POLYBIUS", "2018 - STEAM", "906120", "https://store.steampowered.com/app/906120/POLYBIUS/"},
    {"moose_life", "MOOSE LIFE", "2020 - STEAM", "1342740", "https://store.steampowered.com/app/1342740/Moose_Life/"},
    {"akka_arrh", "AKKA ARRH", "2023 - STEAM", "2005680", "https://store.steampowered.com/app/2005680/Akka_Arrh/"},
    {"jeff_minter_story", "LLAMASOFT: THE JEFF MINTER STORY", "2024 - STEAM", "2236680",
     "https://store.steampowered.com/app/2236680/Llamasoft_The_Jeff_Minter_Story/"},
    {"i_robot", "I, ROBOT", "2025 - STEAM", "2932910", "https://store.steampowered.com/app/2932910/I_Robot/"},
    {"tempest", "THE TEMPEST COLLECTION", "TEMPEST 1981 TO TEMPEST 4000, REMASTERED FOR PC", nullptr,
     "https://github.com/jedeyesniv-art/Tempest-Collection"},
    {"llamasoft_st", "LLAMASOFT ON THE ST REMASTERED", "JEFF MINTER'S ATARI ST GAMES, REMASTERED", nullptr,
     "https://github.com/jedeyesniv-art/Llamasoft-on-the-Atari"},
    {"minotaur_project", "MINOTAUR PROJECT REMASTERED", "JEFF MINTER'S MINOTAUR PROJECT iOS GAMES ON PC", nullptr,
     "https://github.com/jedeyesniv-art/MinotaurProjectRemastered"},
    {"lightsynth", "THE LIGHTSYNTH COLLECTION", "JEFF MINTER'S LIGHT SYNTHS ON PC, AND A LIVE LIGHTSHOW", nullptr,
     "https://github.com/jedeyesniv-art/Lightsynth-Collection"},
    {"openminotaur", "OPENMINOTAUR - BY FROGACUDA", "MINOTAUR PROJECT iOS GAMES: WINDOWS, ANDROID, ARM", nullptr,
     "https://github.com/Frogacuda/OpenMinotaur"},
};
constexpr int kMoreFirstOurs = 6;

// Where a version's image is (as retro8.exe searches: game\ next to the program, next to it, the repo root), or empty.
fs::path FindImage(const games8::Version& v, const fs::path& base) {
  std::error_code ec;
  for (const char* file : v.files)
    for (const fs::path& d : {base / "game", base, base.parent_path().parent_path()})   // (base ends in a slash)
      if (fs::exists(d / file, ec)) return d / file;
  return {};
}

// "Gridrunner (Commodore 64)" -> "COMMODORE 64"
std::string Machine(const games8::Version& v) {
  std::string n = v.name;
  const size_t a = n.find('('), b = n.rfind(')');
  if (a != std::string::npos && b != std::string::npos && b > a) n = n.substr(a + 1, b - a - 1);
  for (char& c : n) c = char(std::toupper(static_cast<unsigned char>(c)));
  return n;
}

// Super Gridrunner's disk (sgr.exe looks for the .msa / .st holding GRIDRUNR.PRG): an ST disk image where it looks.
bool HaveStDisk(const fs::path& base) {
  std::error_code ec;
  for (const fs::path& d : {base / "game", base, base.parent_path().parent_path()})
    for (const auto& e : fs::directory_iterator(d, ec)) {
      std::string ext = e.path().extension().string();
      for (char& c : ext) c = char(std::tolower(static_cast<unsigned char>(c)));
      if (ext == ".msa" || ext == ".st") return true;
    }
  return false;
}

// Super Gridrunner's Amiga disk (sgr.exe --amiga): an .adf, or a .zip with one in it (its directory names it).
bool HaveAmigaDisk(const fs::path& base) {
  std::error_code ec;
  for (const fs::path& d : {base / "game", base, base.parent_path().parent_path()})
    for (const auto& e : fs::directory_iterator(d, ec)) {
      std::string ext = e.path().extension().string();
      for (char& c : ext) c = char(std::tolower(static_cast<unsigned char>(c)));
      if (ext == ".adf") return true;
      if (ext != ".zip" || fs::file_size(e.path(), ec) > (8u << 20)) continue;
      std::ifstream f(e.path(), std::ios::binary);
      std::string bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
      for (char& c : bytes) c = char(std::tolower(static_cast<unsigned char>(c)));
      if (bytes.find(".adf") != std::string::npos) return true;
    }
  return false;
}

// Steam games' helpers (the Tempest Collection's way): DLLs we build, copied next to the game's program before Steam
// starts it (when missing or different; Steam's "verify files" and updates leave extra DLLs alone). Under Proton a
// helper DLL is only used with a native-first override in the game's launch options, which the launcher can't set
// (Steam rewrites its config): it says so ("setup needed"; A still starts the game).
struct SteamHelper {
  const char* app;
  const char* name;                 // as Steam lists it
  const char* folder;               // the DLLs: <launcher>\<folder>\ (build\ma\)
  std::vector<const char*> dlls;
  const char* override;             // the launch option they need under Proton
  const char* needle;               // what that option must contain
  const wchar_t* exe;               // the game's program (a copy from elsewhere: looked for by this name)
  const wchar_t* wine_dlls;         // a copy from elsewhere under Proton: WINEDLLOVERRIDES for the program we start
  const char* own_key;              // the launcher setting naming a copy from elsewhere ("" = none chosen)
};
const SteamHelper kSteamHelpers[] = {
    // Minotaur Arcade Volume 1 (Gridrunner 2018): the owner's fixes (src/ma) - d3d11.dll for the DirectX 11 version
    // (every display mode listed: 4K; the launcher skipped; fullscreen), opengl32.dll for the OpenGL beta (its
    // shaders fixed; 60 fps at 120 Hz). Each does nothing in the other version: both go in.
    {"906110", "Minotaur Arcade Volume 1", "ma", {"d3d11.dll", "opengl32.dll"},
     "WINEDLLOVERRIDES=\"d3d11,opengl32=n,b\" %command%", "d3d11", L"MinotaurArcade.exe", L"d3d11,opengl32=n,b",
     "gr2018_exe"},
    // Gridrunner Revolution: src/grrev (the Tempest Collection's Space Giraffe helper for it) - a borderless window at
    // the desktop's mode instead of its exclusive fullscreen (no TV re-sync around our menu; frames at the display's
    // rate, not 60).
    {"27810", "Gridrunner Revolution", "grrev", {"d3d9.dll"}, "WINEDLLOVERRIDES=\"d3d9=n,b\" %command%", "d3d9",
     L"GridRunnerRev_PC.exe", L"d3d9=n,b", "grrev_exe"},
};
const SteamHelper* HelperFor(const char* app) {
  for (const SteamHelper& h : kSteamHelpers)
    if (std::strcmp(h.app, app) == 0) return &h;
  return nullptr;
}
bool HaveHelpers(const SteamHelper& h, const fs::path& base) {
  std::error_code ec;
  for (const char* dll : h.dlls)
    if (!fs::exists(base / h.folder / dll, ec)) return false;
  return true;
}
// ---- copies from outside Steam (owner 2026-12-05, as the Tempest Collection: "if they got them from a different
// store") ----
fs::path Utf8Path(const std::string& s) { return fs::path(reinterpret_cast<const char8_t*>(s.c_str())); }
std::string PathUtf8(const fs::path& p) {
  const std::u8string u = p.u8string();
  return std::string(u.begin(), u.end());
}

// A copy found in the usual places of other stores (each fixed drive's Amazon Games\Library, GOG Games, GOG Galaxy's
// Games, 3 folders deep), looked up once a session; empty if none. LAUNCHER_NO_DETECT=1 skips it (tests).
fs::path DetectOwnCopy(const char* app) {
  static std::map<std::string, fs::path> cache;
  if (auto it = cache.find(app); it != cache.end()) return it->second;
  const SteamHelper* h = HelperFor(app);
  fs::path pick;
  if (h && !std::getenv("LAUNCHER_NO_DETECT")) {
    const DWORD drives = GetLogicalDrives();
    for (int d = 2; d < 26 && pick.empty(); ++d) {   // C: .. Z: (not A: / B:)
      if (!(drives & (1u << d))) continue;
      const fs::path drive = std::wstring(1, wchar_t(L'A' + d)) + L":\\";
      if (GetDriveTypeW(drive.c_str()) != DRIVE_FIXED) continue;   // (no network / card / disc waits)
      for (const wchar_t* sub : {L"Amazon Games\\Library", L"GOG Games", L"Program Files (x86)\\GOG Galaxy\\Games",
                                 L"Program Files\\GOG Galaxy\\Games"}) {
        std::error_code ec;
        const fs::path root = drive / sub;
        if (!fs::is_directory(root, ec)) continue;
        for (auto it = fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied, ec);
             !ec && it != fs::recursive_directory_iterator() && pick.empty(); it.increment(ec)) {
          if (it.depth() >= 3) it.disable_recursion_pending();
          if (_wcsicmp(it->path().filename().c_str(), h->exe) == 0) pick = it->path();
        }
      }
    }
  }
  return cache[app] = pick;
}

// The program a Steam game runs from when it comes from elsewhere: the one chosen in the settings menu (even if it
// is gone: `missing` then says so), else - only when Steam doesn't have it - one found by DetectOwnCopy.
fs::path OwnCopy(const char* app, bool steam_has_it, bool* missing) {
  *missing = false;
  const SteamHelper* h = HelperFor(app);
  const std::string chosen = h ? settings::Str(h->own_key, "") : "";
  if (!chosen.empty()) {
    std::error_code ec;
    *missing = !fs::is_regular_file(Utf8Path(chosen), ec);
    return Utf8Path(chosen);
  }
  return steam_has_it ? fs::path{} : DetectOwnCopy(app);
}

// The game's folder: a copy from elsewhere's (when it is there), else Steam's install; empty if neither.
fs::path GameFolder(const char* app) {
  const fs::path steam = lwin::SteamGameDir(app);
  bool gone = false;
  const fs::path own = OwnCopy(app, !steam.empty(), &gone);
  if (!own.empty()) return gone ? fs::path{} : own.parent_path();
  return steam;
}

// The file dialog's answer (SDL calls back on its own thread): the chosen program, read by the main loop.
struct ExePick {
  std::mutex lock;
  std::string app, path;   // app = whose program (Steam app ID); path = "" when cancelled
  bool done = false;
};
ExePick g_pick;
void SDLCALL OnExePicked(void*, const char* const* files, int) {
  std::lock_guard<std::mutex> hold(g_pick.lock);
  g_pick.path = files && files[0] ? files[0] : "";
  g_pick.done = true;
}

// The launcher menu's own actions (menu::Update returns them).
enum LauncherAction : int { kPickGrrev = menu::kGameAction + 10, kPickGr2018, kSteamGrrev, kSteamGr2018 };

// The helpers next to the game's program: "" or what went wrong.
std::string PrepareHelpers(const SteamHelper& h, const fs::path& base) {
  const fs::path dir = GameFolder(h.app);
  if (dir.empty()) return "";
  for (const char* dll : h.dlls)
    if (!lwin::CopyIfDifferent(base / h.folder / dll, dir / dll))
      return std::string("could not copy ") + dll + " into " + h.name + "'s folder";
  return "";
}

// Gridrunner Revolution's settings (owner 2026-12-04: its own section - controls, the right stick, the sliders):
// launcher settings grrev_* -> grrev_helper.txt next to the game's program, read by our helper (src/grrev) at its
// start and again whenever the file changes (live: applied when the game resumes). Lines with other keys (the
// helper's investigation switches) are kept. Written before each start and when one of our menus closes; only when
// it would change.
void WriteGrrevSettings() {
  const fs::path dir = GameFolder("27810");
  if (dir.empty()) return;
  const std::string controls = settings::Str("grrev_controls", "pad");
  const std::string rotate = settings::Str("grrev_rotate", "aim");
  char ours[512];
  std::snprintf(ours, sizeof ours,
                "pad_blocks_mouse = %d\nrotate_analog = %d\nrotate_mode = %s\nrotate_aim_speed = %d\n"
                "rotate_aim_threshold = %d\nrotate_deadzone = %d\nrotate_curve = %.1f\nrotate_speed = %d\nscore_name = %s\n"
                "crisp_sprites = %d\n",
                controls == "mouse" ? 0 : 1, rotate == "game" ? 0 : 1, rotate == "speed" ? "speed" : "aim",
                int(std::lround(settings::Num("grrev_aim_speed", 198))),
                int(std::lround(settings::Num("grrev_aim_threshold", 50))),
                int(std::lround(settings::Num("grrev_deadzone", 10))), settings::Num("grrev_curve", 2.0),
                int(std::lround(settings::Num("grrev_speed", 110))), settings::Str("grrev_name", "").c_str(),
                settings::Str("grrev_sprites", "smooth") == "crisp" ? 1 : 0);
  static const char* kOurs[] = {"pad_blocks_mouse", "rotate_analog", "rotate_mode", "rotate_aim_speed",
                                "rotate_aim_threshold",
                                "rotate_deadzone", "rotate_curve", "rotate_speed", "score_name", "crisp_sprites"};
  const fs::path file = dir / "grrev_helper.txt";
  std::string old, kept;
  if (FILE* f = _wfopen(file.c_str(), L"rb")) {
    char line[512];
    while (std::fgets(line, sizeof line, f)) {
      old += line;
      std::string k = line;
      k = k.substr(0, k.find_first_of(" =\t\r\n"));
      bool mine = k == "#";
      for (const char* o : kOurs) mine = mine || k == o;
      if (!mine && line[0] != '#' && line[0] != '\r' && line[0] != '\n') kept += line;
    }
    std::fclose(f);
  }
  if (!kept.empty() && kept.back() != '\n') kept += '\n';
  const std::string text =
      std::string("# Gridrunner Revolution helper settings - written by the Gridrunner Collection launcher (its\n"
                  "# Gridrunner Revolution settings); other lines are kept.\n") + ours + kept;
  if (text == old) return;
  if (FILE* f = _wfopen(file.c_str(), L"wb")) {
    std::fwrite(text.data(), 1, text.size(), f);
    std::fclose(f);
  }
}

// Gridrunner 2018's start (owner 2026-12-05: "We bypass the launcher that selects the res and fps ... add options in
// the launcher to set that ... the ability to launch into VR mode"). Our d3d11.dll / opengl32.dll (src/ma, one per
// version of the game; src/ma/launch_choice.h) skip its own launcher dialog by pressing one of its buttons; they read
// gr2018_launch.txt next to the game first:
//   mode = 3840x2160@120  (picked in the dialog's list - "Full Screen Video Mode ( closest of )" - before starting;
//                          by default the display's current mode, read at each start; "last" = the dialog's own)
//   fullscreen = 1 / 0 / last   (its "Start FullScreen" box)
//   start = normal / vr          (its "Normal" or "VR Mode" button)
// Written before each start and when the launcher's menu closes; only when it would change.
// The mode to start in: the one picked, else the display's current mode (read at each start - owner 2026-12-05: "the
// default mode should be your current display's settings, set every time we launch").
std::string DisplayMode() {
  const SDL_DisplayMode* d = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
  if (!d) return "last";
  const float density = d->pixel_density > 0 ? d->pixel_density : 1.f;
  char v[48];
  std::snprintf(v, sizeof v, "%dx%d@%d", int(std::lround(d->w * density)), int(std::lround(d->h * density)),
                int(std::lround(d->refresh_rate)));
  return v;
}
std::string Gr2018Mode() {
  const std::string m = settings::Str("gr2018_mode", "display");
  return m == "display" ? DisplayMode() : m;
}
void WriteGr2018Settings() {
  const fs::path dir = GameFolder("906110");
  if (dir.empty()) return;
  const std::string text =
      "# Gridrunner 2018's start - written by the Gridrunner Collection launcher (its Gridrunner 2018 settings),\n"
      "# read by its opengl32.dll when it skips the game's own launcher.\n"
      "mode = " + Gr2018Mode() + "\nfullscreen = " + settings::Str("gr2018_fullscreen", "1") +
      "\nstart = " + settings::Str("gr2018_start", "normal") + "\n";
  const fs::path file = dir / "gr2018_launch.txt";
  std::string old;
  if (FILE* f = _wfopen(file.c_str(), L"rb")) {
    char buf[1024];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) old.append(buf, n);
    std::fclose(f);
  }
  if (old == text) return;
  if (FILE* f = _wfopen(file.c_str(), L"wb")) {
    std::fwrite(text.data(), 1, text.size(), f);
    std::fclose(f);
  }
}

// The Gridrunner 2018 section: the display's own modes (the game's list holds the same ones), biggest first.
void AddGr2018Settings(menu::Page& p) {
  p.Header("GRIDRUNNER 2018 - ON ITS NEXT START");
  int dw = 0, dh = 0, dhz = 0;
  std::string now_name = "Your display's";
  if (std::sscanf(DisplayMode().c_str(), "%dx%d@%d", &dw, &dh, &dhz) == 3)
    now_name += " (now " + std::to_string(dw) + " x " + std::to_string(dh) + ", " + std::to_string(dhz) + " Hz)";
  std::vector<std::string> values = {"display", "last"}, names = {now_name, "The game's last choice"};
  int count = 0;
  if (SDL_DisplayMode** modes = SDL_GetFullscreenDisplayModes(SDL_GetPrimaryDisplay(), &count)) {
    for (int i = 0; i < count; ++i) {
      const SDL_DisplayMode* d = modes[i];
      const float density = d->pixel_density > 0 ? d->pixel_density : 1.f;
      const int w = int(std::lround(d->w * density)), h = int(std::lround(d->h * density));
      const int hz = int(std::lround(d->refresh_rate));
      char v[48], n[48];
      std::snprintf(v, sizeof v, "%dx%d@%d", w, h, hz);
      std::snprintf(n, sizeof n, "%d x %d, %d Hz", w, h, hz);
      if (std::find(values.begin(), values.end(), v) == values.end()) values.push_back(v), names.push_back(n);
    }
    SDL_free(modes);
  }
  const std::string now = settings::Str("gr2018_mode", "display");   // (a mode from another display stays offered)
  if (std::find(values.begin(), values.end(), now) == values.end()) values.push_back(now), names.push_back(now);
  p.Choice("Screen mode", "gr2018_mode", values, names);
  p.Choice("Fullscreen", "gr2018_fullscreen", {"1", "0", "last"}, {"On", "Off (a window)", "The game's last choice"});
  p.Choice("Start in", "gr2018_start", {"normal", "vr"}, {"Normal", "VR mode (a headset)"});
}

// The Gridrunner Revolution section (the launcher's settings, whichever panel is chosen; our menu over the game).
void AddGrrevSettings(menu::Page& p) {
  p.Header("GRIDRUNNER REVOLUTION");
  p.Choice("Controls", "grrev_controls", {"pad", "mouse"}, {"Pad", "Mouse & keys"});
  p.Choice("Sprites", "grrev_sprites", {"smooth", "crisp"}, {"Smooth (the game's)", "Crisp"});
  p.Choice("Right stick", "grrev_rotate", {"aim", "speed", "game"},
           {"Aim", "Turn speed", "Game's own"});
  p.Number("Aim turn speed (0 = instant)", "grrev_aim_speed", 0, 400, 10, "%.0f%%", 198)->when = [] {
    return settings::Str("grrev_rotate", "aim") == "aim";
  };
  p.Number("Aim needs a push of", "grrev_aim_threshold", 20, 90, 5, "%.0f%%", 50)->when = [] {
    return settings::Str("grrev_rotate", "aim") == "aim";
  };
  p.Number("Top turn speed", "grrev_speed", 50, 200, 5, "%.0f%%", 110)->when = [] {
    return settings::Str("grrev_rotate", "aim") == "speed";
  };
  p.Number("Turn curve", "grrev_curve", 1.0, 3.0, 0.1, "%.1f", 2.0)->when = [] {
    return settings::Str("grrev_rotate", "aim") == "speed";
  };
  p.Number("Right stick dead zone", "grrev_deadzone", 0, 25, 1, "%.0f%%", 10)->when = [] {
    return settings::Str("grrev_rotate", "aim") != "game";
  };
  // (owner 2026-12-04: "set our GRRev name, and have it auto-fill and complete"; not set = its own letter picker)
  p.Text("High-score name", "grrev_name", "", 12, menu::kNone);
}

std::vector<Game> MakeGames(const fs::path& base) {
  std::vector<Game> g = {
      {"gridrunner", "GRIDRUNNER", "1982 - C64 - VIC-20 - ATARI 8-BIT", "LLAMASOFT", Kind::Versions},
      {"matrix", "MATRIX", "1983 - C64 - VIC-20 - C16 / PLUS/4", "LLAMASOFT", Kind::Versions},
      {"voidrunner", "VOIDRUNNER", "1987 - C16 - C64", "LLAMASOFT", Kind::Versions},
      {"sgr", "SUPER GRIDRUNNER", "1989 - ATARI ST - AMIGA", "LLAMASOFT", Kind::Program, "sgr.exe"},
      {"grpp", "GRIDRUNNER++", "2002 - PC", "LLAMASOFT - ENHANCED EDITION BY FROGACUDA", Kind::Program,
       "grpp\\grpp_enhanced.exe"},
      {"grrev", "GRIDRUNNER REVOLUTION", "2010 - PC - STEAM", "LLAMASOFT", Kind::Steam, "27810",
       L"GridRunnerRev_PC.exe"},
      {"grios", "GRIDRUNNER iOS", "2012 - iOS", "LLAMASOFT - MINOTAUR PROJECT REMASTERED (touchHLE)", Kind::Program,
       "grios\\Gridrunner.exe"},
      {"gr2018", "GRIDRUNNER 2018", "2018 - PC - STEAM - MINOTAUR ARCADE VOLUME 1", "LLAMASOFT", Kind::Steam, "906110",
       L"MinotaurArcade.exe"},
      {"more", "MORE LLAMASOFT", "JEFF MINTER'S GAMES ON STEAM", "AND OUR OTHER COLLECTIONS", Kind::Promo},
  };
  std::error_code ec;
  for (Game& x : g) {
    if (x.kind == Kind::NotYet) {
      x.status = "coming soon";
    } else if (x.kind == Kind::Versions) {
      for (const games8::Version& v : games8::All())
        if (std::strcmp(v.game, x.id) == 0) x.versions.push_back(&v);
      // an emulated version with our own machine's twin (same game, same machine) isn't offered: the native one is it,
      // its menu's Enhanced mode off the original as it was (retro8 --game=<id> still runs the emulated one)
      std::erase_if(x.versions, [&](const games8::Version* v) {
        if (v->native) return false;
        for (const games8::Version* w : x.versions)
          if (w->native && w->system == v->system) return true;
        return false;
      });
      // our remasters first (VIC-20 / C16, then C64), then any emulated ones in the table's order
      auto rank = [](const games8::Version* v) {   // (our remasters: VIC-20 / C16, then C64; then emulated)
        return !v->native ? 2 : v->system == games8::System::Vic20 || v->system == games8::System::C16 ? 0 : 1;
      };
      std::stable_sort(x.versions.begin(), x.versions.end(),
                       [&](const games8::Version* a, const games8::Version* b) { return rank(a) < rank(b); });
      int have = 0;
      for (const auto* v : x.versions)
        if (!FindImage(*v, base).empty()) ++have;
      if (!fs::exists(base / "retro8.exe", ec)) {
        x.status = "retro8.exe not found";
      } else if (have == 0) {
        x.status = "game files needed";
        x.help = {"Put the game files in the game folder next to the launcher:"};
        for (const auto* v : x.versions) x.help.push_back(std::string("    ") + v->files[0]);
      }
    } else if (x.kind == Kind::Program) {
      if (std::strcmp(x.id, "grpp") == 0) x.editions.assign(std::begin(kGrppEditions), std::end(kGrppEditions));
      if (std::strcmp(x.id, "sgr") == 0) {
        x.editions.assign(std::begin(kSgrEditions), std::end(kSgrEditions));
        x.missing = {HaveStDisk(base) ? "" : "Llamatron ST.msa", HaveAmigaDisk(base) ? "" : "the Amiga disk (.adf or .zip)"};
      }
      x.host_menu = std::strcmp(x.id, "grios") == 0 || std::strcmp(x.id, "grpp") == 0;
      if (!fs::exists(base / x.target, ec)) {
        x.status = std::string(x.target) + " not found";
        if (std::strcmp(x.id, "grpp") == 0) x.help = {"Build it: tools\\build_grpp.bat (after tools/get_third_party.sh)."};
        if (std::strcmp(x.id, "grios") == 0)
          x.help = {"Put Minotaur Project Remastered's Gridrunner.exe (the touchHLE build with the game in it)",
                    "in the grios folder next to the launcher (building: bash tools/get_grios.sh)."};
      } else if (std::strcmp(x.id, "sgr") == 0 && !x.missing[0].empty() && !x.missing[1].empty()) {
        x.status = "game files needed";
        x.help = {"Put the Llamatron disk (Llamatron ST.msa - Super Gridrunner is on it) or the Amiga disk (an",
                  ".adf, or a .zip holding one) in the game folder next to the launcher."};
      }
    } else if (x.kind == Kind::Steam) {
      x.host_menu = std::strcmp(x.id, "gr2018") == 0 || std::strcmp(x.id, "grrev") == 0;   // (our menu over them)
      const SteamHelper* h = HelperFor(x.target);
      const bool steam = !lwin::SteamGameDir(x.target).empty();
      bool gone = false;
      const fs::path own = OwnCopy(x.target, steam, &gone);
      if (gone) {
        x.status = "program not found";
        x.help = {"The program chosen for it is gone:", "    " + PathUtf8(own),
                  "Choose it again (or use Steam again) in the settings: Back."};
      } else if (!own.empty()) {   // from elsewhere: the launcher runs it itself
        x.exe = own;
        x.detail = std::strcmp(x.id, "grrev") == 0 ? "2010 - PC" : "2018 - PC - MINOTAUR ARCADE VOLUME 1";
        if (h && !HaveHelpers(*h, base)) {
          x.status = "helper missing";
          x.help = {std::string("Its fixes are missing from the launcher's folder (") + h->folder + "\\)",
                    "(A starts it anyway, as it is)"};
        }
      } else if (!steam) {
        x.status = "not installed";
        x.store = true;
        x.help = {std::string("Buy and install it in Steam (A opens its store page)."),
                  h ? "Then come back here: the launcher sets it up each time it starts it."
                    : "Then come back here: the launcher starts it through Steam.",
                  "Have it from elsewhere? Back > settings > choose its program."};
      } else if (h && !HaveHelpers(*h, base)) {
        x.status = "helper missing";
        std::string files;
        for (const char* d : h->dlls) files += (files.empty() ? "" : ", ") + std::string(h->folder) + "\\" + d;
        x.help = {"Its fixes are missing from the launcher's folder: " + files, "(A starts it anyway, as it is)"};
      } else if (h && lwin::UnderWine()) {
        const std::string opts = lwin::SteamLaunchOptions(x.target);
        if (opts != "?" && opts.find(h->needle) == std::string::npos) {
          x.status = "setup needed";
          x.help = {"One-time setup on the Steam Deck - in Steam:",
                    std::string(h->name) + " > Properties > General > Launch Options:",
                    std::string("    ") + h->override,
                    "(A starts it anyway, without the fixes)"};
        }
      }
    }
  }
  return g;
}

// A game's choices on Up / Down: its 8-bit versions, or its program's editions.
int Choices(const Game& g) { return g.kind == Kind::Versions ? int(g.versions.size()) : int(g.editions.size()); }
std::string ChoiceId(const Game& g, int k) { return g.kind == Kind::Versions ? g.versions[k]->id : g.editions[k].id; }

// The choice shown under a game's panel: the last one chosen (setting ver_<game>), else the first. (--version=K
// overrides it in tests.)
int g_version_test = -1;
int LastChoice(const Game& g) {
  const int n = Choices(g);
  if (n == 0) return 0;
  if (g_version_test >= 0) return std::min(g_version_test, n - 1);
  const std::string want = settings::Str(std::string("ver_") + g.id, "");
  for (int k = 0; k < n; ++k)
    if (want == ChoiceId(g, k)) return k;
  return 0;
}

std::vector<lview::Entry> ViewEntries(const std::vector<Game>& games, const fs::path& base) {
  std::vector<lview::Entry> out;
  for (const Game& g : games) {
    lview::Entry e;
    e.id = g.id;
    e.title = g.title;
    e.line1 = g.detail;
    e.line2 = g.by;
    e.status = g.status;
    e.help = g.help;
    e.ready = g.status.empty() || g.store || g.status == "setup needed" || g.status == "helper missing";
    if (g.kind == Kind::Promo) e.action = "SEE THE LIST";
    if (g.store) e.action = "OPEN THE STORE PAGE";
    if (g.kind == Kind::Program && !g.editions.empty()) e.art = g.editions[LastChoice(g)].art;
    if (g.status.empty() && Choices(g) > 1) {
      const int k = LastChoice(g);
      std::string name;
      if (g.kind == Kind::Versions) {
        const games8::Version& v = *g.versions[k];
        name = Machine(v);
        if (FindImage(v, base).empty()) e.status = std::string("game file missing: ") + v.files[0];
      } else {
        name = g.editions[k].name;
        if (k < int(g.missing.size()) && !g.missing[k].empty()) e.status = "game file missing: " + g.missing[k];
      }
      e.variant = "^  " + name + "  v";
      e.variant_count = std::to_string(k + 1) + " OF " + std::to_string(Choices(g));
    }
    out.push_back(e);
  }
  return out;
}

bool Missing(const Game& g) { return g.store || (g.kind != Kind::Promo && g.kind != Kind::Steam && !g.status.empty()); }

SDL_Gamepad* FirstPad() {
  int n = 0;
  SDL_JoystickID* ids = SDL_GetGamepads(&n);
  SDL_Gamepad* pad = nullptr;
  for (int k = 0; k < n && !pad; ++k) pad = SDL_GetGamepadFromID(ids[k]);
  SDL_free(ids);
  return pad;
}

// Starts a program next to the launcher with arguments; its process handle, or nullptr.
// ours = one of our programs (they take --from-launcher; others reject arguments they don't know).
// log: a file for its stdout / stderr (the programs that aren't ours keep no log of their own: Gridrunner++ printed
// why it wouldn't start on the Deck to nowhere), or empty (ours write their own).
HANDLE StartProgram(const fs::path& exe, const std::wstring& args, bool ours = true, const fs::path& log = {}) {
  AllowSetForegroundWindow(ASFW_ANY);   // we have the foreground, so the game may take it
  STARTUPINFOW si{};
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi{};
  HANDLE out = INVALID_HANDLE_VALUE;
  if (!log.empty()) {
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    out = CreateFileW(log.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, CREATE_ALWAYS,
                      FILE_ATTRIBUTE_NORMAL, nullptr);
    if (out != INVALID_HANDLE_VALUE) {
      si.dwFlags = STARTF_USESTDHANDLES;
      si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
      si.hStdOutput = si.hStdError = out;
    }
  }
  std::wstring cmd = L"\"" + exe.wstring() + L"\" " + args + (ours ? L" --from-launcher" : L"");
  const BOOL ok = CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, out != INVALID_HANDLE_VALUE, 0, nullptr,
                                 exe.parent_path().c_str(), &si, &pi);
  if (out != INVALID_HANDLE_VALUE) CloseHandle(out);
  if (!ok) return nullptr;
  CloseHandle(pi.hThread);
  return pi.hProcess;
}

std::wstring Widen(const std::string& s) { return std::wstring(s.begin(), s.end()); }

// A line in the launcher's log (stderr: userdata/logs/launcher.log), with the seconds since it started.
void Note(const char* fmt, ...) {
  std::fprintf(stderr, "%8.2f launcher: ", SDL_GetTicks() / 1000.0);
  va_list args;
  va_start(args, fmt);
  std::vfprintf(stderr, fmt, args);
  va_end(args);
}

// Esc over a hosted game: a global hotkey while it runs (its window has the keyboard), seen here as WM_HOTKEY.
constexpr int kEscHotkey = 1;
bool g_hotkey = false;
bool SDLCALL MessageHook(void*, MSG* msg) {
  if (msg->message == WM_HOTKEY && msg->wParam == kEscHotkey) g_hotkey = true;
  return true;
}

}  // namespace

int main(int argc, char** argv) {
  std::string shot, autostart;
  int select_arg = -1, menu_test = 0, more_test = -1;
  double game_menu_at = -1;   // tests: the hosted game's menu opens this many seconds after it starts
  bool steam_button_arg = false;   // --steam-button: press Y (add to Steam / its art) at start (tests)
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    if (a.rfind("--shot=", 0) == 0) shot = a.substr(7);
    else if (a.rfind("--autostart=", 0) == 0) autostart = a.substr(12);
    else if (a.rfind("--select=", 0) == 0) select_arg = std::atoi(a.c_str() + 9);
    else if (a == "--menu") menu_test = 1;
    else if (a == "--menu=all") menu_test = 2;
    else if (a.rfind("--more=", 0) == 0) more_test = std::atoi(a.c_str() + 7);
    else if (a.rfind("--version=", 0) == 0) g_version_test = std::atoi(a.c_str() + 10);
    else if (a.rfind("--game-menu-at=", 0) == 0) game_menu_at = std::atof(a.c_str() + 15);
    else if (a == "--steam-button") steam_button_arg = true;
  }
  SetProcessDPIAware();
  // The pad in the background too: Back over a game with our menu hosted here (Gridrunner iOS); the Deck's Steam
  // games. (The launcher's own controls still need the focus on Windows: pad_ours.)
  SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
  SDL_SetHint(SDL_HINT_JOYSTICK_ENHANCED_REPORTS, "auto");   // (a Bluetooth DualSense left in its DirectInput
  // mode: SDL's enhanced reports break DirectInput for games without SDL - Gridrunner Revolution - until the
  // pad is switched off; "auto" switches only when rumble etc. is used)
  if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
    std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
    return 1;
  }
  const fs::path base(SDL_GetBasePath());
  const fs::path udir = base / "userdata";
  fs::create_directories(udir);
  // A log (userdata/logs/launcher.log; the last run's kept): what happened around a game - found, its menu, ended.
  // Not in tests (--autostart / --shot read stderr themselves).
  if (autostart.empty() && shot.empty()) runlog::Start(udir, "launcher");
  settings::SetDefaultText(kDefaults);
  settings::Load((udir / "launcher_settings.txt").string());

  SDL_Window* win = SDL_CreateWindow("Gridrunner Collection", 1280, 720, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
  SDL_Renderer* ren = win ? SDL_CreateRenderer(win, nullptr) : nullptr;
  if (!ren) {
    std::fprintf(stderr, "window: %s\n", SDL_GetError());
    return 1;
  }
  SDL_SetRenderVSync(ren, 1);
  SDL_HideCursor();
  if (settings::Num("fullscreen", 1) != 0 && shot.empty()) SDL_SetWindowFullscreen(win, true);

  const fs::path art = fs::exists(base / "art") ? base / "art" : base / ".." / "art" / "panels";
  lview::Init(ren, art);
  std::vector<Game> games;
  int sel = 0;
  auto reload_games = [&] {
    const std::string was = sel < int(games.size()) ? games[sel].id : "gridrunner";
    std::vector<Game> all = MakeGames(base), shown;
    if (settings::Num("hide_missing", 0) != 0)
      for (Game& g : all)
        if (!Missing(g)) shown.push_back(g);
    games = shown.empty() ? all : shown;
    sel = 0;
    for (int k = 0; k < int(games.size()); ++k)
      if (was == games[k].id) sel = k;
    lview::SetEntries(ViewEntries(games, base));
  };
  reload_games();
  {
    const fs::path snd = fs::exists(base / "sounds") ? base / "sounds" : base / ".." / "art" / "sounds";
    std::vector<std::string> ids;
    for (const Game& g : MakeGames(base)) ids.push_back(g.id);
    lsound::Init(snd, ids);
  }
  if (select_arg >= 0 && select_arg < int(games.size())) sel = select_arg;
  std::string message;
  HANDLE child = nullptr;
  uint64_t child_started = 0, child_first_push = 0, last_push = 0;
  int child_pushed = 0;
  std::string starting;
  int starting_i = -1;
  uint64_t ignore_until = 0;
  const wchar_t* steam_wait = nullptr;
  uint64_t steam_wait_start = 0;
  const wchar_t* deck_exe = nullptr;   // the Deck: a Steam game watched in Linux's process list
  uint64_t deck_start = 0, deck_check = 0;
  bool deck_seen = false, bg_ok = true;
  int deck_misses = 0;
  bool running = true;
  uint64_t last_frame = 0;
  int frames = 0;
  float stick_x = 0.f, stick_y = 0.f;

  auto draw_starting = [&] {
    lview::DrawStarting(ren, starting_i, starting);
    SDL_RenderPresent(ren);
  };
  // Runs an 8-bit version in retro8.exe.
  auto start_version = [&](int i, const games8::Version& v) {
    starting_i = i;
    message.clear();
    if (FindImage(v, base).empty()) {
      message = std::string("put ") + v.files[0] + " in the game folder";
      return;
    }
    settings::Save(std::string("ver_") + games[i].id, v.id);
    lview::SetEntries(ViewEntries(games, base));
    starting = std::string("STARTING ") + games[i].title + " - " + Machine(v) + "...";
    draw_starting();
    child = StartProgram(base / "retro8.exe", L"--game=" + Widen(v.id));
    Note("started retro8.exe --game=%s: %s\n", v.id, child ? "ok" : "failed");
    if (!child) {
      starting.clear();
      message = "could not start retro8.exe";
      return;
    }
    child_started = SDL_GetTicksNS();
    child_pushed = 0;
  };
  // Runs a program, in edition k if it has editions: Super Gridrunner (sgr.exe: ours, --from-launcher), Gridrunner++
  // (grpp\grpp_enhanced.exe: its saves in userdata\grpp, fullscreen until its own display setting is saved),
  // Gridrunner iOS (grios\Gridrunner.exe: its options, log and saves next to it).
  auto start_program = [&](int i, int k) {
    const Game& g = games[i];
    starting_i = i;
    message.clear();
    std::wstring args;
    std::string name = g.title;
    if (k >= 0 && k < int(g.editions.size())) {
      args = Widen(g.editions[k].args);
      if (g.editions.size() > 1) name += std::string(" - ") + g.editions[k].name;
    }
    // Ours take --from-launcher; Frogacuda's Gridrunner++ and touchHLE (Gridrunner iOS, its options built in:
    // fullscreen, Back quits) only their own arguments.
    const bool ours = std::strcmp(g.id, "grpp") != 0 && std::strcmp(g.id, "grios") != 0;
    if (std::strcmp(g.id, "grpp") == 0) {
      std::error_code ec;
      const fs::path saves = base / "userdata" / g.id;
      fs::create_directories(saves, ec);
      // (--quit-on-close, our patch: our menu's "Return to launcher" closes its window - it saves and quits at once,
      // no replay prompt we couldn't show)
      args += L" --default-fullscreen --quit-on-close --save-dir \"" + saves.wstring() + L"\"";
    }
    if (std::strcmp(g.id, "grios") == 0) args += GriosArgs();
    starting = "STARTING " + name + "...";
    draw_starting();
    std::error_code lec;
    fs::create_directories(base / "userdata" / "logs", lec);
    child = StartProgram(base / g.target, args, ours,
                         ours ? fs::path() : base / "userdata" / "logs" / (std::string(g.id) + ".log"));
    Note("started %s: %s\n", g.target, child ? "ok" : "failed");
    if (!child) {
      starting.clear();
      message = std::string("could not start ") + g.target;
      return;
    }
    child_started = SDL_GetTicksNS();
    child_pushed = 0;
  };
  auto start_steam = [&](int i) {
    const Game& g = games[i];
    starting_i = i;
    message.clear();
    if (g.store) {
      const std::string url = std::string("steam://store/") + g.target;
      if (std::getenv("LAUNCHER_DRY_URL")) Note("would open %s\n", url.c_str());
      else message = SDL_OpenURL(url.c_str()) ? "opening the Steam store page..." : "could not open Steam";
      return;
    }
    if (!g.exe.empty()) {   // from elsewhere: its fixes next to it, then run it ourselves (watched as our own games)
      const SteamHelper* h = HelperFor(g.target);
      if (h && HaveHelpers(*h, base)) {
        const std::string err = PrepareHelpers(*h, base);
        if (!err.empty()) {
          message = err;
          return;
        }
        if (std::strcmp(g.target, "27810") == 0) WriteGrrevSettings();
        if (std::strcmp(g.target, "906110") == 0) WriteGr2018Settings();
      }
      if (std::getenv("LAUNCHER_DRY_URL")) {   // tests: don't really start it
        Note("would run %s\n", PathUtf8(g.exe).c_str());
        return;
      }
      // Under Proton a helper DLL next to the program is used only with a native-first override: ours, in front of
      // Proton's own (put back after: only this program inherits it).
      std::wstring old_env;
      bool had_env = false;
      if (h && lwin::UnderWine()) {
        std::vector<wchar_t> buf(32768);
        had_env = GetEnvironmentVariableW(L"WINEDLLOVERRIDES", buf.data(), DWORD(buf.size())) > 0;
        if (had_env) old_env = buf.data();
        SetEnvironmentVariableW(L"WINEDLLOVERRIDES",
                                (had_env && !old_env.empty() ? std::wstring(h->wine_dlls) + L";" + old_env
                                                             : std::wstring(h->wine_dlls)).c_str());
      }
      starting = std::string("STARTING ") + g.title + "...";
      draw_starting();
      child = StartProgram(g.exe, L"", false);
      if (h && lwin::UnderWine()) SetEnvironmentVariableW(L"WINEDLLOVERRIDES", had_env ? old_env.c_str() : nullptr);
      Note("started %s (not Steam): %s\n", PathUtf8(g.exe).c_str(), child ? "ok" : "failed");
      if (!child) {
        starting.clear();
        message = "could not start " + PathUtf8(g.exe.filename());
        return;
      }
      child_started = SDL_GetTicksNS();
      child_pushed = 0;
      return;
    }
    if (const SteamHelper* h = HelperFor(g.target); h && HaveHelpers(*h, base)) {   // its fixes next to it first
      const std::string err = PrepareHelpers(*h, base);
      if (!err.empty()) {
        message = err;
        return;
      }
      if (std::strcmp(g.target, "27810") == 0) WriteGrrevSettings();
      if (std::strcmp(g.target, "906110") == 0) WriteGr2018Settings();
    }
    AllowSetForegroundWindow(ASFW_ANY);
    const std::string url = std::string("steam://rungameid/") + g.target;
    if (std::getenv("LAUNCHER_DRY_URL")) {
      Note("would open %s\n", url.c_str());
    } else if (!SDL_OpenURL(url.c_str())) {
      message = "could not open Steam";
      return;
    }
    if (g.steam_exe && !lwin::UnderWine()) {   // wait for its program underneath, as for our own games
      starting = std::string("STARTING ") + g.title + "...";
      draw_starting();
      steam_wait = g.steam_exe;
      steam_wait_start = SDL_GetTicksNS();
    } else {
      message = std::string("starting ") + g.title + " in Steam...";
      if (lwin::UnderWine() && g.steam_exe) {
        deck_exe = g.steam_exe;
        deck_start = SDL_GetTicksNS();
        deck_seen = false;
        deck_misses = 0;
        bg_ok = false;
      }
    }
  };

  // ---- the MORE LLAMASOFT list over the picker ----
  bool more_open = false;
  int more_sel = 0;
  std::string more_msg;
  {
    std::vector<lview::MoreItem> items;
    for (const MoreGame& m : kMore)
      items.push_back({m.key, m.title, m.line, m.app ? "OPEN ITS STEAM PAGE" : "OPEN THE PROJECT PAGE (GITHUB)"});
    lview::SetMore(items, kMoreFirstOurs);
  }
  auto more_link = [&] {
    const MoreGame& m = kMore[more_sel];
    std::string url = m.url;
    if (m.app && (lwin::UnderWine() || !lwin::SteamRoots().empty())) url = std::string("steam://store/") + m.app;
    else if (!m.app && lwin::UnderWine()) url = "steam://openurl/" + url;
    if (std::getenv("LAUNCHER_DRY_URL")) Note("would open %s\n", url.c_str());
    else if (!SDL_OpenURL(url.c_str())) { more_msg = "could not open " + url; return; }
    more_msg = m.app ? "opening the Steam page..." : "opening the project page...";
  };

  // ---- Add to Steam (Y; keyboard S): this program as a non-Steam game, with its library art (steam_art\ next to it,
  // else the repo's art\steam - tools/steam_art.py). Steam keeps its shortcuts in memory and writes them back on
  // exit, so a new one is only written with Steam closed: it is closed (asked first: press Y again) and started
  // again. In Steam already (always on the Deck, which runs it from Steam): Y writes the art again. As the Tempest
  // Collection's launcher (steam_shortcut.cpp from there). ----
  wchar_t self_buf[MAX_PATH] = {};
  GetModuleFileNameW(nullptr, self_buf, MAX_PATH);
  const fs::path self_exe(self_buf);
  const fs::path steam_art = fs::exists(base / "steam_art") ? base / "steam_art" : base / ".." / "art" / "steam";
  steamsc::Shortcut shortcut;
  uint64_t steam_confirm_until = 0;   // "press Y again" (Steam is running and has to close)
  auto refresh_steam = [&] {
    shortcut = steamsc::Find(lwin::SteamRoots(), self_exe.filename().wstring());
    std::string hint;
    if (!shortcut.config.empty() && fs::exists(steam_art)) {
      if (shortcut.found) hint = "Y  STEAM ART";
      else if (!lwin::UnderWine()) hint = "Y  ADD TO STEAM";
    }
    lview::SetExtraHint(hint);
  };
  refresh_steam();
  auto steam_button = [&] {
    message.clear();
    if (shortcut.config.empty()) { message = "Steam not found"; return; }
    if (!fs::exists(steam_art)) { message = "no steam_art folder next to the launcher"; return; }
    if (shortcut.found) {   // in Steam already: the art only (Steam may run)
      const std::string err = steamsc::WriteArt(shortcut, steam_art);
      message = err.empty() ? "Steam art set - Steam shows it after a restart" : err;
      return;
    }
    if (lwin::UnderWine()) {   // the Deck: it runs from Steam, so it is in there under another name or account
      message = "add GridrunnerCollection.exe to Steam in desktop mode";
      return;
    }
    const fs::path steam_exe = lwin::SteamExePath();
    bool reopen = false;
    HANDLE running_steam = std::getenv("LAUNCHER_STEAM_NOT_RUNNING") ? nullptr : lwin::FindProcess(L"steam.exe");
    if (HANDLE h = running_steam) {   // Steam keeps the list in memory: it has to close first
      CloseHandle(h);
      const uint64_t now = SDL_GetTicksNS();
      if (now > steam_confirm_until) {
        steam_confirm_until = now + 6000000000ull;
        message = "Steam closes for a moment to add it - press Y again";
        return;
      }
      steam_confirm_until = 0;
      if (steam_exe.empty() || !lwin::RunDetached(steam_exe, L"-shutdown")) { message = "could not close Steam"; return; }
      const uint64_t t0 = SDL_GetTicksNS();
      bool closed = false;
      while (SDL_GetTicksNS() - t0 < 40000000000ull) {   // up to 40 s
        lview::DrawStarting(ren, -1, "CLOSING STEAM...");
        SDL_RenderPresent(ren);
        SDL_Event e;
        while (SDL_PollEvent(&e)) {}
        SDL_Delay(250);
        HANDLE s = lwin::FindProcess(L"steam.exe");
        if (!s) { closed = true; break; }
        CloseHandle(s);
      }
      if (!closed) { message = "Steam did not close - try again with Steam closed"; return; }
      SDL_Delay(1000);   // (its last writes)
      reopen = true;
    }
    // the icon = the exe (res/gridrunner.ico is in it): Steam's desktop shortcut (.url) copies it, and Windows shows no
    // icon for a .png there (steam_art\icon_256.png gave a blank one)
    std::string err = steamsc::Add(shortcut, "Gridrunner Collection", self_exe, self_exe);
    if (err.empty()) err = steamsc::WriteArt(shortcut, steam_art);
    if (reopen && !steam_exe.empty()) lwin::RunDetached(steam_exe, L"");
    message = err.empty() ? "added to Steam as Gridrunner Collection" : err;
    Note("steam: %s\n", message.c_str());
    refresh_steam();
  };

  if (steam_button_arg) {
    steam_button();
    std::fprintf(stderr, "steam button: %s\n", message.c_str());
  }

  int pending = -1, pending_version = -1;   // started once the start warp has played
  auto go = [&](int i, int version) {
    pending = i;
    pending_version = version;
    lview::StartWarp(i);
    lsound::Launch(games[i].id);
  };
  auto move = [&](int d) {
    if (pending >= 0) return;
    const int was = sel;
    sel = std::clamp(sel + d, 0, int(games.size()) - 1);
    if (sel != was) lsound::Move(games[sel].id);
    message.clear();
  };
  // Up / Down on a game with several versions / editions: the next / previous one (round), remembered at once.
  auto cycle_version = [&](int d) {
    if (pending >= 0) return;
    const Game& g = games[sel];
    const int n = Choices(g);
    if (!g.status.empty() || n < 2) return;
    const int k = (LastChoice(g) + d + n) % n;
    g_version_test = -1;
    settings::Save(std::string("ver_") + g.id, ChoiceId(g, k));
    lview::SetEntries(ViewEntries(games, base));
    lsound::Move(g.id);
    message.clear();
  };
  auto request_start = [&](int i) {
    if (pending >= 0) return;
    const Game& g = games[i];
    if (g.kind == Kind::Promo) {
      more_open = true;
      more_msg.clear();
      return;
    }
    const bool steam_ok = g.kind == Kind::Steam && (g.status == "setup needed" || g.status == "helper missing");
    if (g.kind == Kind::NotYet || (!g.status.empty() && !g.store && !steam_ok)) {
      message = std::string(g.title) + ": " + g.status;
      return;
    }
    if (g.store) { start_steam(i); return; }
    if (g.kind == Kind::Versions) {
      const games8::Version& v = *g.versions[LastChoice(g)];
      if (FindImage(v, base).empty()) {
        message = std::string("put ") + v.files[0] + " in the game folder";
        return;
      }
    }
    if (const int k = LastChoice(g); k < int(g.missing.size()) && !g.missing[k].empty()) {
      message = "put " + g.missing[k] + " in the game folder";
      return;
    }
    go(i, LastChoice(g));
  };

  // ---- the settings menu (Back / Esc) ----
  auto install_launcher_menu = [&] {
    menu::SetAccent(90 / 255.f, 1.f, 120 / 255.f);
    menu::SetPausedNote(false);
    menu::Page p;
    p.Button("Resume", menu::kClose, true);
    p.Header("SOUND");
    p.Choice("Master volume (every game)", "master_volume",
             {"0", "0.1", "0.2", "0.3", "0.4", "0.5", "0.6", "0.7", "0.8", "0.9", "1", "1.1", "1.2", "1.3", "1.4", "1.5"},
             {"Off", "10%", "20%", "30%", "40%", "50%", "60%", "70%", "80%", "90%", "100%", "110%", "120%", "130%",
              "140%", "150%"})->def_value = "1";
    p.Choice("Even out the games' loudness", "even_loudness", {"1", "0"}, {"On", "Off"});
    p.Choice("Launcher sounds", "sting_volume", {"0", "0.25", "0.5", "0.75", "1"}, {"Off", "25%", "50%", "75%", "Full"})
        ->def_value = "1";
    p.Header("LAUNCHER");
    p.Button("Fullscreen", menu::kToggleFullscreen);
    p.Choice("Background motion", "motion", {"full", "reduced", "still"}, {"Full", "Reduced", "Still"});
    p.Choice("Hide games that can't start here", "hide_missing", {"0", "1"}, {"Off", "On"});
    AddGr2018Settings(p);   // (owner 2026-12-05: both on every panel)
    AddGrrevSettings(p);
    p.Header("GAMES FROM OUTSIDE STEAM");   // (another store, a backup: the launcher runs the program itself)
    p.Button("Choose Gridrunner Revolution's .exe", kPickGrrev, true);
    p.Button("  Use Steam's Revolution again", kSteamGrrev)->when = [] {
      return !settings::Str("grrev_exe", "").empty();
    };
    p.Button("Choose Gridrunner 2018's .exe", kPickGr2018, true);
    p.Button("  Use Steam's Gridrunner 2018 again", kSteamGr2018)->when = [] {
      return !settings::Str("gr2018_exe", "").empty();
    };
    p.Header("");
    p.Button("Quit the collection", menu::kQuit, true);
    menu::SetPage("GRIDRUNNER COLLECTION - SETTINGS", std::move(p));
  };
  install_launcher_menu();
  // A hosted game's menu (Game::host_menu: Gridrunner iOS, Gridrunner 2018), over its frozen picture.
  enum { kGameRestart = menu::kGameAction };
  auto install_game_menu = [&](const Game& g) {
    menu::SetPausedNote(true);
    menu::Page p;
    p.Button("Resume", menu::kClose, true);
    if (std::strcmp(g.id, "grios") != 0) {   // Gridrunner 2018, Revolution, Gridrunner++: a way out (their own options)
      if (std::strcmp(g.id, "grrev") == 0) {   // (their launcher colours)
        menu::SetAccent(80 / 255.f, 200 / 255.f, 1.f);
        AddGrrevSettings(p);   // (applied when it resumes: the helper reads its file again)
      }
      else if (std::strcmp(g.id, "grpp") == 0) menu::SetAccent(1.f, 90 / 255.f, 170 / 255.f);
      else menu::SetAccent(1.f, 80 / 255.f, 80 / 255.f);
      p.Header("");
      p.Button("Return to launcher", menu::kQuit, true);
      menu::SetPage(std::string(g.title) + (std::strcmp(g.id, "gr2018") == 0 ? " - MINOTAUR ARCADE" : ""), std::move(p));
      return;
    }
    menu::SetAccent(120 / 255.f, 1.f, 230 / 255.f);   // (its launcher colour)
    p.Button("Restart the game (applies the settings)", kGameRestart, true);
    p.Header("SETTINGS - ON RESTART");
    p.Choice("Volume", "grios_volume", {"0.25", "0.5", "0.75", "1"}, {"25%", "50%", "75%", "100%"})->def_value = "1";
    p.Choice("Bezel", "grios_bezel", {"art", "plain"}, {"Gridrunner art", "Black bars"});
    p.Choice("High detail", "grios_detail", {"1", "0"}, {"On (sharp)", "Off (as the iPad drew it)"});
    p.Number("Stick dead zone", "grios_deadzone", 0.05, 0.5, 0.01, "%.2f", 0.18);
    p.Choice("Fullscreen", "grios_fullscreen", {"1", "0"}, {"On", "Off (a window)"});
    p.Header("");
    p.Button("Return to launcher", menu::kQuit, true);
    std::string title = g.title;
    menu::SetPage(title + " - SETTINGS", std::move(p));
  };
  std::string hide_was = settings::Str("hide_missing", "0");
  auto apply_settings = [&] {
    lsound::SetVolume(float(settings::Num("sting_volume", 1) * settings::Num("master_volume", 1)));
    const std::string m = settings::Str("motion", "full");
    lview::SetMotion(m == "still" ? 0.f : m == "reduced" ? 0.35f : 1.f);
    const std::string hide = settings::Str("hide_missing", "0");
    if (hide != hide_was) {
      hide_was = hide;
      reload_games();
    }
  };
  auto toggle_fullscreen = [&] {
    const bool on = !(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN);
    SDL_SetWindowFullscreen(win, on);
    settings::Save("fullscreen", on ? "1" : "0");
  };
  if (menu_test) install_launcher_menu(), menu::Open(menu_test == 2);
  if (more_test >= 0) {
    more_open = true;
    more_sel = std::min(more_test, int(std::size(kMore)) - 1);
  }
  if (!autostart.empty()) {
    for (int i = 0; i < int(games.size()); ++i) {
      for (const auto* v : games[i].versions)
        if (autostart == v->id) start_version(i, *v);
      for (int k = 0; k < int(games[i].editions.size()); ++k)   // a program's edition: <game>/<edition>
        if (autostart == std::string(games[i].id) + "/" + games[i].editions[k].id) start_program(i, k);
      if (games[i].kind == Kind::Program && games[i].editions.empty() && autostart == games[i].id) start_program(i, -1);
      if (games[i].kind == Kind::Steam && autostart == games[i].id) start_steam(i);   // (its helpers first)
    }
  }

  HWND me = static_cast<HWND>(
      SDL_GetPointerProperty(SDL_GetWindowProperties(win), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
  uint64_t reclaim_until = 0, reclaim_last = 0, front_since = 0;
  auto reclaim_front = [&] {
    reclaim_until = SDL_GetTicksNS() + 6000000000ull;
    reclaim_last = front_since = 0;
  };
  // Back from a game: the pad is ignored until every button is let go (+ 0.3 s) - a press that ended the game (its
  // menu's "Return to launcher") or one made while it was closing would start it again here (owner's test).
  bool wait_release = false;
  auto back_from_game = [&] {
    starting.clear();
    SDL_ShowWindow(win);   // (unmapped on the Deck while a game ran after its menu)
    reload_games();
    SDL_RaiseWindow(win);
    lwin::ForceForeground(me);
    reclaim_front();
    ignore_until = SDL_GetTicksNS() + 400000000ull;
    wait_release = true;
  };
  auto any_button_held = [] {
    int n = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&n);
    bool held = false;
    for (int k = 0; k < n && !held; ++k)
      if (SDL_Gamepad* p = SDL_GetGamepadFromID(ids[k]))
        for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT && !held; ++b) held = SDL_GetGamepadButton(p, SDL_GamepadButton(b));
    SDL_free(ids);
    return held;
  };

  // ---- a hosted game's menu (Game::host_menu) ----
  bool game_menu = false, back_pressed = false, game_menu_tested = false, hotkey_on = false;
  SDL_JoystickID menu_pad = 0;   // the controller Back came from: the menu reads it (0: the first)
  HWND game_hwnd = nullptr;       // the game's window when its menu opened (FindGameWindow)
  int game_menu_frames = 0, game_restart = -1;
  uint64_t game_closing_until = 0;
  SDL_Texture* game_menu_tex = nullptr;
  SDL_SetWindowsMessageHook(MessageHook, nullptr);
  auto set_hotkey = [&](bool on) {   // Esc: ours while the hosted game runs (not while our menu is up)
    if (on == hotkey_on) return;
    if (on) hotkey_on = RegisterHotKey(me, kEscHotkey, MOD_NOREPEAT, VK_ESCAPE) != 0;
    else UnregisterHotKey(me, kEscHotkey), hotkey_on = false;
  };
  // Freezes the game (every thread: no frames, no sound), keeps its picture, and brings our window up with its menu.
  auto open_game_menu = [&](const Game& g) {
    game_hwnd = lwin::FindGameWindow(GetProcessId(child));
    const HWND gw = game_hwnd;
    {
      wchar_t cls[64] = {};
      RECT r{};
      if (gw) GetClassNameW(gw, cls, 64), GetWindowRect(gw, &r);
      char c8[64] = {};
      for (int k = 0; k < 63 && cls[k]; ++k) c8[k] = char(cls[k] < 128 ? cls[k] : '?');
      Note("its window: %s %ldx%ld at %ld,%ld%s\n", gw ? c8 : "(none)", r.right - r.left, r.bottom - r.top, r.left,
           r.top, gw && GetForegroundWindow() == gw ? " (in front)" : "");
    }
    std::vector<uint32_t> px;
    int pw = 0, ph = 0;
    bool lit = false;   // (a capture that's all black - a GL window under Wine - is no picture)
    if (gw && lwin::CaptureWindow(gw, &px, &pw, &ph))
      for (size_t k = 0; k < px.size() && !lit; k += 97) lit = (px[k] & 0xFFFFFF) != 0;
    if (!lit) Note("no picture of the game\n");
    if (lit) {
      game_menu_tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STATIC, pw, ph);
      if (game_menu_tex) {
        SDL_UpdateTexture(game_menu_tex, nullptr, px.data(), pw * 4);
        SDL_SetTextureScaleMode(game_menu_tex, SDL_SCALEMODE_LINEAR);
      }
    }
    // Our window to the front BEFORE the game is frozen: taking the front sends the game's window activation messages
    // (synchronously - ForceForeground even joins its input queue), which a frozen thread never answers: the
    // launcher hung there (owner's test, 2026-12-01). So: the front first, waited for, then the freeze.
    // Under Proton on the Deck, gamescope shows the app's most recently MAPPED window and ignores raises (owner's
    // test: the menu worked, unseen, under the game): our window is unmapped and mapped again - the newest.
    if (lwin::UnderWine()) {
      SDL_HideWindow(win);
      SDL_ShowWindow(win);
      Note("our window mapped again (gamescope shows the newest)\n");
    }
    SDL_RaiseWindow(win);
    lwin::ForceForeground(me);
    for (uint64_t until = SDL_GetTicksNS() + (lwin::UnderWine() ? 0ull : 500000000ull);
         GetForegroundWindow() != me && SDL_GetTicksNS() < until;) {
      SDL_PumpEvents();
      SDL_Delay(5);
    }
    if (GetForegroundWindow() != me && !lwin::UnderWine()) Note("didn't get the front before pausing the game\n");
    // A game in exclusive fullscreen (Gridrunner 2018: the GL beta's "Start FullScreen") keeps the display until it
    // has handled losing the front - it minimises and gives the desktop mode back. Frozen before that, its picture
    // stayed over our menu (owner's test: "the picture would pause but no menu"). So: a hosted Steam game filling the
    // screen (Gridrunner 2018, Revolution) is waited for to minimise.
    // (Revolution with its helper is a borderless window: it never minimises - no wait. Without it: exclusive.)
    const SteamHelper* sh = g.kind == Kind::Steam ? HelperFor(g.target) : nullptr;
    const bool exclusive =
        std::strcmp(g.id, "gr2018") == 0 || (std::strcmp(g.id, "grrev") == 0 && !(sh && HaveHelpers(*sh, base)));
    if (exclusive && gw && lwin::CoversMonitor(gw)) {
      const uint64_t t0 = SDL_GetTicksNS();
      while (!IsIconic(gw) && SDL_GetTicksNS() - t0 < 1500000000ull) {
        SDL_PumpEvents();
        SDL_Delay(10);
      }
      Note("the game %s after %.2f s\n", IsIconic(gw) ? "minimised" : "did not minimise",
                   (SDL_GetTicksNS() - t0) / 1e9);
    }
    if (!lwin::SuspendProcess(child)) Note("couldn't pause the game\n");
    set_hotkey(false);
    install_game_menu(g);
    menu::Open();
    game_menu = true;
    game_menu_frames = 0;
    Note("%s's menu opened\n", g.id);
  };
  // 0 resume, 1 restart (closed, then started again with the settings now), 2 return to the launcher. Closing is the
  // game's window closed (touchHLE quits as iOS would: applicationWillTerminate - it saves), ended after 5 s if not.
  auto close_game_menu = [&](int how) {
    menu::Close();
    if (starting_i >= 0 && starting_i < int(games.size()) && std::strcmp(games[starting_i].id, "grrev") == 0)
      WriteGrrevSettings();
    install_launcher_menu();
    game_menu = false;
    if (game_menu_tex) SDL_DestroyTexture(game_menu_tex), game_menu_tex = nullptr;
    if (how == 0)   // the button that chose Resume let go first (else the game sees it pressed: a touch)
      for (uint64_t until = SDL_GetTicksNS() + 500000000ull; SDL_GetTicksNS() < until;) {
        SDL_UpdateGamepads();
        SDL_Gamepad* p = menu_pad ? SDL_GetGamepadFromID(menu_pad) : nullptr;
        if (!p) p = FirstPad();
        bool held = false;
        for (int b = 0; p && b < SDL_GAMEPAD_BUTTON_COUNT; ++b) held |= SDL_GetGamepadButton(p, SDL_GamepadButton(b));
        if (!held) break;
        SDL_Delay(5);
      }
    lwin::ResumeProcess(child);
    const HWND gw = game_hwnd && IsWindow(game_hwnd) ? game_hwnd : lwin::FindProcessWindow(GetProcessId(child));
    if (how == 0) {
      // (the Deck: our window unmapped, so gamescope shows the game's again; mapped back when the game ends)
      if (lwin::UnderWine()) SDL_HideWindow(win), Note("our window unmapped: the game shown\n");
      AllowSetForegroundWindow(GetProcessId(child));
      if (gw && IsIconic(gw)) ShowWindow(gw, SW_RESTORE);   // (a fullscreen game minimised when it lost the front)
      if (gw) SetForegroundWindow(gw);
      child_started = SDL_GetTicksNS(), child_pushed = 0;   // (pushed to the front again, as at its start)
      back_pressed = g_hotkey = false;
      return;
    }
    game_restart = how == 1 ? starting_i : -1;
    starting = how == 1 ? "RESTARTING " + std::string(games[starting_i].title) + "..." : "RETURNING TO THE LAUNCHER...";
    if (gw) PostMessageW(gw, WM_CLOSE, 0, 0);
    game_closing_until = SDL_GetTicksNS() + 5000000000ull;
    Note("closing the game (%s)\n", how == 1 ? "restart" : "back to the launcher");
  };
  while (running) {
    if (reclaim_until && !child && !steam_wait) {   // after a game: take the front back for a few seconds
      const uint64_t now = SDL_GetTicksNS();
      if (now > reclaim_until) {
        reclaim_until = 0;
      } else if (GetForegroundWindow() == me) {
        if (!front_since) front_since = now;
        else if (now - front_since > 1500000000ull) reclaim_until = 0;
      } else if (now - reclaim_last > 250000000ull) {
        front_since = 0;
        reclaim_last = now;
        SDL_RaiseWindow(win);
        lwin::ForceForeground(me);
      }
    }
    if (steam_wait && !child) {   // Steam is starting a game: wait for its program (60 s; Esc gives up)
      SDL_Delay(100);
      bool give_up = SDL_GetTicksNS() - steam_wait_start > 60000000000ull;
      SDL_Event e;
      while (SDL_PollEvent(&e)) {
        if (e.type == SDL_EVENT_GAMEPAD_ADDED) SDL_OpenGamepad(e.gdevice.which);
        if (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_ESCAPE) give_up = true;
      }
      if (HANDLE h = lwin::FindProcess(steam_wait)) {
        Note("Steam started it - process %lu\n", GetProcessId(h));
        child = h;
        child_started = SDL_GetTicksNS();
        child_pushed = 0;
        steam_wait = nullptr;
      } else if (give_up) {
        steam_wait = nullptr;
        starting.clear();
        message = "the game did not start (Steam)";
      } else {
        draw_starting();
      }
      continue;
    }
    if (child && game_menu) {   // our menu over the hosted game, frozen (its last picture behind, dimmed)
      SDL_Event e;
      while (SDL_PollEvent(&e)) {
        if (menu::IsOpen() && menu::HandleEvent(e)) continue;   // (a text entry's typing)
        if (e.type == SDL_EVENT_GAMEPAD_ADDED) SDL_OpenGamepad(e.gdevice.which);
      }
      const uint64_t now = SDL_GetTicksNS();
      SDL_Gamepad* mp = menu_pad ? SDL_GetGamepadFromID(menu_pad) : nullptr;
      int act = menu::Update(menu::ReadNav(mp ? mp : FirstPad(), SDL_GetKeyboardState(nullptr)), now);
      ++game_menu_frames;
      int ow = 0, oh = 0;
      SDL_GetRenderOutputSize(ren, &ow, &oh);
      SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
      SDL_RenderClear(ren);
      if (game_menu_tex) {
        float tw = 0, th = 0;
        SDL_GetTextureSize(game_menu_tex, &tw, &th);
        const float k = std::min(ow / tw, oh / th);
        const SDL_FRect dst{(ow - tw * k) / 2, (oh - th * k) / 2, tw * k, th * k};
        SDL_RenderTexture(ren, game_menu_tex, nullptr, &dst);
        SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 150);   // dimmed: paused
        SDL_RenderFillRect(ren, nullptr);
      }
      if (menu::Shown()) menu::Draw(ren, ow, oh);
      menu::DrawToast(ren, ow, oh, now);
      if (!shot.empty() && game_menu_at >= 0 && game_menu_frames == 60) {   // (tests: the menu, then leave)
        if (SDL_Surface* img = SDL_RenderReadPixels(ren, nullptr)) {
          SDL_SaveBMP(img, shot.c_str());
          SDL_DestroySurface(img);
        }
        const char* how = std::getenv("LAUNCHER_GAME_MENU_ACTION");   // resume / restart (else return)
        act = how && std::strcmp(how, "resume") == 0    ? int(menu::kClose)
              : how && std::strcmp(how, "restart") == 0 ? int(kGameRestart)
                                                        : int(menu::kQuit);
        game_menu_at = -1;   // (once)
      }
      SDL_RenderPresent(ren);
      if (act == menu::kQuit) close_game_menu(2);
      else if (act == kGameRestart) close_game_menu(1);
      else if (act == menu::kClose || !menu::IsOpen()) close_game_menu(0);
      continue;
    }
    if (child) {   // a game is running on top: give it the front, wait for it, then come back
      if (WaitForSingleObject(child, 50) == WAIT_OBJECT_0) {
        DWORD code = 0;
        GetExitCodeProcess(child, &code);
        Note("the game ended (process %lu, exit code %lu)\n", GetProcessId(child), code);
        CloseHandle(child);
        child = nullptr;
        set_hotkey(false);
        game_closing_until = 0;
        back_pressed = g_hotkey = false;   // (nothing carried over to the next game)
        if (game_restart >= 0) {   // (the menu's Restart: again, with the settings as they are now)
          const int i = game_restart;
          game_restart = -1;
          start_program(i, -1);
          continue;
        }
        back_from_game();
        if (!autostart.empty()) running = false;   // (tests: one game, then out)
      } else if (game_closing_until) {   // asked to close (the menu): keep the front; force it after 5 s
        draw_starting();
        if (SDL_GetTicksNS() > game_closing_until) {
          Note("the game didn't close - ended\n");
          TerminateProcess(child, 0);
          game_closing_until = 0;
        }
      } else {
        const Game& hosted = games[std::clamp(starting_i, 0, int(games.size()) - 1)];
        if (hosted.host_menu) {
          set_hotkey(std::strcmp(hosted.id, "grios") == 0);   // (Esc: the Steam game's own)
          const double secs = (SDL_GetTicksNS() - child_started) / 1e9;
          if (g_hotkey || back_pressed || (game_menu_at >= 0 && secs >= game_menu_at && !game_menu_tested)) {
            Note("menu asked for by %s\n",
                         g_hotkey ? "Esc" : back_pressed ? "Back" : "the test");
            game_menu_tested |= game_menu_at >= 0 && secs >= game_menu_at;
            g_hotkey = back_pressed = false;
            open_game_menu(hosted);
            continue;
          }
        }
        const uint64_t t = SDL_GetTicksNS() - child_started;
        if (child_pushed < 2 && t < 20000000000ull && (child_pushed == 0 || t > child_first_push + 1000000000ull)) {
          if (HWND h = lwin::FindProcessWindow(GetProcessId(child))) {
            const BOOL ok = SetForegroundWindow(h);
            Note("game window to the front at %.2f s: %s\n", t / 1e9, ok ? "ok" : "refused");
            if (child_pushed++ == 0) child_first_push = t;
          }
        }
        const uint64_t now = SDL_GetTicksNS();
        if (t < 30000000000ull && now - last_push > 500000000ull && GetForegroundWindow() == me) {
          if (HWND h = lwin::FindProcessWindow(GetProcessId(child))) {
            last_push = now;
            SetForegroundWindow(h);
          }
        }
      }
      SDL_Event e;
      while (SDL_PollEvent(&e)) {
        if (e.type == SDL_EVENT_GAMEPAD_ADDED) SDL_OpenGamepad(e.gdevice.which);
        // Back: our menu - only over a game we host it for (others have their own on Back; a press noted then would
        // open ours at once over the next hosted game).
        if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && e.gbutton.button == SDL_GAMEPAD_BUTTON_BACK && starting_i >= 0 &&
            starting_i < int(games.size()) && games[starting_i].host_menu && !game_closing_until) {
          back_pressed = true;
          menu_pad = e.gbutton.which;
          SDL_Gamepad* gp = SDL_GetGamepadFromID(e.gbutton.which);
          Note("Back on %s (id %u) at %.2f s\n", gp ? SDL_GetGamepadName(gp) : "?", unsigned(e.gbutton.which),
               (SDL_GetTicksNS() - child_started) / 1e9);
        }
      }
      continue;
    }
    if (deck_exe && SDL_GetTicksNS() - deck_check > 1000000000ull) {   // the Deck: is the Steam game still running?
      deck_check = SDL_GetTicksNS();
      if (lwin::LinuxProcessRunning(deck_exe)) {
        deck_seen = true;
        deck_misses = 0;
      } else if (deck_seen && ++deck_misses >= 2) {
        deck_exe = nullptr;
        bg_ok = true;
        message.clear();
        back_from_game();
      } else if (!deck_seen && SDL_GetTicksNS() - deck_start > 90000000000ull) {
        deck_exe = nullptr;
      }
    }
    if (wait_release) {   // (see back_from_game)
      if (any_button_held()) {
        ignore_until = std::max(ignore_until, SDL_GetTicksNS() + 300000000ull);
      } else {
        wait_release = false;
        ignore_until = std::max(ignore_until, SDL_GetTicksNS() + 300000000ull);
      }
    }
    const bool focused = (SDL_GetWindowFlags(win) & SDL_WINDOW_INPUT_FOCUS) != 0;
    const bool pad_ours = !(deck_exe && deck_seen) && (focused || (bg_ok && lwin::UnderWine()));
    // one step per stick push past half way (x: the picker; y: the lists)
    auto stick_step = [](float v, float& was) {
      int d = 0;
      if (v > 0.5f && was <= 0.5f) d = 1;
      if (v < -0.5f && was >= -0.5f) d = -1;
      was = v;
      return d;
    };
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      const bool live = SDL_GetTicksNS() >= ignore_until && (e.type == SDL_EVENT_KEY_DOWN ? focused : pad_ours);
      const bool key = e.type == SDL_EVENT_KEY_DOWN && live, btn = e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && live;
      const SDL_Scancode sc = key ? e.key.scancode : SDL_SCANCODE_UNKNOWN;
      const int b = btn ? e.gbutton.button : -1;
      const bool up = sc == SDL_SCANCODE_UP || b == SDL_GAMEPAD_BUTTON_DPAD_UP;
      const bool down = sc == SDL_SCANCODE_DOWN || b == SDL_GAMEPAD_BUTTON_DPAD_DOWN;
      const bool left = sc == SDL_SCANCODE_LEFT || b == SDL_GAMEPAD_BUTTON_DPAD_LEFT;
      const bool right = sc == SDL_SCANCODE_RIGHT || b == SDL_GAMEPAD_BUTTON_DPAD_RIGHT;
      const bool ok = sc == SDL_SCANCODE_RETURN || sc == SDL_SCANCODE_KP_ENTER || sc == SDL_SCANCODE_SPACE ||
                      b == SDL_GAMEPAD_BUTTON_SOUTH || b == SDL_GAMEPAD_BUTTON_START;
      const bool cancel = sc == SDL_SCANCODE_ESCAPE || sc == SDL_SCANCODE_BACKSPACE || b == SDL_GAMEPAD_BUTTON_EAST;
      int sy = 0;
      if (e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY && live)
        sy = stick_step(e.gaxis.value / 32767.f, stick_y);
      int sx = 0;
      if (e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX && live)
        sx = stick_step(e.gaxis.value / 32767.f, stick_x);

      if (menu::IsOpen() && menu::HandleEvent(e)) continue;   // (a text entry's typing)
      if (e.type == SDL_EVENT_QUIT) running = false;
      else if (e.type == SDL_EVENT_GAMEPAD_ADDED) SDL_OpenGamepad(e.gdevice.which);
      else if (menu::IsOpen()) {   // the menu reads the held state itself (below)
      } else if (more_open) {
        if (up || sy < 0) { more_sel = std::max(0, more_sel - 1); more_msg.clear(); }
        if (down || sy > 0) { more_sel = std::min(int(std::size(kMore)) - 1, more_sel + 1); more_msg.clear(); }
        if (ok) more_link();
        if (cancel || b == SDL_GAMEPAD_BUTTON_BACK) more_open = false;
      } else {
        if (left || sx < 0) move(-1);
        if (right || sx > 0) move(1);
        if (up || sy < 0) cycle_version(-1);
        if (down || sy > 0) cycle_version(1);
        if (ok) request_start(sel);
        if (sc == SDL_SCANCODE_ESCAPE && !e.key.repeat && pending < 0) install_launcher_menu(), menu::Open();
        if (b == SDL_GAMEPAD_BUTTON_BACK && pending < 0) install_launcher_menu(), menu::Open();
        if (b == SDL_GAMEPAD_BUTTON_EAST) running = false;
        if (sc == SDL_SCANCODE_F11) toggle_fullscreen();
        if ((b == SDL_GAMEPAD_BUTTON_NORTH || sc == SDL_SCANCODE_S) && pending < 0) steam_button();
      }
    }

    if (menu::IsOpen()) {
      const menu::Nav nav = pad_ours ? menu::ReadNav(FirstPad(), focused ? SDL_GetKeyboardState(nullptr) : nullptr)
                                     : menu::Nav{};
      switch (const int action = menu::Update(nav, SDL_GetTicksNS())) {
        case menu::kQuit: running = false; break;
        case menu::kToggleFullscreen: toggle_fullscreen(); break;
        case kPickGrrev:
        case kPickGr2018: {
          const char* app = action == kPickGrrev ? "27810" : "906110";
          {
            std::lock_guard<std::mutex> hold(g_pick.lock);
            g_pick.app = app;
            g_pick.done = false;
          }
          static const SDL_DialogFileFilter filter[] = {{"Programs (*.exe)", "exe"}};
          // start where it was, or in a usual place for it
          bool gone = false;
          fs::path at = OwnCopy(app, true, &gone);
          std::error_code ec;
          if (at.empty())
            for (const char* d : {"C:\\Amazon Games\\Library", "C:\\GOG Games", "C:\\Program Files (x86)\\GOG Galaxy\\Games"})
              if (fs::is_directory(d, ec)) { at = fs::path(d) / ""; break; }
          const std::string from = at.empty() ? "" : PathUtf8(at);
          SDL_ShowOpenFileDialog(OnExePicked, nullptr, win, filter, 1, from.empty() ? nullptr : from.c_str(), false);
          break;
        }
        case kSteamGrrev:
        case kSteamGr2018:
          settings::Save(action == kSteamGrrev ? "grrev_exe" : "gr2018_exe", "");
          reload_games();
          menu::Toast(std::string(action == kSteamGrrev ? "Gridrunner Revolution" : "Gridrunner 2018") +
                          " starts in Steam again", SDL_GetTicksNS());
          break;
        default: break;
      }
      if (!menu::IsOpen()) {
        ignore_until = SDL_GetTicksNS() + 150000000ull;
        WriteGrrevSettings();
        WriteGr2018Settings();
      }
    }
    apply_settings();
    {   // a program chosen in the file dialog
      std::string app, path;
      {
        std::lock_guard<std::mutex> hold(g_pick.lock);
        if (g_pick.done) {
          g_pick.done = false;
          app = g_pick.app;
          path = g_pick.path;
        }
      }
      if (const SteamHelper* h = path.empty() ? nullptr : HelperFor(app.c_str())) {
        settings::Save(h->own_key, path);
        reload_games();
        message = std::string(app == "27810" ? "GRIDRUNNER REVOLUTION" : "GRIDRUNNER 2018") + " starts " +
                  PathUtf8(Utf8Path(path).filename()) + " (not Steam)";
        if (_wcsicmp(Utf8Path(path).filename().c_str(), h->exe) != 0)
          message += " - its usual program is " + PathUtf8(fs::path(h->exe));
        Note("own copy chosen for %s: %s\n", app.c_str(), path.c_str());
      }
    }
    if (pending >= 0 && !lview::Warping()) {   // the start warp has played: start the game
      const int i = pending;
      pending = -1;
      const Game& g = games[i];
      if (g.kind == Kind::Versions) start_version(i, *g.versions[std::max(0, pending_version)]);
      else if (g.kind == Kind::Program) start_program(i, pending_version);
      else if (g.kind == Kind::Steam) start_steam(i);
      continue;
    }
    const uint64_t now_ns = SDL_GetTicksNS();
    const double dt = last_frame ? (now_ns - last_frame) / 1e9 : 1.0 / 60;
    last_frame = now_ns;
    lview::Draw(ren, sel, shot.empty() ? dt : 1.0 / 60, message);
    if (more_open) lview::DrawMore(ren, more_sel, shot.empty() ? dt : 1.0 / 60, more_msg);
    {
      int ow = 0, oh = 0;
      SDL_GetRenderOutputSize(ren, &ow, &oh);
      if (menu::Shown()) menu::Draw(ren, ow, oh);
      menu::DrawToast(ren, ow, oh, SDL_GetTicksNS());
    }
    ++frames;
    if (!shot.empty() && frames >= 90) {
      if (SDL_Surface* img = SDL_RenderReadPixels(ren, nullptr)) {
        SDL_SaveBMP(img, shot.c_str());
        SDL_DestroySurface(img);
      }
      running = false;
    }
    SDL_RenderPresent(ren);
  }
  lview::Shutdown();
  lsound::Shutdown();
  SDL_DestroyRenderer(ren);
  SDL_DestroyWindow(win);
  SDL_Quit();
  return 0;
}
