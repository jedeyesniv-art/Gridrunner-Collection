// retro8_main.cpp - the 8-bit Gridrunner games (C64, VIC-20, C16, Atari 8-bit) on PC: an SDL3 front end for the VICE
// (x64sc / xvic / xplus4) and Atari800 libretro cores, one version per run (games8.cpp lists them). Built from the
// Tempest Collection's t81.exe (C:\Tempest2k src/t81_main.cpp).
//
//   retro8.exe --game=<id> [image]        play in a window (image: games8 file in game\ next to the program, or the
//                                         repo root two folders up for build\retro8.exe)
//   --list                                print the versions
//   --headless --frames=N                 run N frames without a window (default 1500)
//   --shot=F:<file.bmp>                   save the core's picture after frame F (repeatable)
//   --press=F:<btn>[:len]                 hold a RetroPad button from frame F (default 6 frames; b fire, up, down, ...)
//   --stick=F:x,y[:len]                   hold the left stick at x, y (-1..1) from frame F (default 60 frames)
//   --dpad=F:dx,dy[:len]                  hold the d-pad (-1 / 0 / 1 each) from frame F (default 1 frame), through the controller
//   --fn=F:fire|start[:len]               hold a pad function from frame F (the real pad's path: remapping, PadKeys)
//   --key=F:<key>[:len]                   hold a key from frame F (f1, space, return, a..z, 0..9; default 6 frames)
//   --opt=key=value                       a core option for this run
//   --set=key=value                       a setting for this run (not saved)
//   --savestate=F:<file> / --loadstate=F:<file>
//   --ramdump=F:<file>                    (headless) the machine's 64K at frame F (cores with a peek: Fuse)
//   --timing=<file.csv>                   frame pacing: headless "frame,emu_us" per frame; in a window per present
//                                         "present,t_us,frames_run,emu_us,present_us,alpha,audio_queued_ms,
//                                         read_to_shown_us,late_margin_us"
//   --picdump=F0:F1:N:<file>              (headless) every frame F0..F1, N pictures through it (as a display at N x the
//                                         frame rate shows them), raw XRGB one after another
//   --glide=F:N:<prefix>                  (headless) after frame F, N pictures through that frame (<prefix>K.bmp):
//                                         the enhanced renderer's in-between moments
//   --enemylog=<file.csv>                 (Voidrunner C64 native) each picture's enemies as drawn (with --picdump=...:nul
//                                         for N pictures a frame): "clock,slot,type,x,y,cx,cy,timer"
//   --framelog=F0:F1:<file.csv>           (headless) per frame: pixels changed, first / last changed row
//   --pcprof=F0:F1:<file.csv>             (native C16, headless) CPU cycles by instruction address over frames F0..F1:
//                                         "pc,irq,cycles", busiest first
//   --passlog=<hex pc>:<file.csv>         (native) each pass of the loop at pc: "frame,cpu_cycles"
//   --poke=F:<hex addr>:<hex value>        (native C64, headless) write a RAM byte before frame F runs (tests)
//   --wav=<file.wav>                  (headless) dump the audio
//   --userdata=<dir>                      save folder (default userdata next to the program)
//   --from-launcher                       started by the launcher ("Return to launcher"; log in userdata\logs)
//   --winsize=WxH, --menu[=all], --winshot=N:<file.bmp>   (tests)
//   --fake-hz=N                           (window, tests) pace as a display of N Hz (vsync off, the present held to
//                                         an N Hz grid): the Deck OLED's 90, 144 ... on this one
// Settings: userdata\retro8_settings.txt. Pad: left stick / d-pad = joystick, A / RT = fire (remappable), Start =
// the game's start key, Back = settings menu (the game pauses). Keyboard: the machine's keyboard (Esc = menu, F11).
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
#include <fstream>
#include <string>
#include <vector>

#include "controls.h"
#include "crt.h"
#include "crt_menu.h"
#include "games8.h"
#include "libretro.h"
#include "lr_host.h"
#include "native/c16lite.h"
#include "native/atarilite.h"
#include "native/gra8_view.h"
#include "native/c64lite.h"
#include "native/gr64_view.h"
#include "native/gr20_view.h"
#include "native/mx_view.h"
#include "native/vr16_view.h"
#include "native/vr64_view.h"
#include "native/vic20lite.h"
#include "menu.h"
#include "pads.h"
#include "runlog.h"
#include "settings.h"
#include "stick.h"
#include "unzip.h"
#include "volume.h"

namespace fs = std::filesystem;

namespace {

const char* kDefaults = R"(# Gridrunner Collection - 8-bit versions (retro8.exe) settings.

# 1 = start fullscreen (F11 toggles and saves it).
fullscreen = 1
# 1 = wait for the display when presenting (no tearing).
vsync = 1
# Picture scaling: sharp (whole pixels where they fit, then smooth) or smooth (bilinear).
picture_filter = sharp
# Fill the screen: zoom (no border, cropped to the game's screen, its shape kept - as big as fits) or off (the picture
# as the machine shows it, with `border`). Never stretched (owner).
fill = zoom
# Border (fill off): full (the machine's whole border), small, none (the game's screen only).
border = small
# Video: ntsc (60 Hz) or pal (50 Hz) machines, on the next start / restart. The games run flat out (their speed is
# the CPU's), so NTSC gives a real 60 Hz picture: C64 ~4% faster than PAL, VIC-20 8% and C16 ~5% slower. (Spectrum:
# always 50 Hz; Matrix C16 and Voidrunner C64 are PAL only - they fail on NTSC machines.)
video = ntsc
# Enhanced mode (the native versions): on = our additions below (smooth look, run-ahead, even pace, the grid stick,
# low input lag, direct ship control, intro skips ...); off = the original game as it was, every one of them off.
enhanced = on
# The native (enhanced) versions' picture: smooth (things glide between cells, drawn at every display refresh) or
# original (the character screen as the machine shows it).
look = smooth
# The native versions' run-ahead (0..5 frames): the picture shows the game that many frames on, as it will be if the
# controls stay as they are - presses show sooner (the game and its sound are untouched).
run_ahead = 3
# ... and for the ship itself (0..run_ahead): the player's own moves guessed less far ahead - fewer steps shown and
# then taken back when the stick changes.
ship_ahead = 1
# Matrix C16 enhanced: its own run-ahead (0..5; the menu's Run-ahead sets this one while it plays) - the game moves so
# much in a frame that deeper guesses show the ship stepping back when the stick changes.
run_ahead_matrix_c16 = 1
# Gridrunner VIC-20 enhanced: the original slows to half speed, lurching, while its laser sweeps (the beam's redraw
# eats the CPU); removed = that redraw takes no time - the same game at an even speed. original = as the VIC-20 did.
laser_slowdown = removed
# Gridrunner VIC-20 enhanced: even = every main-loop pass takes the same time (the game's average), so every step is
# evenly spaced; original = each pass as long as the CPU took (uneven: steps land early and late).
pace = even
# Game speed (even pace), each native version its own: game_speed_<id> = 0.7 .. 1 (1 = the original's; Matrix C64's
# default 0.9). The whole game evenly slower; deaths and level intros at their own speed.
# The native versions' smooth look: the ship in steps (cell to cell, as the original) or smooth (gliding); the other
# things glide either way.
ship_motion = steps
# on = every frame's input (stick, d-pad, fire, the directions given, the ship's cell) to logs\input_<version>.csv
input_log = off
# Gridrunner Atari 8-bit: the game cycles its status line's (and title's) text brightness every frame - steady keeps it
# one colour; cycling = as the original.
text_colour = steady
# Left stick: the dead zone (no movement inside it, 0..1).
stick_inner = 0.24
# Left stick response: speed = (push past the dead zone) ^ curve (1..5) - 1 linear, higher gentler near the centre (a light push
# moves slowly, a nudge one step); a full push is the game's own top speed. (The games see a digital joystick: slow
# speeds are the direction held in short pulses.)
stick_curve = 3
# Grid games (Gridrunner C64 / VIC-20): a light push is precise (a flick = one cell; held, slow steps - curve sets
# how they speed up), a push past stick_fast is the game's top speed in 8 directions, stopping when let go.
stick_fast = 0.8
# Voidrunner C64 enhanced: direct = the stick moves the ship itself (speed by how far it's pushed, up to the game's
# own top speed; drawn where you put it, the game's cell always its nearest), original = the game's own steps.
ship_control = direct
# Voidrunner C64 direct control: the stick's dead zone for the ship (wider than stick_inner: a resting thumb reads a
# little down).
ship_deadzone = 0.35
# ... and its response: speed = (push past the dead zone) ^ curve (1 = proportional).
ship_curve = 1
# Voidrunner C16 enhanced: the background's moving dots run at this share of the game's speed (0.1..1; 1 = as the
# game runs them - once a frame, fast at 60 Hz). Only the dots: the game's pace is its own.
dots_speed = 0.3
# Voidrunner C64 enhanced: on = fire (A) let go outside play skips to the play - the start of a game, each level's
# intro (not deaths, not GAME OVER).
skip_intros = on
# Input lag: low = the controls are read as late as possible before each refresh (the frame run and drawn just in
# time - the wait adjusts itself, backing off if a refresh is ever missed) and one frame in flight on the GPU;
# normal = read straight after the last refresh, two frames in flight (as before).
input_lag = low
)";

const games8::Version* g_ver = nullptr;

// The grid stick's state, around run-ahead (defined with the input code below): the ahead copy steers its frames
// with the same controller, reading the player's cell from the copy.
void CtrlSave();
void CtrlRestore();
uint16_t CtrlAheadButtons();
uint16_t g_buttons = 0;      // all the buttons of this frame (emu::SetButtons)
void ApplyCartFixes();       // (games8::CartFixes, below with the core options)

