// launcher.cpp - Gridrunner Collection: the game picker (gridrunner.exe = GridrunnerCollection.exe). Built from the
// Tempest Collection's launcher (C:\Tempest2k src/launcher.cpp): the same look, process hand-over and Steam handling.
//
// The series in order of release, one panel each. The 8-bit games (Gridrunner, Matrix, Voidrunner) run in retro8.exe;
// a game with several versions opens its version list on A (the last one played is selected; setting ver_<game>), a
// game with one version starts at once. Each game is its own process: the launcher stays underneath it (fullscreen,
// "Starting ..."), hands it the front when its window appears and takes the front back when it quits. Steam games
// (Gridrunner Revolution; Gridrunner 2018 in Minotaur Arcade Volume 1) start through Steam (A on one not installed
// opens its store page). Super Gridrunner, Gridrunner++ and Gridrunner iOS: coming (PLAN.md phase 3).
//
// userdata\launcher_settings.txt: fullscreen, volumes, motion, hide_missing, ver_<game>.
// Art: art\ next to the program (the play folder), else the repo's art\panels (<id>.png 3:4 cover, <id>_logo.png);
// missing art is drawn as the title. Sounds: sounds\ or art\sounds (<id>_move.wav, <id>_launch.wav); missing = silent.
// Tests: --shot=<file.bmp> saves the 90th frame and exits; --select=N; --versions (the selected game's list open);
// --more=N (the MORE LLAMASOFT list, row N); --menu[=all]; --autostart=<version id> starts it at once (logs the
// focus hand-over). LAUNCHER_DRY_URL=1: print steam:// links instead of opening them.
// Keys: Left / Right choose, Enter / A start (or the version list), F11 fullscreen, Esc / Back settings, B quit.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "launcher_win.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "games8.h"
#include "launcher_sound.h"
#include "launcher_view.h"
#include "menu.h"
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
  std::vector<const games8::Version*> versions;   // Versions: the 8-bit versions (games8.cpp)
};

// The MORE LLAMASOFT list: Jeff's other games on Steam, then the free ones on GitHub.
struct MoreGame {
  const char* key;   // its picture: art\more_<key>.png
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
    {"tempest_collection", "TEMPEST COLLECTION", "TEMPEST, TEMPEST 2000, 3000, TxK AND MORE ON PC", nullptr,
     "https://github.com/jedeyesniv-art/Tempest-Collection"},
    {"llamasoft_atari", "LLAMASOFT ON THE ATARI", "JEFF MINTER'S ATARI ST, FALCON AND JAGUAR GAMES, REMASTERED", nullptr,
     "https://github.com/jedeyesniv-art/Llamasoft-on-the-Atari"},
    {"minotaur_project", "MINOTAUR PROJECT REMASTERED", "JEFF MINTER'S MINOTAUR PROJECT iOS GAMES ON PC", nullptr,
     "https://github.com/jedeyesniv-art/MinotaurProjectRemastered"},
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

std::vector<Game> MakeGames(const fs::path& base) {
  std::vector<Game> g = {
      {"gridrunner", "GRIDRUNNER", "1982 - C64 - VIC-20 - ATARI 8-BIT", "LLAMASOFT", Kind::Versions},
      {"matrix", "MATRIX", "1983 - C64 - VIC-20 - C16 / PLUS/4", "LLAMASOFT", Kind::Versions},
      {"voidrunner", "VOIDRUNNER", "1987 - C16 - C64 - ZX SPECTRUM", "LLAMASOFT", Kind::Versions},
      {"sgr", "SUPER GRIDRUNNER", "1989 - ATARI ST", "LLAMASOFT", Kind::NotYet},
      {"grpp", "GRIDRUNNER++", "2002 - PC", "LLAMASOFT - PC PORT BY FROGACUDA", Kind::NotYet},
      {"grrev", "GRIDRUNNER REVOLUTION", "2010 - PC - STEAM", "LLAMASOFT", Kind::Steam, "27810"},
      {"grios", "GRIDRUNNER iOS", "2012 - iOS", "LLAMASOFT", Kind::NotYet},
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
    } else if (x.kind == Kind::Steam) {
      if (lwin::SteamGameDir(x.target).empty()) {
        x.status = "not installed";
        x.store = true;
        x.help = {std::string("Buy and install it in Steam (A opens its store page)."),
                  "Then come back here: the launcher starts it through Steam."};
      }
    }
  }
  return g;
}

