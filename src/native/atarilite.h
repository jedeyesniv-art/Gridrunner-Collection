// atarilite.h - an Atari 800XL for the native Atari 8-bit ports: our 6502 (m6502.h) runs the game's own code with an
// OS ROM - AltirraOS XL (Avery Lee's free replacement, permissive licence: atari800 carries it, compiled in from
// third_party) - so start-up, the vertical blank interrupt (the OS's shadow registers, the game's deferred VBI) and the
// keyboard IRQ are the real thing. Around it: 64K RAM with the OS ROM banked by PORTB, the disk boot answered at the
// OS's SIO entry from the .atr (no serial bus), and the chips as far as a game like Gridrunner uses them:
//  - ANTIC: the display list (blank lines, jumps, the text modes 2 / 4 / 6 / 7 drawn), its DMA taking the CPU's cycles
//    (refresh, the list, the character names and their data), WSYNC, VCOUNT, the VBI and display list NMIs;
//  - GTIA: the colour registers (the palette: atari800's own NTSC formula at its standard settings), the triggers,
//    CONSOL (Start / Select / Option), PAL / NTSC;
//  - POKEY: four channels with AUDCTL's clocks, joins, high-pass filters and the poly counters' distortions, RANDOM,
//    the keyboard code and its IRQ;
//  - PIA: the joysticks (PORTA), the memory control (PORTB).
//
// Timing - ANTIC decides the CPU's speed: a line is 114 cycles of 1.79 MHz (NTSC 1789772.5 Hz x 262 lines = 29868 a
// frame, 59.92 fps; PAL 1773447 Hz x 312 = 35568, 49.86 fps), less ANTIC's fetches on that line.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "lr_host.h"   // lr::Frame, the RetroPad bits

namespace atarilite {

struct Timing {
  double clock;      // Hz: a CPU cycle unhindered
  int lines;         // a frame's scan lines
  int line_ticks;    // a line's cycles
  int FrameTicks() const { return lines * line_ticks; }
  double Fps() const { return clock / FrameTicks(); }
};
constexpr Timing kPal{1773447.0, 312, 114}, kNtsc{1789772.5, 262, 114};
void SetNtsc(bool ntsc);   // before Load (default NTSC)
const Timing& Time();

// The picture: 336 x 240 (scan lines 8..247, colour clocks 44..211 - as atari800's), a normal-width playfield (320
// wide) at kScreenX; the display list's first line is picture row 0.
constexpr int kPicW = 336, kPicH = 240, kScreenX = 8;
// Where a game whose display list starts with 3 x 8 blank lines (the OS's own and Gridrunner's) has its first row.
constexpr int kScreenY = 24;
constexpr int kTopLine = 8;   // the scan line of the picture's top row
// A hi-res pixel's shape on a PAL Atari (7.09 MHz dots, 14.75 MHz square): 1.04 wide; on NTSC 0.857.
double AspectRatio();

// A boot disk (.atr): the machine is switched on and the OS boots it, unseen and silent, until the program's own code
// runs (out of the ROM and the boot sectors).
bool Load(const std::string& atr, std::string* err);
void SetJoystick(int port, uint16_t retropad_bits);   // port 1 or 2: up / down / left / right / fire (B)
void SetKeyboard(bool (*held)(unsigned retrok));      // (F2 / F3 / F4: Start / Select / Option)
void RunFrame();
const lr::Frame& LastFrame();
double Clock();   // in frames
void SetObserver(void (*observer)(double clock), uint16_t sync_pc = 0);
uint32_t SyncCount();
// Drawing for enhanced renderers: the screen with cells swapped (cell = row x 40 + column of the 40-column rows, from
// the display list's first text row -> true and *ch changed).
using CellFn = bool (*)(int cell, uint8_t* ch);
void RenderScreen(lr::Frame& out, CellFn swap);
uint32_t Rgb(int color);   // a GTIA colour register value
// ... and one character of a 40-column row anywhere on the screen area (x, y from kScreenX / kScreenY; its set pixels
// only), in the mode and colours of the scan lines it lands on (ANTIC 4: 4 colours; 2: hi-res).
void DrawGlyph(lr::Frame& out, int x, int y, uint8_t ch);
// As c64lite: a routine whose CPU time doesn't count, the pass clock (fixed or following the game), the pass log.
void SetFreeRoutine(uint16_t pc);
// scale: a pass's share times this (the Game speed setting: 1 / speed - 1.111 = 90%)
void SetPassClock(uint16_t pc, int cycles, bool follow = false, double scale = 1.0);
void SetPassLog(uint16_t pc, void (*log)(uint32_t cpu_cycles, uint32_t frame));
uint8_t Peek(uint16_t addr);   // RAM
const uint8_t* Ram();
uint8_t* RamW();
std::vector<int16_t>& Audio();   // interleaved stereo int16 since the last clear (48 kHz)
bool SaveState(std::vector<uint8_t>& out);
bool LoadState(const std::vector<uint8_t>& in);
void Snapshot(std::vector<uint8_t>& out);
void Restore(const std::vector<uint8_t>& in);
void SetQuiet(bool quiet);
// The hi-res text (ANTIC 2: its luminance is COLPF1's) drawn at this luminance instead (-1: as the register) - for
// a game that cycles COLPF1 (Gridrunner: its status line and title text pulse every frame).
void SetSteadyText(int lum);
void SyncSound();
bool Jammed(uint16_t* pc);
void SetPcProfile(uint64_t* counts);

}  // namespace atarilite