// The machine behind the window: a libretro core (lr_host) or, for a native version (games8 Version::native), our own
// 6502 running the game's code in a minimal C64 (src/native/c64lite). Everything else - menu, CRT, save states, pad -
// is the same for both.
namespace emu {
// A native machine's own calls that the views don't need: the pass clock and free routine (pace, laser slowdown), the
// main loop's pass count (skips), the sound put back after quiet frames, RAM written (tests' pokes), the pass log.
struct Ops {
  void (*set_pass_clock)(uint16_t pc, int cycles, bool follow, double scale);
  void (*set_free_routine)(uint16_t pc);
  uint32_t (*sync_count)();
  void (*sync_sound)();
  uint8_t* (*ram_w)();   // (nullptr: no pokes)
  uint16_t ram_mask;
  void (*set_pass_log)(uint16_t pc, void (*log)(uint32_t, uint32_t));
  void (*set_pass_exit)(uint16_t pc) = nullptr;   // (c64lite, c16lite)
};
const Ops kOpsC64{c64lite::SetPassClock, c64lite::SetFreeRoutine, c64lite::SyncCount, c64lite::SyncSid,
                  c64lite::RamW, 0xFFFF, c64lite::SetPassLog, c64lite::SetPassExit};
const Ops kOpsVic20{[](uint16_t pc, int cycles, bool, double scale) { vic20lite::SetPassClock(pc, cycles, scale); },
                    vic20lite::SetFreeRoutine, [] { return uint32_t(0); }, [] {}, nullptr, 0,
                    vic20lite::SetPassLog};
const Ops kOpsC16{c16lite::SetPassClock, c16lite::SetFreeRoutine, c16lite::SyncCount, c16lite::SyncSound,
                  c16lite::RamW, 0x3FFF, c16lite::SetPassLog, c16lite::SetPassExit};
const Ops kOpsAtari{atarilite::SetPassClock, atarilite::SetFreeRoutine, atarilite::SyncCount, atarilite::SyncSound,
                    atarilite::RamW, 0xFFFF, atarilite::SetPassLog};
const Ops kOpsPlus4{c16lite::SetPassClock, c16lite::SetFreeRoutine, c16lite::SyncCount, c16lite::SyncSound,
                    c16lite::RamW, 0xFFFF, c16lite::SetPassLog};
// A native machine (src/native): c64lite, vic20lite or c16lite, behind one set of calls.
struct Native {
  void (*set_ntsc)(bool);
  bool (*load)(const std::string& image, std::string* err);
  double (*fps)();
  double aspect;                       // the picture's display aspect
  void (*set_joystick)(uint16_t bits);
  void (*set_keyboard)(bool (*held)(unsigned));
  void (*run_frame)();
  std::vector<int16_t>& (*audio)();
  const lr::Frame& (*last_frame)();
  bool (*save)(std::vector<uint8_t>&);
  bool (*load_state)(const std::vector<uint8_t>&);
  uint8_t (*peek)(uint16_t);
  double (*clock)();
  int pic_w, pic_h;
  SDL_Rect screen;                     // the game's screen in the picture
  // the enhanced renderer (the smooth look): gr64_view / gr20_view
  void (*view_install)();
  void (*view_reset)();
  void (*view_render)(lr::Frame& out, double clock);
  // run-ahead: the machine raw (no sound reset), quiet frames, the renderer's tracks
  void (*snapshot)(std::vector<uint8_t>&);
  void (*restore)(const std::vector<uint8_t>&);
  void (*set_quiet)(bool);
  void (*view_snapshot)(std::vector<uint8_t>&);
  void (*view_restore)(const std::vector<uint8_t>&);
  void (*view_reconcile)(const std::vector<uint8_t>& old_tracks);
  void (*view_ship_from)(const std::vector<uint8_t>* tracks, double frames_back);
  const Ops* ops;
};
const Native kC64{
    c64lite::SetNtsc, [](const std::string& i, std::string* e) { return c64lite::Load(i, 0, e); },
    [] { return c64lite::Time().Fps(); }, 384.0 * 0.936 / 272.0,   // 384 x 272 PAL pixels, each 0.936 wide
    [](uint16_t b) { c64lite::SetJoystick(g_ver->joy_port, b); }, c64lite::SetKeyboard, c64lite::RunFrame,
    c64lite::Audio, c64lite::LastFrame, c64lite::SaveState, c64lite::LoadState, c64lite::Peek, c64lite::Clock,
    c64lite::kPicW, c64lite::kPicH, {c64lite::kScreenX, c64lite::kScreenY, 320, 200},
    gr64view::Install, gr64view::Reset, gr64view::Render, c64lite::Snapshot, c64lite::Restore, c64lite::SetQuiet,
    gr64view::Snapshot, gr64view::Restore, gr64view::Reconcile, gr64view::SetShipFrom, &kOpsC64};
const Native kVic20{
    vic20lite::SetNtsc, vic20lite::Load, [] { return vic20lite::Time().Fps(); }, vic20lite::AspectRatio(),
    vic20lite::SetJoystick, vic20lite::SetKeyboard, vic20lite::RunFrame, vic20lite::Audio, vic20lite::LastFrame,
    vic20lite::SaveState, vic20lite::LoadState, vic20lite::Peek, vic20lite::Clock, vic20lite::kPicW,
    vic20lite::kPicH, {vic20lite::kScreenX, vic20lite::kScreenY, vic20lite::kScreenW, vic20lite::kScreenH},
    gr20view::Install, gr20view::Reset, gr20view::Render, vic20lite::Snapshot, vic20lite::Restore, vic20lite::SetQuiet,
    gr20view::Snapshot, gr20view::Restore, gr20view::Reconcile, gr20view::SetShipFrom, &kOpsVic20};
// (the same machine, Matrix's renderer)
const Native kVic20Matrix{
    vic20lite::SetNtsc, vic20lite::Load, [] { return vic20lite::Time().Fps(); }, vic20lite::AspectRatio(),
    vic20lite::SetJoystick, vic20lite::SetKeyboard, vic20lite::RunFrame, vic20lite::Audio, vic20lite::LastFrame,
    vic20lite::SaveState, vic20lite::LoadState, vic20lite::Peek, vic20lite::Clock, vic20lite::kPicW,
    vic20lite::kPicH, {vic20lite::kScreenX, vic20lite::kScreenY, vic20lite::kScreenW, vic20lite::kScreenH},
    mx20view::Install, mxview::Reset, mxview::Render, vic20lite::Snapshot, vic20lite::Restore, vic20lite::SetQuiet,
    mxview::Snapshot, mxview::Restore, mxview::Reconcile, mxview::SetShipFrom, &kOpsVic20};
const Native kC64Matrix{
    c64lite::SetNtsc, [](const std::string& i, std::string* e) { return c64lite::Load(i, 0, e); },
    [] { return c64lite::Time().Fps(); }, 384.0 * 0.936 / 272.0,
    [](uint16_t b) { c64lite::SetJoystick(g_ver->joy_port, b); }, c64lite::SetKeyboard, c64lite::RunFrame,
    c64lite::Audio, c64lite::LastFrame, c64lite::SaveState, c64lite::LoadState, c64lite::Peek, c64lite::Clock,
    c64lite::kPicW, c64lite::kPicH, {c64lite::kScreenX, c64lite::kScreenY, 320, 200},
    mx64view::Install, mxview::Reset, mxview::Render, c64lite::Snapshot, c64lite::Restore, c64lite::SetQuiet,
    mxview::Snapshot, mxview::Restore, mxview::Reconcile, mxview::SetShipFrom, &kOpsC64};
const Native kC64Voidrunner{
    c64lite::SetNtsc, [](const std::string& i, std::string* e) { return c64lite::Load(i, 0, e); },
    [] { return c64lite::Time().Fps(); }, 384.0 * 0.936 / 272.0,
    [](uint16_t b) { c64lite::SetJoystick(g_ver->joy_port, b); }, c64lite::SetKeyboard, c64lite::RunFrame,
    c64lite::Audio, c64lite::LastFrame, c64lite::SaveState, c64lite::LoadState, c64lite::Peek, c64lite::Clock,
    c64lite::kPicW, c64lite::kPicH, {c64lite::kScreenX, c64lite::kScreenY, 320, 200},
    vr64view::Install, vr64view::Reset, vr64view::Render, c64lite::Snapshot, c64lite::Restore, c64lite::SetQuiet,
    vr64view::Snapshot, vr64view::Restore, vr64view::Reconcile, vr64view::SetShipFrom, &kOpsC64};
const Native kC16Voidrunner{
    c16lite::SetNtsc, c16lite::Load, [] { return c16lite::Time().Fps(); }, 384.0 * 0.936 / 272.0,
    [](uint16_t b) { c16lite::SetJoystick(g_ver->joy_port, b); }, c16lite::SetKeyboard, c16lite::RunFrame,
    c16lite::Audio, c16lite::LastFrame, c16lite::SaveState, c16lite::LoadState, c16lite::Peek, c16lite::Clock,
    c16lite::kPicW, c16lite::kPicH, {c16lite::kScreenX, c16lite::kScreenY, 320, 200},
    vr16view::Install, vr16view::Reset, vr16view::Render, c16lite::Snapshot, c16lite::Restore, c16lite::SetQuiet,
    vr16view::Snapshot, vr16view::Restore, vr16view::Reconcile, vr16view::SetShipFrom, &kOpsC16};
// (a Plus/4: 64K)
const Native kC16Matrix{
    c16lite::SetNtsc, c16lite::Load, [] { return c16lite::Time().Fps(); }, 384.0 * 0.936 / 272.0,
    [](uint16_t b) { c16lite::SetJoystick(g_ver->joy_port, b); }, c16lite::SetKeyboard, c16lite::RunFrame,
    c16lite::Audio, c16lite::LastFrame, c16lite::SaveState, c16lite::LoadState, c16lite::Peek, c16lite::Clock,
    c16lite::kPicW, c16lite::kPicH, {c16lite::kScreenX, c16lite::kScreenY, 320, 200},
    mx16view::Install, mxview::Reset, mxview::Render, c16lite::Snapshot, c16lite::Restore, c16lite::SetQuiet,
    mxview::Snapshot, mxview::Restore, mxview::Reconcile, mxview::SetShipFrom, &kOpsPlus4};
const Native* g_m = nullptr;   // the native machine, else null (a libretro core)
// The Atari 8-bit: atarilite, Gridrunner's renderer.
const Native kA8Gridrunner{
    atarilite::SetNtsc, atarilite::Load, [] { return atarilite::Time().Fps(); }, atarilite::AspectRatio(),
    [](uint16_t b) { atarilite::SetJoystick(g_ver->joy_port, b); }, atarilite::SetKeyboard, atarilite::RunFrame,
    atarilite::Audio, atarilite::LastFrame, atarilite::SaveState, atarilite::LoadState, atarilite::Peek,
    atarilite::Clock, atarilite::kPicW, atarilite::kPicH, {atarilite::kScreenX, 24, 320, 176},
    gra8view::Install, gra8view::Reset, gra8view::Render, atarilite::Snapshot, atarilite::Restore,
    atarilite::SetQuiet, gra8view::Snapshot, gra8view::Restore, gra8view::Reconcile, gra8view::SetShipFrom,
    &kOpsAtari};
bool IsVic20() { return g_m == &kVic20 || g_m == &kVic20Matrix; }
bool g_native = false;
std::string g_native_image;   // (Reset loads it again)
double Fps() { return g_native ? g_m->fps() : lr::Fps(); }
double SampleRate() { return g_native ? 48000.0 : lr::SampleRate(); }
double AspectRatio() { return g_native ? g_m->aspect : lr::AspectRatio(); }
void SetButtons(uint16_t b) {
  g_buttons = b;
  if (g_native) g_m->set_joystick(b); else lr::SetButtons(b);
}
// Enhanced mode (setting enhanced, the menu's ENHANCED section): off = every addition of ours off - the original look
// and pace, the laser's slowdown, no run-ahead, the original ship control, no intro skip, the status line cycling,
// normal input lag, a plain 8-way stick. (The emulated versions: our controls as before.)
bool Enhanced() { return !g_ver || !g_ver->native || settings::Str("enhanced", "on") != "off"; }
bool LowLag() { return Enhanced() && settings::Str("input_lag", "low") != "normal"; }
// Direct ship control (games8::NativePilot, setting ship_control): the stick's speeds this frame (ReadPad), the
// digital directions (d-pad, scripted presses) full speed on top.
bool Piloted() {
  return g_native && (g_m == &kC64Voidrunner || g_m == &kC16Voidrunner) && games8::NativePilot(*g_ver) &&
         Enhanced() && settings::Str("ship_control", "direct") != "original";
}
float g_pilot_sx = 0, g_pilot_sy = 0;
// Skipping to the play (games8::SkipAllowed, setting skip_intros): fire let go while the main loop hasn't run for a
// while fast-forwards - the machine runs on, untouched, controls let go, its sound dropped - until it reaches the
// main loop (kSkipCap frames at most). Quiet frames (no SID: ~0.3 ms each), the SID's registers put back after;
// g_skip_ms of them a display frame (a fast-forward blur, not a stall; 0 = all at once - headless, deterministic).
constexpr int kSkipCap = 4000, kSkipOut = 10;
double g_skip_ms = 12;
int g_out_of_play = 0;      // frames since the main loop last ran
int g_skip_left = 0;        // > 0: skipping
bool g_fire_was = false;
int g_play_lives = -1;      // the lives byte in the last frame of play
bool CanSkip() {
  games8::SkipRule r;
  if (!g_native || !Enhanced() || g_m == &kVic20 || g_m == &kVic20Matrix || settings::Str("skip_intros", "on") == "off" ||
      !games8::Skip(*g_ver, &r))
    return false;
  const int lives = g_m->peek(r.lives);
  if (g_m->peek(r.level_end)) return true;
  return g_m->peek(r.busy) == 0 && lives != r.game_over && !(g_play_lives >= 0 && lives < g_play_lives);
}
// On the title (2026-12-04, owner: "an A press will start the loading animations rather than skipping them outright.
// Then another A press will skip them"): a press that starts the game only starts it - the intro plays - and the next
// press skips it. The title: from boot / a reset until the game first plays, and after a GAME OVER (the lives digit
// at its game-over value out of play: back to the title). (The digit at the boot title is no use: "5" on the C64,
// "0" on the C16.)
bool g_at_title = true;
bool g_press_from_title = false;   // this press began on the title
void WatchSkip() {   // once a frame, before it runs: fire let go outside play starts a skip
  const bool fire = g_buttons >> lr::B & 1;
  games8::SkipRule r;
  if (g_native && g_out_of_play > 0 && g_ver && games8::Skip(*g_ver, &r) && g_m->peek(r.lives) == r.game_over)
    g_at_title = true;
  if (fire && !g_fire_was) g_press_from_title = g_at_title;
  if (g_fire_was && !fire && !g_skip_left && g_out_of_play >= kSkipOut && !g_press_from_title && CanSkip()) {
    std::fprintf(stderr, "skip: fast-forward to the play (out of play %d frames)\n", g_out_of_play);
    g_skip_left = kSkipCap;
  }
  if (g_fire_was && !fire && g_press_from_title) {
    g_press_from_title = false;
    g_at_title = false;   // (the game has started: a press from here on skips its intro)
  }
  g_fire_was = fire;
}
void SetPilot() {
  if (g_m != &kC64Voidrunner && g_m != &kC16Voidrunner) return;
  const bool on = Piloted();
  const uint16_t b = g_buttons;
  auto bit = [&](int k) { return (b >> k & 1) ? 1.f : 0.f; };
  const float vx = std::clamp(g_pilot_sx + bit(lr::RIGHT) - bit(lr::LEFT), -1.f, 1.f);
  const float vy = std::clamp(g_pilot_sy + bit(lr::DOWN) - bit(lr::UP), -1.f, 1.f);
  if (g_m == &kC16Voidrunner) vr16view::SetPilot(on, on ? vx : 0, on ? vy : 0);
  else vr64view::SetPilot(on, on ? vx : 0, on ? vy : 0);
}
// The stick for the picture about to be drawn, and the lead (frames past the moment drawn): see vr16view::SetLive.
void SetLive(bool on, float vx, float vy, double lead) {
  if (g_m == &kC16Voidrunner) vr16view::SetLive(on && Piloted(), vx, vy, lead);
  else if (g_m == &kC64Voidrunner) vr64view::SetLive(on && Piloted(), vx, vy, lead);
}
// The lead for a display of refresh_hz (0: unknown - none): the refreshes between two frames show the moments the
// next frame's stick reading would have steered.
double LiveLead(double refresh_hz) { return refresh_hz > 0 ? std::max(0.0, 1.0 - Fps() / refresh_hz) : 0.0; }
// Run-ahead (native versions, setting run_ahead 0..5 frames): after the real frames, a copy of the machine runs that
// many more with the controls as they are now (no sound), and the picture is that copy's - what the game will show
// if the controls stay as they are, so a press shows up that much sooner (the smooth look's glide trails a step: this
// takes it back). The real machine is put back as it was, so the game, its sound, save states and memory reads are the
// real ones; the ahead copy is swapped in only to draw.
bool g_ahead_due = false;                         // real frames ran since the copy was made
bool g_have_ahead = false;
bool g_have_prev_ahead = false;   // g_ahead_view holds the last prediction's tracks
std::vector<uint8_t> g_real, g_real_view, g_ahead, g_ahead_view;
// The ship's own run-ahead (setting ship_ahead, 0..run_ahead; owner: 1): its tracks after that many ahead frames -
// the player's own moves guessed less far, so fewer steps shown and taken back (the rest still run_ahead).
std::vector<uint8_t> g_ship_view;
int g_ship_n = 0, g_ahead_n = 0;
// The run-ahead setting for this version: its own (games8::OwnRunAhead), else the shared run_ahead.
const char* RunAheadKey(int* def) {
  const char* key = "run_ahead";
  *def = 3;
  if (g_ver) games8::OwnRunAhead(*g_ver, &key, def);
  return key;
}
// Game speed (Enhanced, the even pace; per version, games8::NativeSpeed's default - owner 2026-12-04: Matrix C64 at
// 90%, "the enemies are hard to keep up with"): the pass clock's share stretched by 1 / speed - the whole game slower,
// evenly (out of the main loop - deaths, level intros - real time, as before).
std::string GameSpeedKey() { return std::string("game_speed_") + (g_ver ? g_ver->id : ""); }
double GameSpeed() {
  if (!g_ver || !Enhanced()) return 1.0;
  return std::clamp(settings::Num(GameSpeedKey().c_str(), games8::NativeSpeed(*g_ver)), 0.5, 1.0);
}
int AheadFrames() {
  if (!g_native || !Enhanced()) return 0;
  int def = 3;
  const char* key = RunAheadKey(&def);
  return int(std::clamp(settings::Num(key, double(def)), 0.0, 5.0));
}
// Background dots speed (setting dots_speed, Voidrunner C16): the IRQ's call to the dot effects (games8::
// NativeSlowable) keeps its step on a share of the frames - frame F when floor((F + 1) x share) > floor(F x share),
// F the machine's own frame count (so run-ahead's replays and loaded states decide alike); on the others it runs and
// what it wrote is put back (c16lite::SetUndoCall - its time spent as ever: the game's pace is its own).
double g_slow_share = 1.0;
void SlowFrameHook() {
  const double f = std::floor(c16lite::Clock() + 0.5);
  const bool keep = g_slow_share >= 1.0 || std::floor((f + 1) * g_slow_share) > std::floor(f * g_slow_share);
  c16lite::SetUndoFrame(!keep);
}

void RunFrame() {
  ApplyCartFixes();
  if (g_native) {   // (the settings may change in the menu)
    games8::SlowRule slow{};
    if (games8::NativeSlowable(*g_ver, &slow)) {
      static bool set = false;
      if (!set) c16lite::SetUndoCall(slow.call, slow.ret, slow.ranges, slow.n), set = true;
      g_slow_share = Enhanced() ? std::clamp(settings::Num("dots_speed", 0.3), 0.1, 1.0) : 1.0;
      c16lite::SetFrameHook(SlowFrameHook);
    }
    uint16_t pc = 0;
    int cycles = 0;
    bool follow = false;
    uint16_t exit = 0;
    const bool even = Enhanced() && settings::Str("pace", "even") != "original" &&
                      games8::NativePassClock(*g_ver, &pc, &cycles, &follow, &exit);
    // (the even pace always keeps the laser's redraw free: a pass that long would leave the clock)
    const uint16_t free_pc = !even && (!Enhanced() || settings::Str("laser_slowdown", "removed") == "original")
                                 ? 0 : games8::NativeFreeRoutine(*g_ver);
    g_m->ops->set_pass_clock(even ? pc : 0, cycles, follow, 1.0 / GameSpeed());
    if (g_m->ops->set_pass_exit) g_m->ops->set_pass_exit(even ? exit : 0);
    g_m->ops->set_free_routine(free_pc);
  }
  if (g_native) {
    SetPilot();
    WatchSkip();
    const uint32_t passes = g_m->ops->sync_count();
    g_m->run_frame();
    g_ahead_due = true;
    bool played = g_m->ops->sync_count() != passes;
    if (g_skip_left > 0 && !played) {   // fast-forward (the frame above ran as usual)
      const uint64_t t0 = SDL_GetTicksNS();
      g_m->set_joystick(0);
      g_m->set_quiet(true);
      for (; g_skip_left > 0 && !played; --g_skip_left) {
        const uint32_t before = g_m->ops->sync_count();
        g_m->run_frame();
        played = g_m->ops->sync_count() != before;
        if (g_skip_ms > 0 && double(SDL_GetTicksNS() - t0) / 1e6 >= g_skip_ms) break;
      }
      g_m->set_quiet(false);
      g_m->ops->sync_sound();
      g_m->set_joystick(g_buttons);
      if (played) g_m->view_reset();   // (no glides from where things were before the jump)
      if (played) std::fprintf(stderr, "skip: in play (%d frames skipped)\n", kSkipCap - g_skip_left);
    }
    if (played) g_skip_left = 0, g_at_title = false;
    g_out_of_play = played ? 0 : g_out_of_play + 1;
    games8::SkipRule r;
    if (played && games8::Skip(*g_ver, &r)) g_play_lives = g_m->peek(r.lives);
  } else {
    lr::RunFrame();
  }
}
void MakeAhead() {
  g_ahead_due = false;
  const int n = AheadFrames();
  g_have_ahead = n > 0;
  if (!g_have_ahead) { g_have_prev_ahead = false; return; }
  g_m->snapshot(g_real);
  g_m->view_snapshot(g_real_view);
  g_m->set_quiet(true);
  g_ahead_n = n;
  // (a piloted ship is drawn from the real frames: it answers the stick at once, a guess would only be taken back)
  g_ship_n = Piloted() ? 0 : std::clamp(int(settings::Num("ship_ahead", 1)), 0, n);
  if (g_ship_n == 0) g_ship_view = g_real_view;
  CtrlSave();
  for (int k = 0; k < n; ++k) {
    g_m->set_joystick(CtrlAheadButtons());
    g_m->run_frame();
    if (k + 1 == g_ship_n) g_m->view_snapshot(g_ship_view);
  }
  CtrlRestore();
  g_m->set_quiet(false);
  g_m->snapshot(g_ahead);
  // the prediction may have changed (the controls did): ease from the last one instead of jumping
  if (g_have_prev_ahead) g_m->view_reconcile(g_ahead_view);
  g_m->view_snapshot(g_ahead_view);
  g_have_prev_ahead = true;
  g_m->restore(g_real);
  g_m->view_restore(g_real_view);
}
std::vector<int16_t>& Audio() { return g_native ? g_m->audio() : lr::Audio(); }
const lr::Frame& LastFrame() { return g_native ? g_m->last_frame() : lr::LastFrame(); }
bool SaveState(std::vector<uint8_t>& o) { return g_native ? g_m->save(o) : lr::SaveState(o); }
bool LoadState(const std::vector<uint8_t>& i) {
  if (!g_native) return lr::LoadState(i);
  g_ahead_due = true;
  g_skip_left = 0;
  g_play_lives = -1;
  g_at_title = false;   // (a state is mostly of play; one of the title: its first press skips, as before)
  g_press_from_title = false;
  g_m->view_reset();
  g_have_prev_ahead = false;
  return g_m->load_state(i);
}
void Reset() {
  std::string err;
  if (g_native) {
    g_skip_left = 0;
    g_play_lives = -1;
    g_at_title = true;
    g_press_from_title = false;
    g_m->view_reset();
    g_have_prev_ahead = false;
    g_m->load(g_native_image, &err);
    g_ahead_due = true;
  } else {
    lr::Reset();
  }
}
// The picture to show `alpha` (0..1) of the way through the last frame run: native with the smooth look, the
// enhanced renderer's (gr64_view / gr20_view); else the frame as it ended.
bool Smooth() { return g_native && Enhanced() && settings::Str("look", "smooth") != "original"; }
const lr::Frame& Picture(double alpha) {
  if (g_native) {   // (the menu may change it)
    const bool steps = settings::Str("ship_motion", "steps") != "smooth";
    gr64view::SetShipSteps(steps);
    gr20view::SetShipSteps(steps);
    mxview::SetShipSteps(steps);
    gra8view::SetShipSteps(steps);
    atarilite::SetSteadyText(!Enhanced() || settings::Str("text_colour", "steady") == "cycling" ? -1 : 0x0C);
  }
  if (g_native && g_ahead_due) MakeAhead();
  if (!g_native || !g_have_ahead) {
    if (!Smooth()) return LastFrame();
    static lr::Frame view;
    g_m->view_render(view, g_m->clock() - 1.0 + std::clamp(alpha, 0.0, 1.0));
    return view;
  }
  // the ahead copy's picture: its last frame as it ended, or the smooth look drawn from it
  static lr::Frame ahead;
  g_m->restore(g_ahead);
  g_m->view_restore(g_ahead_view);
  if (g_ship_n < g_ahead_n) g_m->view_ship_from(&g_ship_view, double(g_ahead_n - g_ship_n));
  if (Smooth()) g_m->view_render(ahead, g_m->clock() - 1.0 + std::clamp(alpha, 0.0, 1.0));
  else ahead = LastFrame();
  g_m->view_ship_from(nullptr, 0);
  g_m->restore(g_real);
  g_m->view_restore(g_real_view);
  return ahead;
}
void Unload() { if (!g_native) lr::Unload(); }
using PeekFn = unsigned char (*)(unsigned short);
PeekFn FusePeek() { return reinterpret_cast<PeekFn>(lr::CoreProc("llama_fuse_peek")); }
// the game's memory: native, Fuse's peek (our patch), else the core's system RAM (VICE: the 64K, xvic the low 32K)
bool CanPeek() {
  size_t n = 0;
  return g_native || FusePeek() != nullptr || (lr::SystemRam(&n) && n >= 0x2000);   // (xvic: 32K)
}
uint8_t Peek(uint16_t a) {
  if (g_native) return g_m->peek(a);
  static PeekFn f = FusePeek();
  if (f) return f(a);
  size_t n = 0;
  uint8_t* ram = lr::SystemRam(&n);
  return ram && a < n ? ram[a] : 0;
}
}  // namespace emu