// The version a game's list starts on: the last one played, else the first.
int LastVersion(const Game& g) {
  const std::string want = settings::Str(std::string("ver_") + g.id, "");
  for (int k = 0; k < int(g.versions.size()); ++k)
    if (want == g.versions[k]->id) return k;
  return 0;
}

std::vector<lview::Entry> ViewEntries(const std::vector<Game>& games) {
  std::vector<lview::Entry> out;
  for (const Game& g : games) {
    lview::Entry e;
    e.id = g.id;
    e.title = g.title;
    e.line1 = g.detail;
    e.line2 = g.by;
    e.status = g.status;
    e.help = g.help;
    e.ready = g.status.empty() || g.store;
    if (g.kind == Kind::Promo) e.action = "SEE THE LIST";
    if (g.store) e.action = "OPEN THE STORE PAGE";
    if (g.kind == Kind::Versions && g.status.empty() && g.versions.size() > 1) {
      e.action = "CHOOSE A VERSION";
      e.variant = std::to_string(g.versions.size()) + " VERSIONS";
      if (!settings::Str(std::string("ver_") + g.id, "").empty())
        e.variant += " - LAST PLAYED: " + Machine(*g.versions[LastVersion(g)]);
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
HANDLE StartProgram(const fs::path& exe, const std::wstring& args) {
  AllowSetForegroundWindow(ASFW_ANY);   // we have the foreground, so the game may take it
  STARTUPINFOW si{};
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi{};
  std::wstring cmd = L"\"" + exe.wstring() + L"\" " + args + L" --from-launcher";
  if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, exe.parent_path().c_str(), &si, &pi))
    return nullptr;
  CloseHandle(pi.hThread);
  return pi.hProcess;
}

std::wstring Widen(const std::string& s) { return std::wstring(s.begin(), s.end()); }

}  // namespace

