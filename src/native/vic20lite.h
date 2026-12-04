// vic20lite.h - an unexpanded VIC-20 for the native VIC-20 ports: our 6502 (m6502.h) runs the game's own code with
// the machine's real ROMs (KERNAL, BASIC, character set - VICE's copies, third_party/vice-libretro/vice/data/VIC20,
// copied to build\roms\vic20), so start-up and the KERNAL's 60 Hz timer IRQ are the real thing and the game's speed
// is the real machine's. Around it: 5K of RAM, the VIC's registers, colour RAM, the two VIAs (ports, timers, IRQ),
// the VIC's sound (vicsound, VICE's model) and the picture drawn from the screen at the end of each frame.
//
// Timing: the VIC-I takes no CPU cycles, so a frame is all CPU time: PAL 71 x 312 = 22152 cycles at 1108405 Hz
// (50.04 fps), NTSC 65 x 261 = 16965 at 1022727 Hz (60.28 fps). Each standard has its own KERNAL (901486-07 PAL,
// -06 NTSC): the timer IRQ's rate and the screen's position come from it.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "lr_host.h"   // lr::Frame, the RetroPad bits

namespace vic20lite {

struct Timing {
  double clock;       // CPU clock (Hz)
  int frame_cycles;
  double Fps() const { return clock / frame_cycles; }
};
constexpr Timing kPal{1108405.0, 22152}, kNtsc{1022727.0, 16965};
void SetNtsc(bool ntsc);   // before Load (default PAL)
const Timing& Time();

// The picture: the 22 x 23 text screen (176 x 184 VIC pixels, each drawn 2 wide as VICE does: 352 x 184) and a border.
constexpr int kPicW = 416, kPicH = 232, kScreenX = 32, kScreenY = 24, kScreenW = 352, kScreenH = 184;
// Display aspect: VICE's picture of the same screen with PAL pixel shape (352 x 184 shown at 1.593).
constexpr double kPixelAspect = 1.593 * 184.0 / 352.0;
inline double AspectRatio() { return kPicW * kPixelAspect / kPicH; }

// The ROMs' folder (kernal.901486-06.bin / -07.bin, basic-901486-01.bin, chargen-901460-03.bin), then a cartridge
// image (.prg loading at $A000: 4K / 8K) or a BASIC program (.prg at $1001, or $1201 with the 8K expansion at
// $2000-$3FFF fitted): put in RAM when BASIC is READY, then RUN typed into the keyboard buffer.
void SetRomDir(const std::string& dir);
bool Load(const std::string& prg, std::string* err);
void SetJoystick(uint16_t retropad_bits);           // the one port: up / down / left / right / fire (B)
void SetKeyboard(bool (*held)(unsigned retrok));
void RunFrame();
const lr::Frame& LastFrame();
std::vector<int16_t>& Audio();                       // interleaved stereo int16 since the last clear (48 kHz)

// The clock in frames (fractional while a frame runs) and an observer told it every kSliceCycles, as c64lite.
constexpr int kSliceCycles = 256;
double Clock();
void SetObserver(void (*observer)(double clock), uint16_t sync_pc = 0);   // (sync_pc: as c64lite)

// A routine whose CPU time doesn't count (0: none): from the CPU reaching `pc` until it returns past the stack level it
// had there, the CPU runs but the machine's time (the frame's budget, the VIA timers, the sound) stands still - as if
// that routine took no time. For games that run flat out and slow down while one costly routine runs (Gridrunner's
// laser: DrawLasers redraws the whole vertical beam for every cell the horizontal one moves - the game at half speed,
// lurching, through each sweep): their logic counts main-loop passes, so it's the same game, at an even speed.
void SetFreeRoutine(uint16_t pc);

// The pass clock (pc 0: off): a game that runs flat out goes at the pace of its main loop, and each pass takes as
// long as its work does - uneven (Gridrunner: 216 cycles typically, 900+ for 1 in 100, some 3,600 - 14,000), so its
// steps land early and late. With the clock every pass of the loop at `pc` takes exactly `cycles` of machine time
// (the frame budget, the VIA timers, the sound): the same game at its average speed, every step evenly spaced. Inside a
// pass, machine time follows the CPU until the share is used, then waits; out of the loop (no pass for kPassOut CPU
// cycles: the title, an explosion) it's the CPU's cycles again.
// scale: a pass's share times this (the Game speed setting: 1 / speed)
void SetPassClock(uint16_t pc, int cycles, double scale = 1.0);

// Testing: every pass of the loop at `pc` (0: off) reported with its CPU cycles (free routines included) and the frame.
void SetPassLog(uint16_t pc, void (*log)(uint32_t cpu_cycles, uint32_t frame));

uint8_t Peek(uint16_t addr);
const uint8_t* Ram();   // $0000-$3FFF (the unconnected $0400-$0FFF included, unused; $2000- the 8K expansion)

// Drawing for enhanced renderers (out: kPicW x kPicH; x, y in VIC pixels from the screen's top left - drawn 2 wide):
// the text screen with some cells swapped (true: draw *ch / *col instead) ...
using CellFn = bool (*)(int cell, uint8_t* ch, uint8_t* col);
void RenderScreen(lr::Frame& out, CellFn swap);
// ... and one character anywhere, its set pixels only.
void DrawGlyph(lr::Frame& out, int x, int y, uint8_t ch, uint8_t col);
uint8_t ScreenChar(int cell);    // what the screen shows in cell (row x columns + column)
uint8_t ScreenColor(int cell);
bool SaveState(std::vector<uint8_t>& out);
// Run-ahead, as c64lite: Snapshot / Restore the machine (its clock and sound state too), quiet frames make no sound.
void Snapshot(std::vector<uint8_t>& out);
void Restore(const std::vector<uint8_t>& in);
void SetQuiet(bool quiet);
bool LoadState(const std::vector<uint8_t>& in);
bool Jammed(uint16_t* pc);

}  // namespace vic20lite