// --- input ---------------------------------------------------------------------------------------------------------

enum Fn { kNone, kFire, kStartKey, kFnCount };

void InstallControls() {
  //                                             a      b      x      y      lb     rb     lt     rt     start      ls     rs
  const int defaults[controls::kButtonCount] = {kFire, kFire, kFire, kNone, kNone, kFire, kNone, kFire, kStartKey, kNone, kNone};
  controls::Setup({{"fire", "Fire"}, {"start", "Start key (F1 / F2 / Space)"}}, defaults);
}

// Scripted presses / keys (tests).
struct Timed { int frame; int what; int len; };
std::vector<Timed> g_presses, g_keys, g_fns;   // what: lr::Btn / RETROK id / controls function (--fn: the pad's path)
int g_frame_now = 0;

unsigned RetroKByName(const std::string& n) {
  if (n.size() == 1 && ((n[0] >= 'a' && n[0] <= 'z') || (n[0] >= '0' && n[0] <= '9'))) return unsigned(n[0]);
  if (n.size() >= 2 && n[0] == 'f') { const int k = std::atoi(n.c_str() + 1); if (k >= 1 && k <= 12) return RETROK_F1 + k - 1; }
  if (n == "space") return RETROK_SPACE;
  if (n == "return") return RETROK_RETURN;
  if (n == "escape") return RETROK_ESCAPE;
  if (n == "lshift") return RETROK_LSHIFT;
  if (n == " ") return RETROK_SPACE;
  return 0;
}

// The game's start key: the C64 / C16 Llamasoft games start on F1 or fire; the Atari on START (F2 in Atari800);
// held while the pad's Start function is.
bool g_start_held = false;
unsigned StartKey() {
  if (!g_ver) return RETROK_F1;
  if (g_ver->system == games8::System::Spectrum) return RETROK_SPACE;
  return g_ver->system == games8::System::Atari8 ? RETROK_F2 : RETROK_F1;
}

// retro key -> SDL scancode for the keyboard pass-through.
SDL_Scancode ScancodeOf(unsigned k) {
  if (k >= RETROK_F1 && k <= RETROK_F12) return SDL_Scancode(SDL_SCANCODE_F1 + (k - RETROK_F1));
  switch (k) {
    case RETROK_UP: return SDL_SCANCODE_UP;
    case RETROK_DOWN: return SDL_SCANCODE_DOWN;
    case RETROK_LEFT: return SDL_SCANCODE_LEFT;
    case RETROK_RIGHT: return SDL_SCANCODE_RIGHT;
    case RETROK_LSHIFT: return SDL_SCANCODE_LSHIFT;
    case RETROK_RSHIFT: return SDL_SCANCODE_RSHIFT;
    case RETROK_LCTRL: return SDL_SCANCODE_LCTRL;
    case RETROK_RCTRL: return SDL_SCANCODE_RCTRL;
    case RETROK_LALT: return SDL_SCANCODE_LALT;
    case RETROK_BACKSPACE: return SDL_SCANCODE_BACKSPACE;
    case RETROK_TAB: return SDL_SCANCODE_TAB;
    case RETROK_HOME: return SDL_SCANCODE_HOME;
    case RETROK_DELETE: return SDL_SCANCODE_DELETE;
    case RETROK_ESCAPE: return SDL_SCANCODE_UNKNOWN;   // Esc opens our menu
    default: break;
  }
  if (k < 128) return SDL_GetScancodeFromKey(SDL_Keycode(k), nullptr);
  return SDL_SCANCODE_UNKNOWN;
}

bool g_window_keys = false;   // the real keyboard counts (not headless, menu closed)
bool KeyHeld(unsigned k) {
  for (auto& t : g_keys)
    if (t.what == int(k) && g_frame_now >= t.frame && g_frame_now < t.frame + t.len) return true;
  if (g_start_held && k == StartKey()) return true;
  if (!g_window_keys) return false;
  const SDL_Scancode sc = ScancodeOf(k);
  if (sc == SDL_SCANCODE_UNKNOWN) return false;
  return SDL_GetKeyboardState(nullptr)[sc];
}

// The stick on a digital joystick (stick.h): the response curve, then each axis held in pulses for its share of the
// time - a light push moves slowly, a nudge one step, a full push holds the direction. Once a frame (ReadPad).
struct ScriptedStick { int frame, len; float x, y; };
std::vector<ScriptedStick> g_sticks;   // --stick (tests)
struct ScriptedDpad { int frame, len, dx, dy; };
std::vector<ScriptedDpad> g_dpads;     // --dpad (tests: the pad's d-pad, through the controller)
// Grid games (games8::PlayerPos known): stick::GridStick - light push precise (a flick = a cell), hard push fast
// 8-way, the d-pad's press a cell. Its input and last output are kept for run-ahead.
stick::GridStick g_grid, g_grid_saved;
struct GridInput { float x = 0, y = 0; int pad_dx = 0, pad_dy = 0; } g_grid_in;
uint16_t g_grid_out = 0;     // the directions it gave this frame
bool UseGrid() {
  uint16_t ax = 0, ay = 0;
  return emu::Enhanced() && games8::PlayerPos(*g_ver, &ax, &ay) && emu::CanPeek();
}
uint16_t GridDirections() {
  uint16_t ax = 0, ay = 0;
  games8::PlayerPos(*g_ver, &ax, &ay);
  stick::GridStick::Config c;
  c.deadzone = float(std::clamp(settings::Num("stick_inner", 0.24), 0.02, 0.6));
  c.fast = float(std::clamp(settings::Num("stick_fast", 0.8), double(c.deadzone) + 0.05, 0.98));
  c.power = float(std::clamp(settings::Num("stick_curve", 3.0), 1.0, 5.0));
  int dx = 0, dy = 0;
  g_grid.Update(c, g_grid_in.x, g_grid_in.y, g_grid_in.pad_dx, g_grid_in.pad_dy, emu::Peek(ax), emu::Peek(ay), &dx, &dy);
  uint16_t b = 0;
  if (dx) b |= 1u << (dx < 0 ? lr::LEFT : lr::RIGHT);
  if (dy) b |= 1u << (dy < 0 ? lr::UP : lr::DOWN);
  return b;
}
// games8::TapScreen (a name entry): a push or d-pad press is a 1-frame tap - one letter / one place - along its
// main axis only; held, it taps again after kTapDelay frames, then every kTapRepeat (past the game's 8-frame letter
// scroll, so no tap falls inside it and is lost). Plain data, kept for run-ahead with the grid stick.
struct Tapper {
  int dx = 0, dy = 0, wait = 0;
  uint16_t Update(float x, float y, int pad_dx, int pad_dy, float deadzone) {
    int nx = pad_dx, ny = pad_dy;
    if (!nx && !ny && x * x + y * y > deadzone * deadzone) {
      if (std::fabs(x) >= std::fabs(y)) nx = x < 0 ? -1 : 1;
      else ny = y < 0 ? -1 : 1;
    }
    if (nx && ny) ny = 0;   // (the d-pad's diagonal: across)
    bool tap = false;
    if (nx != dx || ny != dy) {
      dx = nx, dy = ny;
      tap = nx || ny;
      wait = kTapDelay;
    } else if ((nx || ny) && --wait <= 0) {
      tap = true;
      wait = kTapRepeat;
    }
    uint16_t b = 0;
    if (tap && dx) b |= 1u << (dx < 0 ? lr::LEFT : lr::RIGHT);
    if (tap && dy) b |= 1u << (dy < 0 ? lr::UP : lr::DOWN);
    return b;
  }
  static constexpr int kTapDelay = 20, kTapRepeat = 10;
};
Tapper g_tap, g_tap_saved;
bool UseTaps() { return emu::CanPeek() && games8::TapScreen(*g_ver, emu::Peek); }
uint16_t TapDirections() {
  const float dz = float(std::clamp(settings::Num("stick_inner", 0.24), 0.02, 0.6));
  return g_tap.Update(g_grid_in.x, g_grid_in.y, g_grid_in.pad_dx, g_grid_in.pad_dy, dz);
}
void CtrlSave() { g_grid_saved = g_grid; g_tap_saved = g_tap; }
void CtrlRestore() { g_grid = g_grid_saved; g_tap = g_tap_saved; }
uint16_t CtrlAheadButtons() {
  if (!UseGrid()) return g_buttons;
  return uint16_t((g_buttons & ~g_grid_out) | (UseTaps() ? TapDirections() : GridDirections()));
}

