// c64lite.h - just enough Commodore 64 to run a game's own 6502 code natively (m6502.h): 64K of RAM, the KERNAL
// calls the game makes at start answered with RTS stubs (it sets up the screen itself), the joystick ports and the
// keyboard byte the game reads, SID register writes recorded for the sound, VIC registers kept so the picture can be
// drawn from screen / colour memory with the game's own character set. No raster, no interrupts: games that run flat
// out (Gridrunner) need none.
//
// Timing: a PAL C64 runs 19656 cycles a frame (312 lines x 63); the VIC takes 40 of them on each of the 25 bad lines
// while the screen is on, so the CPU gets 18656 - its speed is the game's speed.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "lr_host.h"   // lr::Frame, the RetroPad bits

namespace c64lite {

// The machine's timing: a PAL C64 (985248 Hz, 312 lines x 63 cycles = 19656 a frame, 50.125 fps) or an NTSC one
// (1022727 Hz, 263 x 65 = 17095, 59.826 fps). The VIC takes 25 x 40 bad-line cycles of each frame either way; the
// KERNAL's CIA 1 timer A IRQ runs every 16421 (PAL $4025 + 1) / 17046 (NTSC $4295 + 1) cycles.
struct Timing {
  double clock;         // CPU clock (Hz)
  int frame_cycles;     // a frame's cycles
  int irq_period;       // the KERNAL's timer IRQ
  double Fps() const { return clock / frame_cycles; }
  int CpuCycles() const { return frame_cycles - 25 * 40; }   // the CPU's share (no bad lines)
};
constexpr Timing kPal{985248.0, 19656, 16421}, kNtsc{1022727.0, 17095, 17046};
constexpr int kIrqCycles = 281;              // what one KERNAL IRQ costs the game (measured against VICE)
void SetNtsc(bool ntsc);                     // before Load (default PAL)
const Timing& Time();

// The picture: the PAL visible area, 384 x 272 (the 320 x 200 screen and its border).
constexpr int kPicW = 384, kPicH = 272, kScreenX = 32, kScreenY = 36;

// Loads a .prg (its load address in the first two bytes) and starts it at `start` (0: the SYS address of its BASIC
// stub).
bool Load(const std::string& prg, uint16_t start, std::string* err);
void SetJoystick(int port, uint16_t retropad_bits);   // port 1 or 2: up / down / left / right / fire (B)
void SetKeyboard(bool (*held)(unsigned retrok));      // the keys the game scans ($C5 = the last key, KERNAL codes)
void RunFrame();                                      // one frame of CPU time, then the picture
const lr::Frame& LastFrame();

// The machine's clock in frames: N after N frames (RunFrame), fractions while one runs (a frame's CPU work spread
// over its real time, as the sound is). An observer sees it after every slice of CPU time (kSliceCycles) - an
// enhanced renderer uses it to time-stamp the game's moves.
constexpr int kSliceCycles = 256;
double Clock();
// sync_pc: tell it only when the CPU reaches that address (the game's main loop: no half-done updates seen - a pointer
// stepped in a loop, X written but not Y yet); 0: after every slice.
void SetObserver(void (*observer)(double clock), uint16_t sync_pc = 0);

// Drawing for enhanced renderers (out: kPicW x kPicH, the screen at kScreenX / kScreenY):
// the text screen with some cells swapped (cell 0..999 -> true and *ch / *col changed: draw those instead) ...
using CellFn = bool (*)(int cell, uint8_t* ch, uint8_t* col);
void RenderScreen(lr::Frame& out, CellFn swap);
// ... and one character at any pixel of the screen area (x, y from the screen's top left; may be off the cells),
// its set pixels only.
void DrawGlyph(lr::Frame& out, int x, int y, uint8_t ch, uint8_t col);
uint8_t Peek(uint16_t addr);
const uint8_t* Ram();                                 // the 64K (screen at $0400, colours at $D800)
std::vector<int16_t>& Audio();                        // interleaved stereo int16 since the last clear (48 kHz)
bool SaveState(std::vector<uint8_t>& out);
// Run-ahead: the whole machine but the sound (its state, the clock) - Restore puts it back as it was, untouched by
// the frames run in between; quiet frames make no sound at all (the SID doesn't run).
void Snapshot(std::vector<uint8_t>& out);
void Restore(const std::vector<uint8_t>& in);
void SetQuiet(bool quiet);
bool LoadState(const std::vector<uint8_t>& in);
bool Jammed(uint16_t* pc);                            // the CPU met an undocumented opcode (an error)

// The C64's colours (VICE's "Pepto" PAL palette), XRGB8888.
extern const uint32_t kPalette[16];

}  // namespace c64lite