int main(int argc, char** argv) {
  std::string shot, autostart;
  int select_arg = -1, menu_test = 0, more_test = -1;
  bool versions_test = false;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    if (a.rfind("--shot=", 0) == 0) shot = a.substr(7);
    else if (a.rfind("--autostart=", 0) == 0) autostart = a.substr(12);
    else if (a.rfind("--select=", 0) == 0) select_arg = std::atoi(a.c_str() + 9);
    else if (a == "--menu") menu_test = 1;
    else if (a == "--menu=all") menu_test = 2;
    else if (a.rfind("--more=", 0) == 0) more_test = std::atoi(a.c_str() + 7);
    else if (a == "--versions") versions_test = true;
  }
  SetProcessDPIAware();
  if (lwin::UnderWine()) SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
  if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
    std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
    return 1;
  }
  const fs::path base(SDL_GetBasePath());
  const fs::path udir = base / "userdata";
  fs::create_directories(udir);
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
    lview::SetEntries(ViewEntries(games));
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
    lview::SetEntries(ViewEntries(games));
    starting = std::string("STARTING ") + games[i].title + " - " + Machine(v) + "...";
    draw_starting();
    child = StartProgram(base / "retro8.exe", L"--game=" + Widen(v.id));
    if (!child) {
      starting.clear();
      message = "could not start retro8.exe";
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
      if (std::getenv("LAUNCHER_DRY_URL")) std::fprintf(stderr, "launcher: would open %s\n", url.c_str());
      else message = SDL_OpenURL(url.c_str()) ? "opening the Steam store page..." : "could not open Steam";
      return;
    }
    AllowSetForegroundWindow(ASFW_ANY);
    const std::string url = std::string("steam://rungameid/") + g.target;
    if (std::getenv("LAUNCHER_DRY_URL")) {
      std::fprintf(stderr, "launcher: would open %s\n", url.c_str());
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

  // ---- the lists over the picker: MORE LLAMASOFT, a game's versions ----
  bool more_open = false, vers_open = false;
  int more_sel = 0, vers_sel = 0, vers_game = -1;
  std::string more_msg, vers_msg;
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
    if (std::getenv("LAUNCHER_DRY_URL")) std::fprintf(stderr, "launcher: would open %s\n", url.c_str());
    else if (!SDL_OpenURL(url.c_str())) { more_msg = "could not open " + url; return; }
    more_msg = m.app ? "opening the Steam page..." : "opening the project page...";
  };
  auto open_versions = [&](int i) {
    const Game& g = games[i];
    std::vector<lview::MoreItem> rows;
    for (const auto* v : g.versions) {
      const fs::path img = FindImage(*v, base);
      rows.push_back({v->id, Machine(*v),
                      img.empty() ? std::string("GAME FILE MISSING: ") + v->files[0]
                                  : img.filename().string(),
                      "PLAY"});
    }
    lview::SetVersions(rows);
    vers_game = i;
    vers_sel = LastVersion(g);
    vers_msg.clear();
    vers_open = true;
  };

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
  auto request_start = [&](int i) {
    if (pending >= 0) return;
    const Game& g = games[i];
    if (g.kind == Kind::Promo) {
      more_open = true;
      more_msg.clear();
      return;
    }
    if (g.kind == Kind::NotYet || (!g.status.empty() && !g.store)) {
      message = std::string(g.title) + ": " + g.status;
      return;
    }
    if (g.store) { start_steam(i); return; }
    if (g.kind == Kind::Versions && g.versions.size() > 1) { open_versions(i); return; }
    go(i, 0);
  };

  // ---- the settings menu (Back / Esc) ----
  {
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
    p.Header("");
    p.Button("Quit the collection", menu::kQuit, true);
    menu::SetPage("GRIDRUNNER COLLECTION - SETTINGS", std::move(p));
  }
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
  if (menu_test) menu::Open(menu_test == 2);
  if (more_test >= 0) {
    more_open = true;
    more_sel = std::min(more_test, int(std::size(kMore)) - 1);
  }
  if (versions_test && games[sel].kind == Kind::Versions) open_versions(sel);
  if (!autostart.empty()) {
    for (int i = 0; i < int(games.size()); ++i)
      for (const auto* v : games[i].versions)
        if (autostart == v->id) start_version(i, *v);
  }

  HWND me = static_cast<HWND>(
      SDL_GetPointerProperty(SDL_GetWindowProperties(win), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
  uint64_t reclaim_until = 0, reclaim_last = 0, front_since = 0;
  auto reclaim_front = [&] {
    reclaim_until = SDL_GetTicksNS() + 6000000000ull;
    reclaim_last = front_since = 0;
  };
  auto back_from_game = [&] {
    starting.clear();
    reload_games();
    SDL_RaiseWindow(win);
    lwin::ForceForeground(me);
    reclaim_front();
    ignore_until = SDL_GetTicksNS() + 400000000ull;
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
    if (child) {   // a game is running on top: give it the front, wait for it, then come back
      if (WaitForSingleObject(child, 50) == WAIT_OBJECT_0) {
        CloseHandle(child);
        child = nullptr;
        back_from_game();
        if (!autostart.empty()) running = false;   // (tests: one game, then out)
      } else {
        const uint64_t t = SDL_GetTicksNS() - child_started;
        if (child_pushed < 2 && t < 20000000000ull && (child_pushed == 0 || t > child_first_push + 1000000000ull)) {
          if (HWND h = lwin::FindProcessWindow(GetProcessId(child))) {
            const BOOL ok = SetForegroundWindow(h);
            if (!autostart.empty())
              std::fprintf(stderr, "launcher: game window to the front at %.2f s: %s\n", t / 1e9, ok ? "ok" : "refused");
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
      while (SDL_PollEvent(&e))
        if (e.type == SDL_EVENT_GAMEPAD_ADDED) SDL_OpenGamepad(e.gdevice.which);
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
    const bool focused = (SDL_GetWindowFlags(win) & SDL_WINDOW_INPUT_FOCUS) != 0;
    const bool pad_ours = !(deck_exe && deck_seen) && (focused || bg_ok);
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

      if (e.type == SDL_EVENT_QUIT) running = false;
      else if (e.type == SDL_EVENT_GAMEPAD_ADDED) SDL_OpenGamepad(e.gdevice.which);
      else if (menu::IsOpen()) {   // the menu reads the held state itself (below)
      } else if (vers_open) {      // a game's versions: up / down, A plays, B / Back closes
        const int n = int(games[vers_game].versions.size());
        if (up || sy < 0) { vers_sel = std::max(0, vers_sel - 1); vers_msg.clear(); }
        if (down || sy > 0) { vers_sel = std::min(n - 1, vers_sel + 1); vers_msg.clear(); }
        if (ok) {
          if (FindImage(*games[vers_game].versions[vers_sel], base).empty()) {
            vers_msg = std::string("put ") + games[vers_game].versions[vers_sel]->files[0] + " in the game folder";
          } else {
            vers_open = false;
            go(vers_game, vers_sel);
          }
        }
        if (cancel || b == SDL_GAMEPAD_BUTTON_BACK) vers_open = false;
      } else if (more_open) {
        if (up || sy < 0) { more_sel = std::max(0, more_sel - 1); more_msg.clear(); }
        if (down || sy > 0) { more_sel = std::min(int(std::size(kMore)) - 1, more_sel + 1); more_msg.clear(); }
        if (ok) more_link();
        if (cancel || b == SDL_GAMEPAD_BUTTON_BACK) more_open = false;
      } else {
        if (left || sx < 0) move(-1);
        if (right || sx > 0) move(1);
        if (ok) request_start(sel);
        if (sc == SDL_SCANCODE_ESCAPE && !e.key.repeat && pending < 0) menu::Open();
        if (b == SDL_GAMEPAD_BUTTON_BACK && pending < 0) menu::Open();
        if (b == SDL_GAMEPAD_BUTTON_EAST) running = false;
        if (sc == SDL_SCANCODE_F11) toggle_fullscreen();
      }
    }

    if (menu::IsOpen()) {
      const menu::Nav nav = pad_ours ? menu::ReadNav(FirstPad(), focused ? SDL_GetKeyboardState(nullptr) : nullptr)
                                     : menu::Nav{};
      switch (menu::Update(nav, SDL_GetTicksNS())) {
        case menu::kQuit: running = false; break;
        case menu::kToggleFullscreen: toggle_fullscreen(); break;
        default: break;
      }
      if (!menu::IsOpen()) ignore_until = SDL_GetTicksNS() + 150000000ull;
    }
    apply_settings();
    if (pending >= 0 && !lview::Warping()) {   // the start warp has played: start the game
      const int i = pending;
      pending = -1;
      const Game& g = games[i];
      if (g.kind == Kind::Versions) start_version(i, *g.versions[std::max(0, pending_version)]);
      else if (g.kind == Kind::Steam) start_steam(i);
      continue;
    }
    const uint64_t now_ns = SDL_GetTicksNS();
    const double dt = last_frame ? (now_ns - last_frame) / 1e9 : 1.0 / 60;
    last_frame = now_ns;
    lview::Draw(ren, sel, shot.empty() ? dt : 1.0 / 60, message);
    if (more_open) lview::DrawMore(ren, more_sel, shot.empty() ? dt : 1.0 / 60, more_msg);
    if (vers_open) lview::DrawVersions(ren, vers_game, vers_sel, shot.empty() ? dt : 1.0 / 60, vers_msg);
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