uint16_t StickDirections(float x, float y) {
  static stick::Pulse px, py;
  stick::Curve c;
  c.deadzone = float(std::clamp(settings::Num("stick_inner", 0.24), 0.02, 0.6));
  c.power = float(std::clamp(settings::Num("stick_curve", 3.0), 1.0, 5.0));
  float sx = 0, sy = 0;
  stick::Speeds(x, y, c, &sx, &sy);
  const int len = games8::StickPulse(*g_ver);
  int cap = len;
  // where the player's position is known: a pulse lasts until the game has moved on that axis (one pulse = one step)
  uint16_t ax = 0, ay = 0;
  static int start_x = -1, start_y = -1;
  if (games8::PlayerPos(*g_ver, &ax, &ay) && emu::CanPeek()) {
    const int nx = emu::Peek(ax), ny = emu::Peek(ay);
    if (px.Active() && start_x >= 0 && nx != start_x) px.Moved();
    if (py.Active() && start_y >= 0 && ny != start_y) py.Moved();
    if (!px.Active()) start_x = nx;
    if (!py.Active()) start_y = ny;
    cap = 2 * len;   // (the game's step ends it sooner)
  }
  uint16_t b = 0;
  if (const int d = px.Held(sx, len, cap)) b |= 1u << (d < 0 ? lr::LEFT : lr::RIGHT);
  if (const int d = py.Held(sy, len, cap)) b |= 1u << (d < 0 ? lr::UP : lr::DOWN);
  return b;
}

// Enhanced mode off: the stick as a plain 8-way joystick - past the dead zone, the direction it points (45-degree
// sectors), held as long as it's pushed.
uint16_t PlainDirections(float x, float y) {
  const float dz = float(std::clamp(settings::Num("stick_inner", 0.24), 0.02, 0.6));
  const float r = std::sqrt(x * x + y * y);
  if (r <= dz) return 0;
  constexpr float kSin22 = 0.3827f;
  uint16_t b = 0;
  if (x / r > kSin22) b |= 1u << lr::RIGHT;
  if (x / r < -kSin22) b |= 1u << lr::LEFT;
  if (y / r > kSin22) b |= 1u << lr::DOWN;
  if (y / r < -kSin22) b |= 1u << lr::UP;
  return b;
}

// games8 PadKeys: a press of fire / Start types the keys of the first state the game's memory is in (once: not
// while earlier keys are still being typed).
void PadKeys() {
  if (!emu::CanPeek()) return;
  auto peek = emu::Peek;
  for (const auto& t : g_keys)
    if (t.frame + t.len > g_frame_now) return;
  for (const auto& pk : g_ver->pad_keys)
    if (peek(pk.addr) == pk.value) {
      std::fprintf(stderr, "pad keys at frame %d: $%04X = %02X -> \"%s\"\n", g_frame_now, pk.addr, pk.value, pk.keys);
      for (int k = 0; pk.keys[k]; ++k)
        g_keys.push_back({g_frame_now + 1 + k * pk.gap, int(RetroKByName(std::string(1, pk.keys[k]))), 6});
      return;
    }
}

uint16_t Scripted(int f);
// Direct ship control: the stick's speeds (its curve, ship_curve).
void PilotSpeeds(float x, float y, float* sx, float* sy) {
  stick::Curve c;
  // (Voidrunner C64: its own, wider - owner, 2026-12-03: the ship "continued down by itself". A thumb resting on the
  // stick, or the stick settling back slowly after a push down, read +0.17..0.30 down - 190 frames of a 37 s session
  // against ~10-25 for each other way - just past stick_inner: the ship crept down, then finished the row at top
  // speed when it dipped under. 0.35 = the dead zone the other games' sticks use. The C16: stick_inner, as approved.)
  const bool c64 = emu::g_m == &emu::kC64Voidrunner;
  c.deadzone = float(std::clamp(c64 ? settings::Num("ship_deadzone", 0.35) : settings::Num("stick_inner", 0.24), 0.02, 0.6));
  c.power = float(std::clamp(settings::Num("ship_curve", 1.0), 1.0, 5.0));
  stick::Speeds(x, y, c, sx, sy);
}
// Direct ship control: a stick let go springs back to centre over 1-5 frames, reading on the way (1.0 -> 0.5 ->
// 0.25 ...) - the ship went on through them as through a gentler push, most of a cell, up to 2 (owner, 2026-12-03:
// wants "complete, perfect control"). A push that falls by kDrop or more in a frame (from kDropFrom up) is a
// let go: the stick counts as centred at once, until it rises again (kRise over its lowest since) or is held steady
// (within kSteady, kSteadyFrames frames: a lighter push meant). Once a frame (ReadPad: replays the same).
struct ReleaseCatch { float last = 0, low = 0; bool on = false; int steady = 0; };
ReleaseCatch g_release;
constexpr float kDrop = 0.2f, kDropFrom = 0.4f, kRise = 0.05f, kSteady = 0.03f;
constexpr int kSteadyFrames = 2;
bool CatchRelease(float m) {
  ReleaseCatch& r = g_release;
  if (!r.on) {
    if (r.last >= kDropFrom && r.last - m >= kDrop) r.on = true, r.low = m, r.steady = 0;
  } else if (m > r.low + kRise) {
    r.on = false;
  } else {
    r.steady = std::fabs(m - r.last) < kSteady ? r.steady + 1 : 0;
    r.low = std::min(r.low, m);
    if (r.steady >= kSteadyFrames) r.on = false;
  }
  r.last = m;
  return r.on;
}
// ... the pilot's shares as the pad (or the script) has them now - stick and d-pad, as emu::SetPilot adds them - for
// the picture about to be drawn (emu::SetLive).
void LivePilot(SDL_Gamepad* pad, float* vx, float* vy) {
  float x = 0, y = 0;
  int dx = 0, dy = 0;
  if (pad) {
    x = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX) / 32767.f;
    y = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY) / 32767.f;
    dy = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_UP) ? -1 : SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_DOWN) ? 1 : 0;
    dx = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_LEFT) ? -1 : SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT) ? 1 : 0;
  }
  for (const auto& s : g_sticks)
    if (g_frame_now >= s.frame && g_frame_now < s.frame + s.len) x = s.x, y = s.y;
  for (const auto& d : g_dpads)
    if (g_frame_now >= d.frame && g_frame_now < d.frame + d.len) dx = d.dx, dy = d.dy;
  // (springing back, as the last frame found it: centred - unless it has risen again since)
  if (emu::g_m == &emu::kC64Voidrunner && g_release.on && std::hypot(x, y) <= g_release.low + kRise) x = y = 0;
  float sx = 0, sy = 0;
  PilotSpeeds(x, y, &sx, &sy);
  // (scripted presses: the frame's buttons)
  const uint16_t b = Scripted(g_frame_now);
  auto bit = [&](int k) { return (b >> k & 1) ? 1.f : 0.f; };
  *vx = std::clamp(sx + float(dx) + bit(lr::RIGHT) - bit(lr::LEFT), -1.f, 1.f);
  *vy = std::clamp(sy + float(dy) + bit(lr::DOWN) - bit(lr::UP), -1.f, 1.f);
}

// Setting input_log = on: every game frame's input, one CSV line, to <userdata>\logs\input_<id>.csv - for chasing
// moves nobody made (owner, 2026-12-02: the ship stepping on its own after a move). frame, ms, the stick (x, y: + =
// right / down), the d-pad, fire, the directions given (U D L R), the player's cell (games8::PlayerPos) as the frame
// starts.
FILE* g_input_log = nullptr;
// --replay=<input log>: a log's stick, d-pad and fire fed back in, frame by frame (tests: a session again, headless).
struct ReplayRow { float x = 0, y = 0; int dx = 0, dy = 0; bool fire = false; };
std::vector<ReplayRow> g_replay;
bool LoadReplay(const std::string& path) {
  FILE* f = std::fopen(path.c_str(), "r");
  if (!f) return false;
  char line[256];
  std::fgets(line, sizeof line, f);   // (the header)
  while (std::fgets(line, sizeof line, f)) {
    int frame = 0, dx = 0, dy = 0, fire = 0;
    unsigned long long ms = 0;
    float x = 0, y = 0;
    if (std::sscanf(line, "%d,%llu,%f,%f,%d,%d,%d", &frame, &ms, &x, &y, &dx, &dy, &fire) != 7 || frame < 0) continue;
    if (size_t(frame) >= g_replay.size()) g_replay.resize(size_t(frame) + 1);
    g_replay[size_t(frame)] = {x, y, dx, dy, fire != 0};
  }
  std::fclose(f);
  return true;
}
void LogInput(float sx, float sy, int pdx, int pdy, uint16_t b) {
  if (!g_input_log) return;
  int px = -1, py = -1;
  uint16_t ax = 0, ay = 0;
  if (games8::PlayerPos(*g_ver, &ax, &ay) && emu::CanPeek()) px = emu::Peek(ax), py = emu::Peek(ay);
  std::fprintf(g_input_log, "%d,%llu,%.3f,%.3f,%d,%d,%d,%s%s%s%s,%d,%d\n", g_frame_now,
               (unsigned long long)(SDL_GetTicksNS() / 1000000), sx, sy, pdx, pdy, (b >> lr::B) & 1,
               (b >> lr::UP & 1) ? "U" : "", (b >> lr::DOWN & 1) ? "D" : "", (b >> lr::LEFT & 1) ? "L" : "",
               (b >> lr::RIGHT & 1) ? "R" : "", px, py);
  if (g_frame_now % 60 == 0) std::fflush(g_input_log);
}

// The Amiga disk's startup-sequence without the crackers' intro (Super Gridrunner's Oracle disk: "type s/oracool",
// "intro", "s-gridrunner"): the intro jumps into Kickstart 1.3's ROM and crashes on PUAE's AROS (an illegal
// instruction, then a reset - over and over). A copy of the unpacked .adf next to it with that line made a comment
// ("intro" -> ";ntro", the same length; the OFS data block's checksum made good again); the zip is untouched.
// Returns the copy, or `adf` if there's no such line.
std::string AmigaWithoutIntro(const std::string& adf) {
  std::ifstream in(adf, std::ios::binary);
  std::vector<uint8_t> d((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  if (d.size() != 901120) return adf;
  auto be = [&](size_t at) { return uint32_t(d[at]) << 24 | d[at + 1] << 16 | d[at + 2] << 8 | d[at + 3]; };
  static const char kLine[] = "\nintro\n";
  for (size_t blk = 2; blk < 1760; ++blk) {
    const size_t b = blk * 512;
    if (be(b) != 8) continue;   // OFS data block (T_DATA): its data from byte 24, size at 12
    const size_t n = std::min<size_t>(be(b + 12), 488);
    for (size_t i = 0; i + 7 <= n; ++i) {
      if (std::memcmp(&d[b + 24 + i], kLine, 7) != 0) continue;
      d[b + 24 + i + 1] = ';';
      d[b + 20] = d[b + 21] = d[b + 22] = d[b + 23] = 0;
      uint32_t sum = 0;
      for (size_t k = 0; k < 512; k += 4) sum += be(b + k);
      const uint32_t c = 0u - sum;
      d[b + 20] = uint8_t(c >> 24), d[b + 21] = uint8_t(c >> 16), d[b + 22] = uint8_t(c >> 8), d[b + 23] = uint8_t(c);
      const fs::path out = fs::path(adf).parent_path() / (fs::path(adf).stem().string() + " (no intro).adf");
      std::ofstream o(out, std::ios::binary);
      o.write(reinterpret_cast<const char*>(d.data()), std::streamsize(d.size()));
      return o ? out.string() : adf;
    }
  }
  return adf;
}

// The Amiga (PUAE): its game is mouse-driven, as the ST's - the left stick moves the mouse (Super Gridrunner ST's
// tuning, sgr gridrunner.cpp: 6.5 pixels a frame at full push, curve 2, dead zone 0.15; the d-pad 1 a frame),
// fire = the left button, Start = the right. No RetroPad buttons (0).
uint16_t AmigaMouse(SDL_Gamepad* pad) {
  const uint32_t pad_held = controls::Held(pad);
  auto fn_held = [&](int f) {
    if (controls::FnHeld(pad_held, f)) return true;
    for (auto& t : g_fns)
      if (t.what == f && g_frame_now >= t.frame && g_frame_now < t.frame + t.len) return true;
    return false;
  };
  float x = 0, y = 0;
  if (pad) {
    x = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX) / 32767.f;
    y = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY) / 32767.f;
  }
  for (const auto& s : g_sticks)
    if (g_frame_now >= s.frame && g_frame_now < s.frame + s.len) x = s.x, y = s.y;
  int dx = 0, dy = 0;
  if (pad) {
    dy = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_UP) ? -1 : SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_DOWN) ? 1 : 0;
    dx = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_LEFT) ? -1 : SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT) ? 1 : 0;
  }
  for (const auto& d : g_dpads)
    if (g_frame_now >= d.frame && g_frame_now < d.frame + d.len) dx = d.dx, dy = d.dy;
  static float acc_x = 0, acc_y = 0;
  const float mag = std::hypot(x, y);
  constexpr float kSpeed = 6.5f, kCurve = 2.f, kDead = 0.15f;
  if (mag > kDead) {
    const float t = std::min(1.f, (mag - kDead) / (1.f - kDead));
    const float v = kSpeed * std::pow(t, kCurve) / mag;
    acc_x += x * v, acc_y += y * v;
  }
  acc_x += float(dx), acc_y += float(dy);
  const int mx = int(acc_x), my = int(acc_y);
  acc_x -= float(mx), acc_y -= float(my);
  lr::SetMouse(mx, my);
  lr::SetMouseButtons(fn_held(kFire), fn_held(kStartKey));
  return 0;
}

uint16_t ReadPad(SDL_Gamepad* pad, const bool* keys) {
  uint16_t b = 0;
  if (g_ver->system == games8::System::Amiga) return AmigaMouse(pad);
  const uint32_t pad_held = controls::Held(pad);
  auto fn_held = [&](int f) {
    if (controls::FnHeld(pad_held, f)) return true;
    for (auto& t : g_fns)
      if (t.what == f && g_frame_now >= t.frame && g_frame_now < t.frame + t.len) return true;
    return false;
  };
  // fire: RetroPad B (VICE, Atari800); A on Fuse (its B is "up")
  const bool fire_a = g_ver->system == games8::System::Spectrum;
  if (fn_held(kFire)) b |= 1u << (fire_a ? lr::A : lr::B);
  const bool start = fn_held(kStartKey);
  if (!g_ver->pad_keys.empty()) {
    // typed on the button's release: Voidrunner ZX ignores keys at GAME OVER while fire is still held
    static bool was = false;
    const bool now = start || fn_held(kFire);
    if (was && !now) PadKeys();
    was = now;
  } else {
    g_start_held = start;
  }
  float stick_x = 0, stick_y = 0;
  if (pad) {
    stick_x = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX) / 32767.f;
    stick_y = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY) / 32767.f;
  }
  for (const auto& s : g_sticks)
    if (g_frame_now >= s.frame && g_frame_now < s.frame + s.len) stick_x = s.x, stick_y = s.y;
  int pad_dx = 0, pad_dy = 0;
  if (pad) {
    pad_dy = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_UP) ? -1 : SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_DOWN) ? 1 : 0;
    pad_dx = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_LEFT) ? -1 : SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT) ? 1 : 0;
  }
  for (const auto& d : g_dpads)
    if (g_frame_now >= d.frame && g_frame_now < d.frame + d.len) pad_dx = d.dx, pad_dy = d.dy;
  if (g_frame_now >= 0 && size_t(g_frame_now) < g_replay.size()) {
    const ReplayRow& r = g_replay[size_t(g_frame_now)];
    stick_x = r.x, stick_y = r.y, pad_dx = r.dx, pad_dy = r.dy;
    if (r.fire) b |= 1u << (fire_a ? lr::A : lr::B);
  }
  if (emu::Piloted()) {   // the stick's speeds to the pilot (emu::SetPilot); the d-pad as directions
    // (the C64 only for now: the owner is happy with the C16 as it is)
    const bool released = emu::g_m == &emu::kC64Voidrunner && CatchRelease(std::hypot(stick_x, stick_y));
    PilotSpeeds(released ? 0.f : stick_x, released ? 0.f : stick_y, &emu::g_pilot_sx, &emu::g_pilot_sy);
    g_grid_out = 0;
    if (pad_dy) b |= 1u << (pad_dy < 0 ? lr::UP : lr::DOWN);
    if (pad_dx) b |= 1u << (pad_dx < 0 ? lr::LEFT : lr::RIGHT);
  } else if (UseGrid()) {
    g_grid_in = {stick_x, stick_y, pad_dx, pad_dy};
    g_grid_out = UseTaps() ? TapDirections() : GridDirections();
    b |= g_grid_out;
  } else {
    g_grid_out = 0;
    b |= emu::Enhanced() ? StickDirections(stick_x, stick_y) : PlainDirections(stick_x, stick_y);
    if (pad_dy) b |= 1u << (pad_dy < 0 ? lr::UP : lr::DOWN);
    if (pad_dx) b |= 1u << (pad_dx < 0 ? lr::LEFT : lr::RIGHT);
  }
  LogInput(stick_x, stick_y, pad_dx, pad_dy, b);
  (void)keys;   // the keyboard goes to the machine itself (KeyHeld)
  return b;
}

