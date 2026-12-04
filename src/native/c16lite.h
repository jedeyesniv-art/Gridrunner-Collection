// c16lite.h - a Commodore 16 (and Plus/4) for the native C16 ports: our 6502 (m6502.h, the 7501's instruction set)
// runs the game's own code with the machine's real ROMs (KERNAL 318004-05 PAL / 318005-05 NTSC, BASIC 318006-01 -
// VICE's copies, copied to build\roms\c16), so start-up and the KERNAL's interrupt are the real thing. Around it: RAM
// (16K mirrored through the 64K map - a C16 - or 64K, a Plus/4), the ROMs banked by $FF3E / $FF3F, and the TED: its
// three timers, the raster interrupt, the keyboard / joystick latch ($FD30 + $FF08), the text screen with its
// 128 colours (hue + luminance) and the two-voice sound (VICE's model, ted-sound.c - GPL-2).
//
// Timing - the TED decides the CPU's speed: a line is 114 double-clock cycles (PAL 1773447 Hz x 312 lines = 35568 a
// frame, 49.86 fps; NTSC 1789772 Hz x 262 = 29868, 59.92 fps). The CPU runs at the double clock, but the TED takes
// cycles from it: every other one of the 97 cycles 4-100 on the lines it fetches the screen's characters (the screen's
// lines - 204 of them), 5 refresh cycles on the others, and 40 more on each line it reads the screen's attributes or
// codes (two a character row). The CPU's speed - and the game's - is what's left.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "lr_host.h"   // lr::Frame, the RetroPad bits

namespace c16lite {

struct Timing {
  double clock;      // the double clock (Hz): a CPU cycle unhindered
  int lines;         // a frame's raster lines
  int line_ticks;    // a line's double-clock cycles
  int FrameTicks() const { return lines * line_ticks; }
  double Fps() const { return clock / FrameTicks(); }
};
constexpr Timing kPal{1773447.0, 312, 114}, kNtsc{1789772.0, 262, 114};
void SetNtsc(bool ntsc);   // before Load (default PAL)
void SetRam64K(bool plus4);   // before Load: a Plus/4's 64K (default: a C16's 16K)
const Timing& Time();
int FrameCpuCycles();   // the CPU's cycles a frame (the TED's fetches taken out; the IRQ's included)

// The picture: 384 x 272, the 320 x 200 screen at kScreenX / kScreenY in its border. Raster line 4 (the screen's
// first line, 25 rows, the vertical scroll at 3) is picture row kScreenY.
constexpr int kPicW = 384, kPicH = 272, kScreenX = 32, kScreenY = 36;
constexpr int kTopLine = 4 - kScreenY;   // the raster line of the picture's top row

// The ROMs' folder (kernal-318004-05.bin / kernal-318005-05.bin, basic-318006-01.bin), then a BASIC program (.prg -
// a SYS line at $1001 - or a T64's first): the machine boots, and the program goes into RAM and RUN is typed when BASIC
// waits for input (unseen: the game shows from its start).
void SetRomDir(const std::string& dir);
bool Load(const std::string& prg, std::string* err);
void SetJoystick(int port, uint16_t retropad_bits);   // port 1 or 2: up / down / left / right / fire (B)
void SetKeyboard(bool (*held)(unsigned retrok));
void RunFrame();
const lr::Frame& LastFrame();

// As c64lite: the clock in frames, the observer (at the main loop's top), the sync count.
double Clock();
void SetObserver(void (*observer)(double clock), uint16_t sync_pc = 0);
uint32_t SyncCount();

// Drawing for enhanced renderers (out: kPicW x kPicH, the screen at kScreenX / kScreenY): the text screen with cells
// swapped (cell 0..999 -> true and *ch / *col - the TED's colour byte, luminance in bits 4-6 - changed), each raster
// line's background (an RGB) changeable ...
using CellFn = bool (*)(int cell, uint8_t* ch, uint8_t* col);
using BgFn = void (*)(int line, uint32_t* rgb);
void RenderScreen(lr::Frame& out, CellFn swap, BgFn bg = nullptr);
// The raster lines of the last frame's $FF15 (background) writes, in order, and the values written (a raster table
// the game changes once a frame - Voidrunner rotates its colours in the chain's last IRQ - is the next frame's by the
// time the picture is drawn).
int BgWriteLines(const uint16_t** lines, const uint8_t** values = nullptr);
uint32_t Rgb(int color);   // a TED colour (hue bits 0-3, luminance 4-6) as the standard's palette has it
// ... and one character anywhere on the screen area (its set pixels only).
void DrawGlyph(lr::Frame& out, int x, int y, uint8_t ch, uint8_t col);
// ... the same in a finer picture (out.scale pixels a machine pixel each way): at fractional x, y (machine pixels).
void DrawGlyphFine(lr::Frame& out, float x, float y, uint8_t ch, uint8_t col);
// The registers picture row py was drawn with ($FF15 $FF16 $FF17 $FF18 $FF19 $FF07: k 0..5, as the last frame had
// them on its raster line).
uint8_t RowReg(int py, int k);

// As c64lite: a routine whose CPU time doesn't count, the pass clock (fixed or following the game), the pass log.
void SetFreeRoutine(uint16_t pc);
// scale: a pass's share times this (the Game speed setting: 1 / speed - 1.111 = 90%)
void SetPassClock(uint16_t pc, int cycles, bool follow = false, double scale = 1.0);
void SetPassExit(uint16_t pc);   // (as c64lite: where the game leaves its main loop, 0 none)
// Called at the start of every frame the machine runs (run-ahead's too) - a patch that follows the frame count
// (Clock()) is the same in every replay (nullptr: none).
void SetFrameHook(void (*hook)());
// A call whose writes are undone on the frames that say so (SetUndoFrame, from the frame hook): when the CPU reaches
// `call` its ranges (lo..hi, inclusive) are kept, when it reaches `ret` they're put back - the routine runs (its time
// taken as ever: the game's pace the same) and nothing it wrote there stays. call 0: none.
void SetUndoCall(uint16_t call, uint16_t ret, const uint16_t (*ranges)[2], int n);
void SetUndoFrame(bool undo);
void SetPassLog(uint16_t pc, void (*log)(uint32_t cpu_cycles, uint32_t frame));

uint8_t Peek(uint16_t addr);   // RAM (the screen's codes and colours are in it)
const uint8_t* Ram();          // 64K view: a C16's 16K repeats
uint8_t* RamW();               // (an enhanced port steering the game: from the observer only) - the real 16K / 64K
uint16_t RamMask();            // 0x3FFF (C16) / 0xFFFF
std::vector<int16_t>& Audio();   // interleaved stereo int16 since the last clear (48 kHz)
bool SaveState(std::vector<uint8_t>& out);
bool LoadState(const std::vector<uint8_t>& in);
void Snapshot(std::vector<uint8_t>& out);
void Restore(const std::vector<uint8_t>& in);
void SetQuiet(bool quiet);
void SyncSound();   // after kept quiet frames: the sound given the registers as last written
bool Jammed(uint16_t* pc);
// (tests) the CPU's cycles by instruction address: counts[pc] in the main program, counts[0x10000 + pc] in the
// interrupt (2 x 64K entries; nullptr = off)
void SetPcProfile(uint64_t* counts);

}  // namespace c16lite
