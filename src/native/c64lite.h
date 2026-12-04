// c64lite.h - a Commodore 64 for the native C64 ports: our 6502 (m6502.h) runs the game's own code with the machine's
// real ROMs (KERNAL 901227-03, BASIC, character set - VICE's copies, copied to build\roms\c64), so start-up and the
// KERNAL's timer IRQ (keyboard scan, jiffy clock) are the real thing - including what a joystick in port 1 does to
// it: port 1 shares CIA 1's port B with the keyboard's rows, so a held stick reads as keys held in every column the
// KERNAL scans (the "port 1 problem"), and its IRQ works much harder - the game slows while you play, as on the
// hardware. Around it: 64K of RAM with the ROMs banked by the $01 port, the VIC's registers (the raster, its
// compare flag), colour RAM, CIA 1 (timers, interrupt, keyboard + joysticks) and CIA 2's port A (the VIC's bank),
// the SID (reSID) and the picture drawn from the text screen at the end of each frame.
//
// Timing: a PAL C64 runs 19656 cycles a frame (312 lines x 63); the VIC takes 40 of them on each of the 25 bad lines
// while the screen is on, so the CPU gets 18656 - its speed is the game's speed. The CIAs count every cycle (the bad
// lines' too): they're ticked at frame_cycles / CPU cycles of the machine's time.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "lr_host.h"   // lr::Frame, the RetroPad bits

namespace c64lite {

// The machine's timing: a PAL C64 (985248 Hz, 312 lines x 63 cycles = 19656 a frame, 50.125 fps) or an NTSC one
// (1022727 Hz, 263 x 65 = 17095, 59.826 fps). The VIC takes 25 x 40 bad-line cycles of each frame either way; the
// KERNAL sets CIA 1's timer A for its IRQ every 16421 (PAL $4025 + 1) / 17046 (NTSC $4295 + 1) cycles.
struct Timing {
  double clock;         // CPU clock (Hz)
  int frame_cycles;     // a frame's cycles
  int irq_period;       // the KERNAL's timer IRQ
  int line_cycles;
  double Fps() const { return clock / frame_cycles; }
  int CpuCycles() const { return frame_cycles - 25 * 40; }   // the CPU's share (no bad lines)
};
constexpr Timing kPal{985248.0, 19656, 16421, 63}, kNtsc{1022727.0, 17095, 17046, 65};
constexpr int kIrqCycles = 219;              // an idle KERNAL IRQ's CPU time (no keys held: measured)
void SetNtsc(bool ntsc);                     // before Load (default PAL)
const Timing& Time();

// The picture: the PAL visible area, 384 x 272 (the 320 x 200 screen and its border).
constexpr int kPicW = 384, kPicH = 272, kScreenX = 32, kScreenY = 36;

// The ROMs' folder (kernal-901227-03.bin, basic-901226-01.bin, chargen-901225-01.bin), then a BASIC program (.prg at
// $0801 - a SYS line - or a T64 tape image's first program): the machine boots, the program is put in RAM when BASIC is READY and RUN typed (as VICE's
// autostart; the boot runs inside Load, unseen). (`start` is unused - kept for the callers.)
void SetRomDir(const std::string& dir);
bool Load(const std::string& prg, uint16_t start, std::string* err);
void SetJoystick(int port, uint16_t retropad_bits);   // port 1 or 2: up / down / left / right / fire (B)
void SetKeyboard(bool (*held)(unsigned retrok));      // the keyboard (the C64's matrix)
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
// Times the CPU has reached the sync address (the game's main loop: it changes while the game is being played).
uint32_t SyncCount();

// Drawing for enhanced renderers (out: kPicW x kPicH, the screen at kScreenX / kScreenY):
// the text screen with some cells swapped (cell 0..999 -> true and *ch / *col changed: draw those instead) ...
using CellFn = bool (*)(int cell, uint8_t* ch, uint8_t* col);
// (bg: each raster line's background colour, as the last frame had it - may be changed, an RGB)
using BgFn = void (*)(int line, uint32_t* rgb);
void RenderScreen(lr::Frame& out, CellFn swap);
void RenderScreen(lr::Frame& out, CellFn swap, BgFn bg);
// The raster lines of the last frame's $D021 writes, in order (raster bars: where each starts).
int BgWriteLines(const uint16_t** lines);
uint32_t Rgb(int color);   // the palette
// ... and one character at any pixel of the screen area (x, y from the screen's top left; may be off the cells),
// its set pixels only.
void DrawGlyph(lr::Frame& out, int x, int y, uint8_t ch, uint8_t col);
// ... the same in a finer picture (out.scale pixels a machine pixel each way): at fractional x, y (machine pixels).
void DrawGlyphFine(lr::Frame& out, float x, float y, uint8_t ch, uint8_t col);
// The registers picture row py was drawn with ($D016 $D018 $D020 $D021 $D022 $D023: k 0..5, as the last frame had them
// on its raster line).
uint8_t RowReg(int py, int k);
// As vic20lite: a routine whose CPU time doesn't count (0: none), the pass clock (pc 0: off) and the pass log (tests).
// Machine time - the frame's budget, the CIAs, the sound's timing, the raster - is the CPU's cycles less a free
// routine's, or under the pass clock a pass's even share of the GAME's work plus the IRQs' real time (the KERNAL's
// IRQ is the machine's, and its cost changes with the controls held - it stays as it is).
void SetFreeRoutine(uint16_t pc);
// follow: a pass's share is the mean of the last 384 passes' own cycles (cycles: the start), not fixed - the game's
// own speed kept whatever it's doing (busy: slower, as the machine), the passes evened within it.
// scale: a pass's share times this (the Game speed setting: 1 / speed - 1.111 = 90%)
void SetPassClock(uint16_t pc, int cycles, bool follow = false, double scale = 1.0);
// Where the game leaves its main loop (0: none): a pass reaching it is out at once - its time from there real (else
// only after kPassOut cycles; following, that's long enough for the game's own longest passes).
void SetPassExit(uint16_t pc);
// (the log's cycles: the game's own - the IRQs' and a free routine's left out)
void SetPassLog(uint16_t pc, void (*log)(uint32_t cpu_cycles, uint32_t frame));

uint8_t Peek(uint16_t addr);
const uint8_t* Ram();                                 // the 64K RAM (screen at $0400, colours at $D800 via Peek)
// ... to write (an enhanced port steering the game: only from the observer, at the main loop's top)
uint8_t* RamW();
std::vector<int16_t>& Audio();                        // interleaved stereo int16 since the last clear (48 kHz)
bool SaveState(std::vector<uint8_t>& out);
// Run-ahead: the whole machine but the sound (its state, the clock) - Restore puts it back as it was, untouched by
// the frames run in between; quiet frames make no sound at all (the SID doesn't run).
void Snapshot(std::vector<uint8_t>& out);
void Restore(const std::vector<uint8_t>& in);
void SetQuiet(bool quiet);
// After quiet frames that are kept (a skip): the SID given the registers as the game last wrote them.
void SyncSid();
bool LoadState(const std::vector<uint8_t>& in);
bool Jammed(uint16_t* pc);                            // the CPU met an undocumented opcode (an error)

// The C64's colours (VICE's "Pepto" PAL palette), XRGB8888.
extern const uint32_t kPalette[16];

}  // namespace c64lite