uint16_t Scripted(int f) {
  uint16_t b = 0;
  for (auto& p : g_presses)
    if (f >= p.frame && f < p.frame + p.len) b |= uint16_t(1u << p.what);
  return b;
}

int BtnByName(const std::string& n) {
  static const char* names[] = {"b", "y", "select", "start", "up", "down", "left", "right",
                                "a", "x", "l", "r", "l2", "r2", "l3", "r3"};
  for (int i = 0; i < 16; ++i)
    if (n == names[i]) return i;
  return -1;
}

// --- files ---------------------------------------------------------------------------------------------------------

bool WriteBmp(const std::string& path, const lr::Frame& f) {
  if (f.width == 0) return false;
  std::ofstream o(path, std::ios::binary);
  if (!o) return false;
  uint32_t w = f.width, h = f.height, size = 54 + w * h * 4;
  uint8_t hdr[54] = {'B', 'M'};
  auto put32 = [&](int at, uint32_t v) { std::memcpy(hdr + at, &v, 4); };
  put32(2, size); put32(10, 54); put32(14, 40); put32(18, w); put32(22, uint32_t(-int32_t(h)));
  hdr[26] = 1; hdr[28] = 32;
  o.write(reinterpret_cast<char*>(hdr), 54);
  o.write(reinterpret_cast<const char*>(f.pixels.data()), std::streamsize(w) * h * 4);
  return true;
}

bool WriteWav(const std::string& path, const std::vector<int16_t>& s, uint32_t rate) {
  std::ofstream o(path, std::ios::binary);
  if (!o) return false;
  uint32_t data = uint32_t(s.size() * 2), v;
  uint16_t v16;
  o.write("RIFF", 4); v = 36 + data; o.write((char*)&v, 4); o.write("WAVEfmt ", 8);
  v = 16; o.write((char*)&v, 4); v16 = 1; o.write((char*)&v16, 2); v16 = 2; o.write((char*)&v16, 2);
  o.write((char*)&rate, 4); v = rate * 4; o.write((char*)&v, 4); v16 = 4; o.write((char*)&v16, 2);
  v16 = 16; o.write((char*)&v16, 2); o.write("data", 4); o.write((char*)&data, 4);
  o.write(reinterpret_cast<const char*>(s.data()), data);
  return true;
}

std::string FindImage(const std::string& given) {
  if (!given.empty()) return given;
  const fs::path base(SDL_GetBasePath());
  for (const char* file : g_ver->files)
    for (const fs::path& d : {base / "game", base, base.parent_path().parent_path()})
      if (fs::exists(d / file)) return (d / file).string();
  return {};
}

// A program file wrapped in a T64 tape image (one entry), so VICE loads it through the KERNAL (games8 Version::tape).
// Same layout as tools/prg_to_t64.py.
bool WriteT64(const fs::path& prg, const fs::path& out) {
  std::ifstream f(prg, std::ios::binary);
  const std::vector<uint8_t> d((std::istreambuf_iterator<char>(f)), {});
  if (d.size() < 3) return false;
  const uint32_t start = d[0] | d[1] << 8, len = uint32_t(d.size() - 2);
  std::vector<uint8_t> t(96, 0);
  std::memcpy(t.data(), "C64S tape image file", 20);
  auto put16 = [&](size_t at, uint32_t v) { t[at] = uint8_t(v); t[at + 1] = uint8_t(v >> 8); };
  put16(32, 0x0101);
  put16(34, 1);
  put16(36, 1);
  std::memcpy(&t[40], "GRIDRUNNER COLLECTION   ", 24);
  t[64] = 1;      // a normal tape file
  t[65] = 0x82;   // PRG
  put16(66, start);
  put16(68, start + len);
  put16(72, 96);
  std::string name = fs::path(prg).stem().string();
  for (int i = 0; i < 16; ++i)
    t[80 + i] = uint8_t(i < int(name.size()) ? std::toupper(static_cast<unsigned char>(name[i])) : ' ');
  t.insert(t.end(), d.begin() + 2, d.end());
  std::ofstream o(out, std::ios::binary);
  o.write(reinterpret_cast<const char*>(t.data()), std::streamsize(t.size()));
  return bool(o);
}

fs::path StatePath(const fs::path& dir) {
  return dir / "states" /
         (std::string(g_ver->id) + "_slot" + std::to_string(int(settings::Num("state_slot", 1))) + ".state");
}

std::string SlotInfo(const fs::path& dir) {
  std::error_code ec;
  auto p = StatePath(dir);
  std::string slot = "slot " + std::to_string(int(settings::Num("state_slot", 1)));
  if (!fs::exists(p, ec)) return slot + ": empty";
  auto t = std::chrono::clock_cast<std::chrono::system_clock>(fs::last_write_time(p, ec));
  std::time_t tt = std::chrono::system_clock::to_time_t(t);
  char buf[64];
  std::strftime(buf, sizeof buf, "%d %b %H:%M", std::localtime(&tt));
  return slot + ": " + buf;
}

bool SaveStateFile(const fs::path& path) {
  std::vector<uint8_t> st;
  if (!emu::SaveState(st)) return false;
  std::error_code ec;
  fs::create_directories(path.parent_path(), ec);
  std::ofstream o(path, std::ios::binary);
  o.write(reinterpret_cast<const char*>(st.data()), std::streamsize(st.size()));
  return bool(o);
}

bool LoadStateFile(const fs::path& path) {
  // (VICE mid-autostart: xvic hangs, x64sc's game freezes. Not caught here: xvic also hangs loading a state saved
  // later in its run - CLAUDE.md "KNOWN BUG".)
  if (!emu::g_native && lr::Starting()) {
    std::fprintf(stderr, "loadstate: the game is still starting\n");
    return false;
  }
  std::ifstream f(path, std::ios::binary);
  std::vector<uint8_t> st((std::istreambuf_iterator<char>(f)), {});
  if (!emu::LoadState(st)) return false;
  ApplyCartFixes();   // (a state from the other video standard may carry the other bytes)
  return true;
}

// --- core options --------------------------------------------------------------------------------------------------

// Setting fill: zoom / off. Zoom takes the core's picture without its border.
std::string FillSetting() { return settings::Str("fill", "zoom"); }
std::string BorderSetting() { return FillSetting() == "off" ? settings::Str("border", "small") : "none"; }

// The game's screen inside the picture when filling (the core's borderless picture is that already, but for the
// Atari, whose 336 x 240 has the overscan round the 320 x 192 playfield, and our native C64's 384 x 272 with its
// border round 320 x 200).
SDL_Rect FillBox(const lr::Frame& f) {
  SDL_Rect r{0, 0, int(f.width), int(f.height)};
  if (FillSetting() == "off") return r;
  games8::Box b;
  if (games8::FillBox(*g_ver, int(f.width), int(f.height), &b)) return {b.x, b.y, b.w, b.h};
  // (no box, or the picture isn't the borderless one yet - the core takes the border option a frame later)
  if (emu::g_native && int(f.width) == emu::g_m->pic_w && int(f.height) == emu::g_m->pic_h) return emu::g_m->screen;
  if (g_ver->system == games8::System::Atari8 && f.width == 336 && f.height == 240) return {8, 24, 320, 192};
  return r;
}

// Setting video: NTSC machines (60 Hz, the default) or PAL (50 Hz). Not the Spectrum: Fuse has no 60 Hz one.
bool UseNtsc() {
  return g_ver->system != games8::System::Spectrum && !g_ver->pal_only &&
         settings::Str("video", "ntsc") != "pal";
}

// games8::CartFixes: the running cartridge's bytes for the video standard (after a load, a restart, a loaded state).
// Every frame (cheap, and VICE may re-attach the cartridge from its file a moment after a restart or a model change).
void ApplyCartFixes() {
  if (emu::g_native) return;
  static const auto fixes = games8::CartFixes(*g_ver);
  static bool given_up = false;
  if (fixes.empty() || given_up) return;
  using PokeFn = unsigned char (*)(unsigned short, unsigned char);
  static PokeFn poke = reinterpret_cast<PokeFn>(lr::CoreProc("llama_vic20_cart_poke"));
  if (!poke) {
    given_up = true; std::fprintf(stderr, "cart fixes: the core has no llama_vic20_cart_poke (rebuild the cores)\n"); return; }
  const bool ntsc = UseNtsc();
  for (const auto& f : fixes) {
    const uint8_t old = poke(f.addr, ntsc ? f.ntsc : f.pal);
    if (old == 0) return;   // no cartridge attached (yet - VICE re-attaching it): nothing was written
    if (old != f.ntsc && old != f.pal) {   // not the cartridge we know: put it back
      poke(f.addr, old);
      given_up = true;
      std::fprintf(stderr, "cart fixes: $%04X is $%02X, not this cartridge - left alone\n", f.addr, old);
      return;
    }
  }
}

void SetCoreOptions() {
  using games8::System;
  if (g_ver->system == System::Spectrum) {
    lr::SetOption("fuse_auto_load", "enabled");
    lr::SetOption("fuse_fast_load", "enabled");
    lr::SetOption("fuse_load_sound", "disabled");
    lr::SetOption("fuse_display_joystick_type", "disabled");
    const std::string border = BorderSetting();
    lr::SetOption("fuse_size_border", border == "full" ? "full" : border == "none" ? "none" : "small");
    // the joystick on port 1 (setting zx_joystick, the menu), the keyboard on port 3 (Fuse's default)
    const std::string j = settings::Str("zx_joystick", "kempston");
    const unsigned joy = RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_JOYPAD, j == "cursor" ? 0 : j == "sinclair1" ? 2 : j == "sinclair2" ? 3 : 1);
    lr::SetPortDevices({joy, RETRO_DEVICE_NONE, RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_KEYBOARD, 0)});
  } else if (g_ver->system == System::Atari8) {
    lr::SetOption("atari800_resolution", "336x240");
  } else if (g_ver->system == System::Amiga) {
    // PUAE: our pad drives the Amiga mouse (ReadPad: lr::SetMouse / SetMouseButtons), so its own stick-mouse and
    // RetroPad hotkeys are off; the low-res picture (320 wide), its borders kept (fill / zoom crops)
    lr::SetOption("puae_analogmouse", "disabled");
    lr::SetOption("puae_physicalmouse", "enabled");
    lr::SetOption("puae_video_resolution", "lores");
    lr::SetOption("puae_crop", "disabled");
    lr::SetOption("puae_floppy_speed", "100");   // (the real drive's speed: a reference)
    lr::SetOption("puae_statusbar", "bottom_minimal");
    lr::SetPortDevices({RETRO_DEVICE_JOYPAD, RETRO_DEVICE_JOYPAD});
  } else {
    lr::SetOption("vice_autostart", "enabled");
    lr::SetOption("vice_autoloadwarp", "enabled");        // fast tape / disk loading (silent while it warps)
    lr::SetOption("vice_drive_true_emulation", "disabled");
    lr::SetOption("vice_read_vicerc", "disabled");
    lr::SetOption("vice_gfx_colors", "24bit");
    lr::SetOption("vice_aspect_ratio", "pal");   // the PAL pixel shape whichever video standard (owner: same shape for all)
    // our pad: B = fire, the rest of VICE's own pad / key hotkeys off (the menu, statusbar and keyboard are ours)
    for (const char* k : {"vice_mapper_select", "vice_mapper_start", "vice_mapper_a", "vice_mapper_x", "vice_mapper_y",
                          "vice_mapper_l", "vice_mapper_r", "vice_mapper_l2", "vice_mapper_r2", "vice_mapper_l3",
                          "vice_mapper_r3", "vice_mapper_vkbd", "vice_mapper_statusbar", "vice_mapper_reset",
                          "vice_mapper_joyport_switch", "vice_mapper_warp_mode", "vice_mapper_aspect_ratio_toggle",
                          "vice_mapper_crop_toggle", "vice_mapper_datasette_toggle_hotkey"})
      lr::SetOption(k, "---");
    lr::SetOption("vice_retropad_options", "disabled");
    const std::string border = BorderSetting();
    lr::SetOption("vice_crop", border == "full" ? "disabled" : border == "none" ? games8::FillBorder(*g_ver, UseNtsc())
                                                                               : "small");
  }
  // the machine's video standard (setting video): the versions name a PAL model, NTSC swaps it
  const bool ntsc = UseNtsc();
  for (auto& [k, v] : g_ver->options) {
    std::string val = v;
    const std::string key = k;
    if (ntsc && (key == "vice_c64_model" || key == "vice_vic20_model" || key == "vice_plus4_model" ||
                 key == "atari800_ntscpal"))
      if (const auto at = val.find("PAL"); at != std::string::npos) val.replace(at, 3, "NTSC");
    lr::SetOption(k, val);
  }
}

// --- menu ----------------------------------------------------------------------------------------------------------

enum Action { kReset = menu::kGameAction };

