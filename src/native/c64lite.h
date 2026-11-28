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

constexpr double kClock = 985248.0;          // PAL CPU clock (Hz)
constexpr int kCyclesPerFrame = 19656;       // 312 x 63
constexpr int kCpuCyclesPerFrame = 18656;    // minus the bad lines (25 x 40)
constexpr double kFps = kClock / kCyclesPerFrame;   // 50.125
constexpr int kIrqPeriod = 16421;            // the KERNAL's CIA 1 timer A (PAL: $4025 + 1)
constexpr int kIrqCycles = 281;              // what one KERNAL IRQ costs the game (measured against VICE)

// The picture: the PAL visible area, 384 x 272 (the 320 x 200 screen and its border).
constexpr int kPicW = 384, kPicH = 272, kScreenX = 32, kScreenY = 36;

// Loads a .prg (its load address in the first two bytes) and starts it at `start` (0: the SYS address of its BASIC
// stub).
bool Load(const std::string& prg, uint16_t start, std::string* err);
void SetJoystick(int port, uint16_t retropad_bits);   // port 1 or 2: up / down / left / right / fire (B)
void SetKeyboard(bool (*held)(unsigned retrok));      // the keys the game scans ($C5 = the last key, KERNAL codes)
void RunFrame();                                      // one PAL frame of CPU time, then the picture
const lr::Frame& LastFrame();
uint8_t Peek(uint16_t addr);
const uint8_t* Ram();                                 // the 64K (screen at $0400, colours at $D800)
std::vector<int16_t>& Audio();                        // interleaved stereo int16 since the last clear (48 kHz)
bool SaveState(std::vector<uint8_t>& out);
bool LoadState(const std::vector<uint8_t>& in);
bool Jammed(uint16_t* pc);                            // the CPU met an undocumented opcode (an error)

// The C64's colours (VICE's "Pepto" PAL palette), XRGB8888.
extern const uint32_t kPalette[16];

}  // namespace c64lite