void InstallMenu(bool from_launcher) {
  menu::SetAccent(90 / 255.f, 1.f, 120 / 255.f);
  menu::Page p;
  p.Button("Resume", menu::kClose, true);
  p.Header("GAME");
  p.Choice("Volume", "volume", {"0", "0.25", "0.5", "0.75", "1", "1.25", "1.5"},
           {"Off", "25%", "50%", "75%", "100%", "125%", "150%"})->def_value = "1";
  p.Button("Restart the game", kReset, true);
  p.Choice("Save slot", "state_slot", {"1", "2", "3", "4", "5"}, {"1", "2", "3", "4", "5"});
  p.Button("  Save state", menu::kSaveState)->slot_info = true;
  p.Button("  Load state", menu::kLoadState, true)->slot_info = true;
  p.Header("CONTROLS");
  p.Choice("Controller", "controller", {"auto"}, {"Any (last used)"})->refresh = pads::FillChoice;
  p.Number("Stick dead zone", "stick_inner", 0.02, 0.5, 0.02, "%.2f", 0.24);
  p.Number("Stick curve (1 = linear)", "stick_curve", 1.0, 5.0, 0.25, "%.2f", 3.0);
  uint16_t pos_x = 0, pos_y = 0;
  const bool grid = games8::PlayerPos(*g_ver, &pos_x, &pos_y);
  if (!g_ver->native) {   // (the emulated versions: our controls, no Enhanced section)
    if (grid) p.Number("Stick fast zone (push past it)", "stick_fast", 0.5, 0.95, 0.05, "%.2f", 0.8);
    p.Choice("Input lag", "input_lag", {"low", "normal"}, {"Low (controls read just in time)", "Normal"});
  }
  p.Binds();
  // Everything ours on top of the original game, under one switch (emu::Enhanced): off = the game as it was.
  if (g_ver->native) {
    p.Header("ENHANCED");
    p.Choice("Enhanced mode", "enhanced", {"on", "off"}, {"On", "Off (the original, as it was)"});
    if (grid) p.Number("Stick fast zone (push past it)", "stick_fast", 0.5, 0.95, 0.05, "%.2f", 0.8);
    if (games8::NativePilot(*g_ver)) {
      p.Choice("Ship control", "ship_control", {"direct", "original"}, {"Direct (the stick moves it)", "Original steps"});
      if (g_ver->id == std::string("voidrunner_c64_native"))
        p.Number("Ship dead zone", "ship_deadzone", 0.1, 0.6, 0.05, "%.2f", 0.35);
      p.Number("Ship speed curve (1 = proportional)", "ship_curve", 1.0, 4.0, 0.25, "%.2f", 1.0);
      p.Choice("Skip intros (A)", "skip_intros", {"on", "off"}, {"On (fire skips to the play)", "Off"});
    }
    games8::SlowRule slow{};
    if (games8::NativeSlowable(*g_ver, &slow))
      p.Number("Background dots speed", "dots_speed", 0.1, 1.0, 0.1, "%.1f", 0.3);
    p.Choice("Input lag", "input_lag", {"low", "normal"}, {"Low (controls read just in time)", "Normal"});
    p.Choice("Look", "look", {"smooth", "original"}, {"Smooth motion", "Original"});
    p.Choice("Ship motion (smooth look)", "ship_motion", {"steps", "smooth"}, {"Steps", "Smooth"});
    int def = 3;
    const char* key = emu::RunAheadKey(&def);   // (a version's own, else the shared one)
    p.Number("Run-ahead (frames)", key, 0.0, 5.0, 1.0, "%.0f", double(def));
    if (std::string(key) == "run_ahead") p.Number("Run-ahead for the ship", "ship_ahead", 0.0, 5.0, 1.0, "%.0f", 1.0);
    uint16_t pc = 0;
    int cycles = 0;
    if (games8::NativePassClock(*g_ver, &pc, &cycles)) {
      p.Choice("Pace", "pace", {"even", "original"}, {"Even (every step evenly spaced)", "Original (the CPU's)"});
      char def[16];
      std::snprintf(def, sizeof def, "%g", games8::NativeSpeed(*g_ver));
      p.Choice("Game speed (even pace)", emu::GameSpeedKey(), {"1", "0.95", "0.9", "0.85", "0.8", "0.75", "0.7"},
               {"100% (the original's)", "95%", "90%", "85%", "80%", "75%", "70%"})->def_value = def;
    }
    if (games8::NativeFreeRoutine(*g_ver))
      p.Choice("Laser slowdown (original pace)", "laser_slowdown", {"removed", "original"},
               {"Removed (even speed)", "Original"});
    if (g_ver->system == games8::System::Atari8)
      p.Choice("Status line colour", "text_colour", {"steady", "cycling"}, {"Steady", "Cycling (original)"});
  }
  p.Header("PICTURE");
  p.Button("Fullscreen", menu::kToggleFullscreen);
  p.Choice("Scaling", "picture_filter", {"sharp", "smooth"}, {"Sharp pixels", "Smooth (bilinear)"});
  if (g_ver->system == games8::System::Spectrum)
    p.Choice("Spectrum joystick (on restart)", "zx_joystick", {"kempston", "cursor", "sinclair1", "sinclair2"},
             {"Kempston", "Cursor", "Sinclair 1", "Sinclair 2"});
  if (g_ver->system != games8::System::Spectrum && !g_ver->pal_only)
    p.Choice("Video (on restart)", "video", {"ntsc", "pal"}, {"NTSC 60 Hz", "PAL 50 Hz"});
  p.Choice("Fill the screen", "fill", {"zoom", "off"}, {"Zoom", "Off (border)"});
  if (g_ver->system != games8::System::Atari8)
    p.Choice("Border (fill off)", "border", {"small", "full", "none"}, {"Small", "Full", "None"});
  crt_menu::Add(p, 2, 1);   // CRT+ by default
  p.Header("");
  p.Button(from_launcher ? "Return to launcher" : "Quit", menu::kQuit, true);
  std::string title = g_ver->name;
  for (char& c : title) c = char(std::toupper(static_cast<unsigned char>(c)));
  menu::SetPage(title + " - SETTINGS", std::move(p));
}

}  // namespace

int main(int argc, char** argv) {
  std::string image, wav, userdata, winshot_file, game_id;
  bool headless = false, from_launcher = false;
  int frames = -1, menu_test = 0, winshot_at = -1, win_w = 0, win_h = 0;
  double fake_hz = 0;   // --fake-hz (tests)
  struct Shot { int frame; std::string path; };
  int glide_frame = -1, glide_n = 0;
  int pdump0 = -1, pdump1 = -1, pdump_n = 0;   // --picdump
  std::string pdump_file;
  std::string timing_file;
  std::vector<std::string> timing_rows;
  std::string glide_prefix;
  std::vector<Shot> shots, savestates, loadstates, ramdumps;
  // --passlog=<hex pc>:<file.csv>  (native VIC-20) every pass of the loop at pc: frame, CPU cycles
  static FILE* passlog = nullptr;
  struct Poke { int frame; uint16_t addr; uint8_t value; };
  std::vector<Poke> pokes;
  uint16_t passlog_pc = 0;
  int pcprof0 = -1, pcprof1 = -1;
  std::string pcprof_file;
  static std::vector<uint64_t> pcprof;
  // --trace=F0:F1:<addr,addr,...>:<file.csv>  (headless) those bytes every frame from F0 to F1 (hex addresses)
  int trace0 = -1, trace1 = -1;
  std::vector<uint16_t> trace_addrs;
  std::string trace_file;
  // --framelog=F0:F1:<file.csv>  (headless) per frame: changed pixels vs the frame before, first / last changed row,
  // new pictures from the core - the game's real update rate (and tearing: changes in a band of rows)
  int flog0 = -1, flog1 = -1;
  std::string flog_file;
  std::vector<std::pair<std::string, std::string>> opts, sets;
  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    auto val = [&](const char* p) { return a.substr(std::strlen(p)); };
    auto frame_file = [&](const char* p) {
      const std::string v = val(p);
      return Shot{std::atoi(v.substr(0, v.find(':')).c_str()), v.substr(v.find(':') + 1)};
    };
    auto timed = [&](const char* p, bool key, Timed* out) {
      const std::string v = val(p);
      const auto c1 = v.find(':'), c2 = v.find(':', c1 + 1);
      const std::string n = v.substr(c1 + 1, c2 == std::string::npos ? std::string::npos : c2 - c1 - 1);
      const int what = key ? int(RetroKByName(n)) : BtnByName(n);
      *out = {std::atoi(v.substr(0, c1).c_str()), what, c2 == std::string::npos ? 6 : std::atoi(v.substr(c2 + 1).c_str())};
      return key ? what > 0 : what >= 0;
    };
    auto kv = [&](const char* p, std::vector<std::pair<std::string, std::string>>& to) {
      const std::string v = val(p);
      const size_t eq = v.find('=');
      if (eq != std::string::npos) to.push_back({v.substr(0, eq), v.substr(eq + 1)});
    };
    Timed t{};
    if (a == "--headless") headless = true;
    else if (a == "--list") {
      for (auto& v : games8::All()) std::printf("%-18s %s  [%s]\n", v.id, v.name, v.files[0]);
      return 0;
    } else if (a == "--from-launcher") from_launcher = true;
    else if (a == "--menu" || a == "--menu=all") menu_test = a == "--menu" ? 1 : 2;
    else if (a.rfind("--game=", 0) == 0) game_id = val("--game=");
    else if (a.rfind("--frames=", 0) == 0) frames = std::atoi(val("--frames=").c_str());
    else if (a.rfind("--wav=", 0) == 0) wav = val("--wav=");
    else if (a.rfind("--replay=", 0) == 0) { if (!LoadReplay(val("--replay="))) std::fprintf(stderr, "replay: can't read it\n"); }
    else if (a.rfind("--userdata=", 0) == 0) userdata = val("--userdata=");
    else if (a.rfind("--fake-hz=", 0) == 0) fake_hz = std::atof(val("--fake-hz=").c_str());
    else if (a.rfind("--winsize=", 0) == 0) std::sscanf(val("--winsize=").c_str(), "%dx%d", &win_w, &win_h);
    else if (a.rfind("--winshot=", 0) == 0) { auto s = frame_file("--winshot="); winshot_at = s.frame; winshot_file = s.path; }
    else if (a.rfind("--shot=", 0) == 0) shots.push_back(frame_file("--shot="));
    else if (a.rfind("--timing=", 0) == 0) timing_file = fs::absolute(val("--timing=")).string();
    else if (a.rfind("--enemylog=", 0) == 0) vr64view::SetEnemyLog(fs::absolute(val("--enemylog=")).string().c_str());
    else if (a.rfind("--glide=", 0) == 0) {
      const std::string v = val("--glide=");
      const auto c1 = v.find(':'), c2 = v.find(':', c1 + 1);
      glide_frame = std::atoi(v.substr(0, c1).c_str());
      glide_n = std::atoi(v.substr(c1 + 1, c2 - c1 - 1).c_str());
      glide_prefix = fs::absolute(v.substr(c2 + 1)).string();
    }
    else if (a.rfind("--picdump=", 0) == 0) {   // F0:F1:N:<file>: every frame F0..F1, N pictures through it, raw XRGB
      const std::string v = val("--picdump=");
      char path[1024] = {};
      std::sscanf(v.c_str(), "%d:%d:%d:%1023s", &pdump0, &pdump1, &pdump_n, path);
      pdump_file = fs::absolute(path).string();
    }
    else if (a.rfind("--savestate=", 0) == 0) savestates.push_back(frame_file("--savestate="));
    else if (a.rfind("--ramdump=", 0) == 0) ramdumps.push_back(frame_file("--ramdump="));
    else if (a.rfind("--pcprof=", 0) == 0) {
      const std::string v = val("--pcprof=");
      const size_t c1 = v.find(':'), c2 = v.find(':', c1 + 1);
      pcprof0 = std::atoi(v.substr(0, c1).c_str());
      pcprof1 = std::atoi(v.substr(c1 + 1, c2 - c1 - 1).c_str());
      pcprof_file = fs::absolute(v.substr(c2 + 1)).string();
    }
    else if (a.rfind("--passlog=", 0) == 0) {
      const std::string v = val("--passlog=");
      passlog_pc = uint16_t(std::strtoul(v.substr(0, v.find(':')).c_str(), nullptr, 16));
      passlog = std::fopen(fs::absolute(v.substr(v.find(':') + 1)).string().c_str(), "w");
    }
    else if (a.rfind("--trace=", 0) == 0) {
      const std::string v = val("--trace=");
      const size_t c1 = v.find(':'), c2 = v.find(':', c1 + 1), c3 = v.find(':', c2 + 1);
      trace0 = std::atoi(v.substr(0, c1).c_str());
      trace1 = std::atoi(v.substr(c1 + 1, c2 - c1 - 1).c_str());
      std::string list = v.substr(c2 + 1, c3 - c2 - 1);
      for (size_t p = 0; p < list.size();) {
        const size_t comma = list.find(',', p);
        trace_addrs.push_back(uint16_t(std::strtoul(list.substr(p, comma - p).c_str(), nullptr, 16)));
        p = comma == std::string::npos ? list.size() : comma + 1;
      }
      trace_file = fs::absolute(v.substr(c3 + 1)).string();
    }
    else if (a.rfind("--framelog=", 0) == 0) {   // F0:F1:<file.csv>: per frame, pixels changed + their row span
      const std::string v = val("--framelog=");
      const auto c1 = v.find(':'), c2 = v.find(':', c1 + 1);
      flog0 = std::atoi(v.substr(0, c1).c_str());
      flog1 = std::atoi(v.substr(c1 + 1, c2 - c1 - 1).c_str());
      flog_file = fs::absolute(v.substr(c2 + 1)).string();
    }
    else if (a.rfind("--loadstate=", 0) == 0) loadstates.push_back(frame_file("--loadstate="));
    else if (a.rfind("--opt=", 0) == 0) kv("--opt=", opts);
    else if (a.rfind("--set=", 0) == 0) kv("--set=", sets);
    else if (a.rfind("--poke=", 0) == 0) {
      unsigned f = 0, ad = 0, va = 0;
      std::sscanf(val("--poke=").c_str(), "%u:%x:%x", &f, &ad, &va);
      pokes.push_back({int(f), uint16_t(ad), uint8_t(va)});
    }
    else if (a.rfind("--press=", 0) == 0) {
      if (!timed("--press=", false, &t)) { std::fprintf(stderr, "unknown button in %s\n", a.c_str()); return 1; }
      g_presses.push_back(t);
    } else if (a.rfind("--fn=", 0) == 0) {   // a pad function held from frame F, through the pad's code: fire / start
      const std::string v = val("--fn=");
      const auto c1 = v.find(':'), c2 = v.find(':', c1 + 1);
      const std::string n = v.substr(c1 + 1, c2 == std::string::npos ? std::string::npos : c2 - c1 - 1);
      g_fns.push_back({std::atoi(v.substr(0, c1).c_str()), n == "start" ? kStartKey : kFire,
                       c2 == std::string::npos ? 6 : std::atoi(v.substr(c2 + 1).c_str())});
    } else if (a.rfind("--stick=", 0) == 0) {
      const std::string v = val("--stick=");
      const auto c1 = v.find(':'), comma = v.find(',', c1), c2 = v.find(':', c1 + 1);
      g_sticks.push_back({std::atoi(v.substr(0, c1).c_str()),
                          c2 == std::string::npos ? 60 : std::atoi(v.substr(c2 + 1).c_str()),
                          float(std::atof(v.substr(c1 + 1, comma - c1 - 1).c_str())),
                          float(std::atof(v.substr(comma + 1, c2 == std::string::npos ? std::string::npos
                                                                                      : c2 - comma - 1).c_str()))});
    } else if (a.rfind("--dpad=", 0) == 0) {   // F:dx,dy[:len] - the d-pad held (default 1 frame)
      const std::string v = val("--dpad=");
      int f = 0, dx = 0, dy = 0, len = 1;
      std::sscanf(v.c_str(), "%d:%d,%d:%d", &f, &dx, &dy, &len);
      g_dpads.push_back({f, len, dx, dy});
    } else if (a.rfind("--key=", 0) == 0) {
      if (!timed("--key=", true, &t)) { std::fprintf(stderr, "unknown key in %s\n", a.c_str()); return 1; }
      g_keys.push_back(t);
    } else if (a.rfind("--", 0) == 0) { std::fprintf(stderr, "unknown option %s\n", a.c_str()); return 1; }
    else image = a;
  }
  g_ver = games8::Find(game_id.empty() ? "gridrunner_c64" : game_id);
  if (!g_ver) { std::fprintf(stderr, "unknown game %s (--list)\n", game_id.c_str()); return 1; }
  if (!image.empty()) image = fs::absolute(image).string();
  if (!wav.empty()) wav = fs::absolute(wav).string();
  if (!winshot_file.empty()) winshot_file = fs::absolute(winshot_file).string();
  for (auto* v : {&shots, &savestates, &loadstates, &ramdumps})
    for (auto& s : *v) s.path = fs::absolute(s.path).string();

  SDL_SetHint(SDL_HINT_JOYSTICK_ENHANCED_REPORTS, "auto");   // (a Bluetooth DualSense left in its DirectInput
  // mode: SDL's enhanced reports break DirectInput for games without SDL - Gridrunner Revolution - until the
  // pad is switched off; "auto" switches only when rumble etc. is used)
  if (!SDL_Init(SDL_INIT_VIDEO | (headless ? 0 : SDL_INIT_AUDIO | SDL_INIT_GAMEPAD))) {
    std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
    return 1;
  }
  const fs::path base(SDL_GetBasePath());
  const fs::path udir = userdata.empty() ? base / "userdata" : fs::absolute(userdata);
  fs::create_directories(udir);
  if (from_launcher) runlog::Start(udir, g_ver->id);
  settings::SetDefaultText(kDefaults);
  settings::Load((udir / "retro8_settings.txt").string());
  for (auto& [k, v] : sets) settings::Set(k, v);
  if (settings::Str("input_log", "off") == "on") {
    fs::create_directories(udir / "logs");
    const fs::path p = udir / "logs" / (std::string("input_") + g_ver->id + ".csv");
    g_input_log = std::fopen(p.string().c_str(), "w");
    if (g_input_log) {
      std::setvbuf(g_input_log, nullptr, _IOFBF, 1 << 16);
      std::fprintf(g_input_log, "frame,ms,stick_x,stick_y,dpad_x,dpad_y,fire,dirs,cell_x,cell_y\n");
      std::fprintf(stderr, "input log: %s\n", p.string().c_str());
    }
  }
  volume::Init(udir, g_ver->id);   // (each version its own measured level)
  InstallControls();
  InstallMenu(from_launcher);
  menu::SetSlotInfo([&] { return SlotInfo(udir); });
  image = FindImage(image);
  if (image.empty()) {
    const std::string msg = std::string("Put ") + g_ver->files[0] + " in the game folder next to the program.";
    std::fprintf(stderr, "%s\n", msg.c_str());
    if (!headless) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, g_ver->name, msg.c_str(), nullptr);
    return 1;
  }
  {
    std::string uerr;
    const std::string unpacked = unzip::Image(image, udir / "cache" / g_ver->id, games8::ImageExts(g_ver->system), &uerr);
    if (unpacked.empty()) {
      std::fprintf(stderr, "image: %s\n", uerr.c_str());
      if (!headless) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, g_ver->name, uerr.c_str(), nullptr);
      return 1;
    }
    image = unpacked;
    if (g_ver->system == games8::System::Amiga) image = AmigaWithoutIntro(image);
    if (g_ver->tape && fs::path(image).extension() == ".prg") {
      const fs::path t64 = udir / "cache" / g_ver->id / (fs::path(image).stem().string() + ".t64");
      if (!WriteT64(image, t64)) {
        std::fprintf(stderr, "image: can't write %s\n", t64.string().c_str());
        return 1;
      }
      image = t64.string();
    }
  }
  SetCoreOptions();
  for (auto& [k, v] : opts) lr::SetOption(k, v);
  lr::SetKeyboard(KeyHeld);

  // The cores' folders: system\ (ROMs the core may look for), saves per core in userdata\cores\.
  const fs::path system_dir = base / "system", save_dir = udir / "cores";
  fs::create_directories(system_dir);
  fs::create_directories(save_dir);
  std::string err;
  const std::string core_dll = (base / "cores" / games8::CoreDll(g_ver->system)).string();
  emu::g_native = g_ver->native;
  if (emu::g_native) {
    emu::g_native_image = image;
    const bool vic20 = g_ver->system == games8::System::Vic20, matrix = std::string(g_ver->game) == "matrix";
    const bool voidrunner = std::string(g_ver->game) == "voidrunner";
    const bool c16 = g_ver->system == games8::System::C16;
    const bool a8 = g_ver->system == games8::System::Atari8;
    emu::g_m = a8           ? &emu::kA8Gridrunner
               : c16        ? (matrix ? &emu::kC16Matrix : &emu::kC16Voidrunner)
               : vic20      ? (matrix ? &emu::kVic20Matrix : &emu::kVic20)
               : voidrunner ? &emu::kC64Voidrunner
                            : (matrix ? &emu::kC64Matrix : &emu::kC64);
    vic20lite::SetRomDir((base / "roms" / "vic20").string());
    c64lite::SetRomDir((base / "roms" / "c64").string());
    c16lite::SetRomDir((base / "roms" / "c16").string());
    c16lite::SetRam64K(c16 && matrix);
    emu::g_m->set_keyboard(KeyHeld);
    emu::g_m->set_ntsc(UseNtsc());
    emu::g_m->view_install();
  }
  if (emu::g_native ? !emu::g_m->load(image, &err)
                    : !lr::Load(core_dll, image, system_dir.string(), save_dir.string(), &err)) {
    std::fprintf(stderr, "load: %s\n", err.c_str());
    if (!headless) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, g_ver->name, err.c_str(), nullptr);
    return 1;
  }
  ApplyCartFixes();
  if (passlog) {
    auto log = [](uint32_t cyc, uint32_t fr) { std::fprintf(passlog, "%u,%u\n", fr, cyc); };
    emu::g_m->ops->set_pass_log(passlog_pc, log);
  }
  std::fprintf(stderr, "%s: %s - %.3f fps, %.0f Hz audio, aspect %.3f\n", g_ver->id, image.c_str(), emu::Fps(),
               emu::SampleRate(), emu::AspectRatio());

  std::vector<int16_t> wav_samples;
  if (headless) {
    emu::g_skip_ms = 0;   // (a skip all at once: the same frames every run)
    if (frames < 0) frames = 1500;
    const uint64_t t0 = SDL_GetTicksNS();
    for (int f = 0; f < frames; ++f) {
      g_frame_now = f;
      emu::SetButtons(ReadPad(nullptr, nullptr) | Scripted(f));
      for (const Poke& pk : pokes)
        if (pk.frame == f && emu::g_native && emu::g_m->ops->ram_w)
          emu::g_m->ops->ram_w()[pk.addr & emu::g_m->ops->ram_mask] = pk.value;
      for (auto& s : loadstates)
        if (s.frame == f && !LoadStateFile(s.path)) std::fprintf(stderr, "loadstate %s failed\n", s.path.c_str());
      const uint64_t t_emu = SDL_GetTicksNS();
      emu::RunFrame();
      if (!timing_file.empty())
        timing_rows.push_back(std::to_string(f) + "," + std::to_string((SDL_GetTicksNS() - t_emu) / 1000));
      auto& au = emu::Audio();
      if (!wav.empty()) wav_samples.insert(wav_samples.end(), au.begin(), au.end());
      au.clear();
      if (!trace_file.empty() && f >= trace0 && f <= trace1 && emu::CanPeek()) {
        static FILE* tf = std::fopen(trace_file.c_str(), "w");
        if (tf) {
          std::fprintf(tf, "%d", f);
          for (uint16_t ad : trace_addrs) std::fprintf(tf, ",%u", emu::Peek(ad));
          std::fprintf(tf, "\n");
          if (f == trace1) std::fclose(tf), tf = nullptr;
        }
      }
      if (!flog_file.empty() && f >= flog0 - 1 && f <= flog1) {
        static FILE* ff = std::fopen(flog_file.c_str(), "w");
        static std::vector<uint32_t> prev;
        const lr::Frame& fr = emu::LastFrame();
        if (ff && f >= flog0 && prev.size() == fr.pixels.size()) {
          long changed = 0;
          int y0 = -1, y1 = -1;
          for (unsigned y = 0; y < fr.height; ++y) {
            long row = 0;
            for (unsigned x = 0; x < fr.width; ++x) row += fr.pixels[y * fr.width + x] != prev[y * fr.width + x];
            if (row) { if (y0 < 0) y0 = int(y); y1 = int(y); changed += row; }
          }
          std::fprintf(ff, "%d,%ld,%d,%d\n", f, changed, y0, y1);
          if (f == flog1) std::fclose(ff), ff = nullptr;
        }
        prev = fr.pixels;
      }
      if (pcprof0 >= 0 && emu::g_native && (emu::g_m == &emu::kC16Matrix || emu::g_m == &emu::kC16Voidrunner)) {
        if (f + 1 == pcprof0) pcprof.assign(0x20000, 0), c16lite::SetPcProfile(pcprof.data());
        if (f == pcprof1) {
          c16lite::SetPcProfile(nullptr);
          std::vector<uint32_t> idx;
          for (uint32_t k = 0; k < pcprof.size(); ++k)
            if (pcprof[k]) idx.push_back(k);
          std::sort(idx.begin(), idx.end(), [](uint32_t a, uint32_t b) { return pcprof[a] > pcprof[b]; });
          if (FILE* pf = std::fopen(pcprof_file.c_str(), "w")) {
            std::fprintf(pf, "pc,irq,cycles\n");
            for (uint32_t k : idx) std::fprintf(pf, "%04X,%u,%llu\n", k & 0xFFFF, k >> 16, (unsigned long long)pcprof[k]);
            std::fclose(pf);
          }
        }
      }
      for (auto& s : ramdumps)   // the machine's 64K as its CPU sees it (Fuse: llama_fuse_peek)
        if (s.frame == f) {
          if (emu::CanPeek()) {
            std::ofstream o(s.path, std::ios::binary);
            for (int a = 0; a < 65536; ++a) o.put(char(emu::Peek(uint16_t(a))));
          }
        }
      for (auto& s : savestates)
        if (s.frame == f && !SaveStateFile(s.path)) std::fprintf(stderr, "savestate %s failed\n", s.path.c_str());
      mxview::SetFine(int(settings::Num("test_fine", 1)));   // (tests: --set=test_fine=4 = the CRT off's picture)
      vr64view::SetFine(int(settings::Num("test_fine", 1)));
      vr16view::SetFine(int(settings::Num("test_fine", 1)));
      for (auto& s : shots)
        if (s.frame == f && !WriteBmp(s.path, emu::Picture(1.0))) std::fprintf(stderr, "shot %s failed\n", s.path.c_str());
      if (f >= pdump0 && f <= pdump1) {
        static FILE* pf = std::fopen(pdump_file.c_str(), "wb");
        for (int k = 0; k < pdump_n && pf; ++k) {
          if (emu::LowLag()) {   // (as a display at N x the frame rate draws them)
            float lvx = 0, lvy = 0;
            LivePilot(nullptr, &lvx, &lvy);
            emu::SetLive(true, lvx, lvy, emu::LiveLead(emu::Fps() * pdump_n));
          }
          const lr::Frame& p = emu::Picture(double(k + 1) / pdump_n);
          std::fwrite(p.pixels.data(), 4, p.pixels.size(), pf);
        }
        if (f == pdump1 && pf) std::fclose(pf), pf = nullptr;
      }
      if (f == glide_frame)
        for (int k = 0; k < glide_n; ++k)
          WriteBmp(glide_prefix + std::to_string(k) + ".bmp", emu::Picture(double(k + 1) / glide_n));
    }
    std::fprintf(stderr, "%d frames in %.2f s, picture %ux%u, aspect %.3f\n", frames, (SDL_GetTicksNS() - t0) / 1e9,
                 emu::LastFrame().width, emu::LastFrame().height, emu::AspectRatio());
    if (!wav.empty()) WriteWav(wav, wav_samples, uint32_t(emu::SampleRate()));
    if (!timing_file.empty()) {
      std::ofstream o(timing_file);
      for (const std::string& row : timing_rows) o << row << "\n";
    }
    emu::Unload();
    SDL_Quit();
    return 0;
  }

  SDL_Window* win = SDL_CreateWindow(g_ver->name, win_w > 0 ? win_w : 1280, win_h > 0 ? win_h : 960,
                                     SDL_WINDOW_RESIZABLE | (win_w > 0 ? 0 : SDL_WINDOW_HIGH_PIXEL_DENSITY));
  SDL_Renderer* ren = win ? crt::CreateRenderer(win) : nullptr;
  if (!ren) { std::fprintf(stderr, "window: %s\n", SDL_GetError()); return 1; }
  crt::SetModeDefault(1, 2);
  if (!crt::Init(ren)) std::fprintf(stderr, "crt: unavailable on renderer %s\n", SDL_GetRendererName(ren));
  SDL_Texture* crt_scene = nullptr;
  if (settings::Num("fullscreen", 1) != 0 && win_w <= 0) SDL_SetWindowFullscreen(win, true);
  SDL_SetRenderVSync(ren, settings::Num("vsync", 1) != 0 && fake_hz <= 0 ? 1 : 0);
  SDL_HideCursor();
  SDL_Texture* tex = nullptr;
  unsigned tw = 0, th = 0;
  SDL_AudioSpec spec{SDL_AUDIO_S16, 2, int(emu::SampleRate())};
  SDL_AudioStream* audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
  if (audio) SDL_ResumeAudioStreamDevice(audio);
  SDL_Gamepad* pad = nullptr;
  bool running = true, prev_back = false;
  double frame_ns = 1e9 / emu::Fps();   // (again each frame: a restart may change the machine's video standard)
  uint64_t next = SDL_GetTicksNS();
  int frame = 0, presents = 0;
  uint32_t prev_held = 0;
  // Display-locked pacing: when the display's refresh is a near-whole multiple N of the game's frame rate (within 1%:
  // NTSC 60.285 / 59.83 / 59.92 on 60 / 120 / 240 Hz), one emulated frame every N refreshes - counted from the
  // presents (vsync), missed refreshes included - instead of a timer, which beat against the vsync: with the timer a
  // frame landed one refresh early or late every ~0.4 s on 120 Hz (retro8 --timing, tools/pacing.py). The game then
  // runs at refresh / N (60.285 -> 59.98: 0.5% slow) and the sound is resampled to match (SDL's frequency ratio, with
  // a nudge from the queue's level). Otherwise (PAL on 60 / 120 Hz, 144 Hz ...) the timer as before.
  int lock_n = 0, lock_phase = 0;
  double refresh_hz = 0;
  uint64_t last_present = 0;
  auto set_fullscreen = [&](bool on) {
    SDL_SetWindowFullscreen(win, on);
    settings::Save("fullscreen", on ? "1" : "0");
  };
  // Low input lag (setting input_lag): with the refresh locked, each loop's work (controls, frame, picture) is ~1 ms,
  // then it waited ~7 ms (120 Hz) for the refresh - the controls read straight after the last one. Now the loop
  // first sleeps until just before the next refresh is due (the last present's return + a period - the work, as
  // measured, - a margin), so what is shown was read that much later. A missed refresh (two periods between
  // presents) widens the margin by 1 ms. And the GPU keeps one frame in flight, not two (a frame drawn doesn't wait
  // behind another).
  uint64_t t_presented = 0;          // when the last present returned (~the refresh)
  double work_ns = 1.5e6;            // the loop's work, smoothed (top of the loop to the present)
  double late_margin_ns = 2e6;
  bool late_waited = false;
  int late_clean = 0;                // presents since the margin last changed
  int frames_in_flight = 0;
  while (running) {
    const bool low_lag = emu::LowLag();
    if (const int want = low_lag ? 1 : 2; want != frames_in_flight) {
      if (SDL_GPUDevice* d = SDL_GetGPURendererDevice(ren)) SDL_SetGPUAllowedFramesInFlight(d, Uint32(want));
      frames_in_flight = want;
    }
    late_waited = false;
    // (the timer's pacing too - 90 Hz, 144 Hz, PAL: with vsync the present still returns at the refresh)
    if (low_lag && (fake_hz > 0 || settings::Num("vsync", 1) != 0) && refresh_hz > 0 &&
        t_presented && !menu::IsOpen()) {
      const double period_ns = 1e9 / refresh_hz;
      const double wait = period_ns - work_ns - late_margin_ns - double(SDL_GetTicksNS() - t_presented);
      if (wait > 2e5) {
        SDL_DelayPrecise(uint64_t(wait));
        late_waited = true;
      }
    }
    const uint64_t t_work0 = SDL_GetTicksNS();
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      if (e.type == SDL_EVENT_QUIT) running = false;
      else if (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_ESCAPE && !menu::IsOpen()) menu::Open();
      else if (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_F11)
        set_fullscreen(!(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN));
      else if (e.type == SDL_EVENT_WINDOW_FOCUS_GAINED) SDL_HideCursor();
      else if (e.type == SDL_EVENT_WINDOW_FOCUS_LOST) SDL_ShowCursor();
      else pads::HandleEvent(e);
    }
    pad = pads::Current();
    const uint64_t now = SDL_GetTicksNS();
    {
      const bool back = pad && SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_BACK);
      const uint32_t held = controls::Held(pad), pressed = held & ~prev_held;
      prev_held = held;
      if (!menu::IsOpen() && back && !prev_back) menu::Open();
      prev_back = back;
      if (menu::IsOpen()) {
        menu::Nav nav = menu::ReadNav(pad, SDL_GetKeyboardState(nullptr));
        for (int b = 0; b < controls::kButtonCount; ++b)
          if (pressed >> b & 1) { nav.new_button = b; break; }
        switch (menu::Update(nav, now)) {
          case menu::kQuit: running = false; break;
          case menu::kToggleFullscreen: set_fullscreen(!(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN)); break;
          case kReset:
            SetCoreOptions();   // (the video standard: the core's model / our c64lite timing)
            if (emu::g_native) emu::g_m->set_ntsc(UseNtsc());
            emu::Reset();
            ApplyCartFixes();
            menu::Toast("Restarting the game", now);
            break;
          case menu::kSaveState:
            menu::Toast(SaveStateFile(StatePath(udir)) ? "State saved (" + SlotInfo(udir) + ")" : "Save failed", now);
            break;
          case menu::kLoadState:
            if (!emu::g_native && lr::Starting())
              menu::Toast("The game is still starting - try again in a moment", now);
            else
              menu::Toast(LoadStateFile(StatePath(udir)) ? "State loaded (" + SlotInfo(udir) + ")"
                                                         : "No state in this slot", now);
            emu::Audio().clear();
            break;
          default: break;
        }
        next = now;   // paused: no catching up afterwards
        lock_phase = 0;
      }
    }
    int todo = 0;
    {
      const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(win));
      refresh_hz = mode && mode->refresh_rate_numerator > 0
                       ? double(mode->refresh_rate_numerator) / std::max(1, mode->refresh_rate_denominator)
                       : (mode ? double(mode->refresh_rate) : 0.0);
      if (fake_hz > 0) refresh_hz = fake_hz;
      const int n = refresh_hz > 0 ? int(std::lround(refresh_hz / emu::Fps())) : 0;
      const bool vsync_on = settings::Num("vsync", 1) != 0;
      lock_n = vsync_on && n >= 1 && std::fabs(refresh_hz / n / emu::Fps() - 1.0) < 0.01 ? n : 0;
    }
    if (!menu::IsOpen()) {
      frame_ns = 1e9 / emu::Fps();
      // the refreshes since the last present (1, or more when one was missed)
      int vsyncs = 1;
      if (last_present && refresh_hz > 0) {
        const double period_ns = 1e9 / refresh_hz;
        vsyncs = std::clamp(int(std::lround(double(now - last_present) / period_ns)), 1, 4 * std::max(1, lock_n));
        // Only misses that look like ours: two within half a second, the work short (the desktop's compositor
        // drops the odd refresh as often with input_lag normal - ~10 in 20 s windowed; a skip's long frames
        // miss either way), not in the first second (the window's creation stalls a few presents). After 5 s
        // clean, 0.25 ms back.
        const bool ours = vsyncs > 1 && late_waited && presents > int(refresh_hz) && work_ns < period_ns * 0.5;
        if (ours && late_clean < int(refresh_hz / 2)) {
          late_margin_ns = std::min(late_margin_ns + 1e6, period_ns * 0.6);
          late_clean = 0;
        } else if (ours) {
          late_clean = 0;
        } else if (++late_clean > int(refresh_hz * 5)) {
          late_margin_ns = std::max(late_margin_ns - 2.5e5, 2e6);
          late_clean = 0;
        }
      }
      if (lock_n > 0) {
        lock_phase += vsyncs;
        while (lock_phase >= lock_n && todo < 4) { lock_phase -= lock_n; ++todo; }
        if (lock_phase >= lock_n) lock_phase = 0;   // (far behind: don't run frames in a burst)
        next = now + uint64_t(frame_ns);            // (the timer picks up from here if the lock ends)
      } else {
        while (now >= next && todo < 4) { next += uint64_t(frame_ns); ++todo; }
        if (now > next + uint64_t(frame_ns * 8)) next = now;
      }
    }
    g_window_keys = !menu::IsOpen();
    const uint64_t t_emu0 = SDL_GetTicksNS();
    for (int k = 0; k < todo; ++k) {
      g_frame_now = frame;
      emu::SetButtons(ReadPad(pad, SDL_GetKeyboardState(nullptr)) | Scripted(frame));
      for (auto& s : loadstates)
        if (s.frame == frame && !LoadStateFile(s.path)) std::fprintf(stderr, "loadstate %s failed\n", s.path.c_str());
      emu::RunFrame();
      ++frame;
      auto& au = emu::Audio();
      if (audio && !au.empty()) {
        if (SDL_GetAudioStreamQueued(audio) > int(emu::SampleRate()) * 4 / 10) SDL_ClearAudioStream(audio);
        // locked: the game makes its sound at refresh / N frames a second, not its own rate - play it that much
        // slower / faster, nudged toward ~50 ms queued so it never runs dry or piles up
        float ratio = 1.0f;
        if (lock_n > 0) {
          const double queued_s = SDL_GetAudioStreamQueued(audio) / (4.0 * emu::SampleRate());
          const double nudge = std::clamp((queued_s - 0.05) / 0.05, -1.0, 1.0) * 0.003;
          ratio = float(refresh_hz / lock_n / emu::Fps() * (1.0 + nudge));
        }
        SDL_SetAudioStreamFrequencyRatio(audio, ratio);
        // nearly dry (the start, after a pause): a little silence first, so the queue sits near its target at once
        // instead of crackling for the seconds the rate nudge would take to fill it
        if (SDL_GetAudioStreamQueued(audio) < int(4 * emu::SampleRate() * 0.01)) {
          static const std::vector<int16_t> silence(size_t(2 * 48000 * 0.04), 0);
          SDL_PutAudioStreamData(audio, silence.data(),
                                 int(std::min(silence.size(), size_t(2 * emu::SampleRate() * 0.04)) * sizeof(int16_t)));
        }
        volume::Put(audio, au.data(), au.size());
      }
      au.clear();
      for (auto& s : shots)
        if (s.frame == frame - 1) WriteBmp(s.path, emu::Picture(1.0));
      if (frames >= 0 && frame >= frames) running = false;
    }
    // how far real time is through the last frame run (it was due at next - frame_ns): the smooth look draws that moment
    const double alpha = menu::IsOpen() ? 1.0
                         : lock_n > 0 ? double(lock_phase + 1) / lock_n   // (refresh 1 of N shows 1/N of the frame ...)
                                      : 1.0 - double(int64_t(next - now)) / frame_ns;
    // every picture answers the stick (input_lag low): read it now for the ship's prediction past the last pass
    if (low_lag && !menu::IsOpen()) {
      float lvx = 0, lvy = 0;
      LivePilot(pad, &lvx, &lvy);
      emu::SetLive(true, lvx, lvy, emu::LiveLead(refresh_hz));
    } else {
      emu::SetLive(false, 0, 0, 0);
    }
    // Matrix C16's picture 4x finer: its scrolling grid solid at quarter pixels (the CRT takes it as a supersampled
    // picture; the same picture whatever the CRT setting - mx_view.cpp).
    mxview::SetFine(4);
    vr64view::SetFine(4);   // (Voidrunner C64 / C16: their dots and glides at quarter pixels)
    vr16view::SetFine(4);
    const lr::Frame& whole = emu::Picture(alpha);
    const int sc = int(std::max(1u, whole.scale));
    // the border option follows the fill setting as it changes (the cores take it on their next frame)
    static std::string applied_border;
    if (!emu::g_native && BorderSetting() != applied_border) {
      if (!applied_border.empty()) SetCoreOptions();
      applied_border = BorderSetting();
    }
    // filling: the game's screen cut out of the picture (its aspect follows)
    SDL_Rect box{0, 0, 0, 0};
    if (whole.width) {   // (the box in machine pixels, then in the frame's)
      lr::Frame logical;
      logical.width = whole.width / sc, logical.height = whole.height / sc;
      box = FillBox(logical);
      box = {box.x * sc, box.y * sc, box.w * sc, box.h * sc};
    }
    static lr::Frame cut;
    const bool cropped = box.w > 0 && (box.w != int(whole.width) || box.h != int(whole.height));
    if (cropped) {
      cut.width = unsigned(box.w);
      cut.height = unsigned(box.h);
      // (a box may reach past the picture: margins the game's screen doesn't have, black)
      cut.pixels.assign(size_t(box.w) * box.h, 0);
      const int x0 = std::max(box.x, 0), x1 = std::min(box.x + box.w, int(whole.width));
      for (int y = 0; y < box.h; ++y) {
        const int sy = box.y + y;
        if (sy < 0 || sy >= int(whole.height) || x1 <= x0) continue;
        std::memcpy(&cut.pixels[size_t(y) * box.w + (x0 - box.x)], &whole.pixels[size_t(sy) * whole.width + x0],
                    size_t(x1 - x0) * 4);
      }
    }
    const lr::Frame& f = cropped ? cut : whole;
    if (f.width) {
      if (!tex || tw != f.width || th != f.height) {
        if (tex) SDL_DestroyTexture(tex);
        tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, int(f.width), int(f.height));
        tw = f.width;
        th = f.height;
      }
      SDL_UpdateTexture(tex, nullptr, f.pixels.data(), int(f.width * 4));
    }
    int ww = 0, wh = 0;
    SDL_GetRenderOutputSize(ren, &ww, &wh);
    crt::LoadSettings();
    const bool use_crt = crt::Mode() > 0 && ww > 0 && wh > 0 && tex;
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);
    if (tex) {
      // the core's display aspect, as big as fits; "sharp" = a whole multiple of the lines when the CRT is off
      float aspect = emu::AspectRatio() > 0 ? float(emu::AspectRatio()) : float(whole.width) / float(whole.height);
      if (cropped) aspect *= (float(box.w) / whole.width) / (float(box.h) / whole.height);
      const std::string fill = FillSetting();
      float h = float(wh), w = h * aspect;
      if (w > ww) { w = float(ww); h = w / aspect; }
      const bool sharp = settings::Str("picture_filter", "sharp") == "sharp";
      const float lines = float(th / sc);
      if (sharp && !use_crt && fill == "off" && h >= lines) { h = std::floor(h / lines) * lines; w = h * aspect; }
      SDL_FRect dst{std::floor((ww - w) / 2), std::floor((wh - h) / 2), w, h};
      SDL_SetTextureScaleMode(tex, sharp ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR);
      if (use_crt) crt::DrawPicture(ren, tex, dst, float(tw / sc), float(th / sc));   // (finer: supersampled)
      else SDL_RenderTexture(ren, tex, nullptr, &dst);
    }
    (void)crt_scene;
    if (menu::Shown()) menu::Draw(ren, ww, wh);
    menu::DrawToast(ren, ww, wh, SDL_GetTicksNS());
    if (menu_test && presents == 0) menu::Open(menu_test == 2);
    if (winshot_at >= 0 && presents == winshot_at) {
      if (SDL_Surface* sf = SDL_RenderReadPixels(ren, nullptr)) {
        if (!SDL_SaveBMP(sf, winshot_file.c_str())) std::fprintf(stderr, "winshot: %s\n", SDL_GetError());
        SDL_DestroySurface(sf);
      }
      running = false;
    }
    ++presents;
    const uint64_t t_present0 = SDL_GetTicksNS();
    // (the work: a slow one counts at once, a quick one eases the estimate down)
    const double work = double(t_present0 - t_work0);
    work_ns = work > work_ns ? work : work_ns * 0.98 + work * 0.02;
    SDL_RenderPresent(ren);
    if (fake_hz > 0) {   // (a display of that refresh: the present returns at its next refresh)
      static uint64_t fake_next = 0;
      const uint64_t period = uint64_t(1e9 / fake_hz), t = SDL_GetTicksNS();
      if (!fake_next || t > fake_next + period) fake_next = t;
      while (fake_next <= t) fake_next += period;
      SDL_DelayPrecise(fake_next - t);
    }
    t_presented = SDL_GetTicksNS();
    last_present = now;
    if (!timing_file.empty()) {
      static uint64_t t_start = t_present0;
      const uint64_t t_done = SDL_GetTicksNS();
      char row[224];
      const double audio_ms = audio ? SDL_GetAudioStreamQueued(audio) / (4.0 * emu::SampleRate()) * 1000 : 0;
      std::snprintf(row, sizeof row, "%d,%llu,%d,%llu,%llu,%.3f,%.1f,%llu,%.0f", presents,
                    (unsigned long long)((t_done - t_start) / 1000), todo,
                    (unsigned long long)((t_present0 - t_emu0) / 1000),
                    (unsigned long long)((t_done - t_present0) / 1000), alpha, audio_ms,
                    (unsigned long long)((t_done - t_work0) / 1000), late_margin_ns / 1000);
      timing_rows.push_back(row);
    }
  }
  if (!timing_file.empty()) {
    std::ofstream o(timing_file);
    for (const std::string& row : timing_rows) o << row << "\n";
  }
  if (audio) SDL_DestroyAudioStream(audio);
  if (tex) SDL_DestroyTexture(tex);
  emu::Unload();
  crt::Shutdown();
  SDL_DestroyRenderer(ren);
  SDL_DestroyWindow(win);
  SDL_Quit();
  return 0;
}
