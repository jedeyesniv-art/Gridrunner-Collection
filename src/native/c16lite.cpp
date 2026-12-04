// c16lite.cpp - see c16lite.h.
#include "c16lite.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>

#include "libretro.h"
#include "m6502.h"

namespace c16lite {

namespace {

// VICE's TED palettes (its internal colour generator, default settings), measured off its own pictures: index =
// luminance x 16 + hue.
const uint32_t kPalPal[128] = {
    0x000000, 0x202020, 0x520C06, 0x00343A, 0x4B005D, 0x004200, 0x180E91, 0x283200, 0x4A1800, 0x3B2500, 0x143C00,
    0x520333, 0x003D0D, 0x051B82, 0x2C0490, 0x024100, 0x000000, 0x303030, 0x621C16, 0x00444A, 0x5B0E6D, 0x055200,
    0x281EA1, 0x384200, 0x5A2800, 0x4B3500, 0x244C00, 0x621343, 0x004D1D, 0x152B92, 0x3C14A0, 0x125100, 0x000000,
    0x404040, 0x722C26, 0x0E545A, 0x6B1E7D, 0x156203, 0x382EB1, 0x485200, 0x6A3800, 0x5B4500, 0x345C00, 0x722353,
    0x0E5D2D, 0x253BA2, 0x4C24B0, 0x226100, 0x000000, 0x505050, 0x823C36, 0x1E646A, 0x7B2E8D, 0x257213, 0x483EC1,
    0x586200, 0x7A480D, 0x6B5500, 0x446C00, 0x823363, 0x1E6D3D, 0x354BB2, 0x5C34C0, 0x327100, 0x000000, 0x787878,
    0xAA645E, 0x468C92, 0xA356B5, 0x4D9A3B, 0x7066E9, 0x808A07, 0xA27035, 0x937D16, 0x6C9408, 0xAA5B8B, 0x469565,
    0x5D73DA, 0x845CE8, 0x5A991A, 0x000000, 0x909090, 0xC27C76, 0x5EA4AA, 0xBB6ECD, 0x65B253, 0x887EFF, 0x98A21F,
    0xBA884D, 0xAB952E, 0x84AC20, 0xC273A3, 0x5EAD7D, 0x758BF2, 0x9C74FF, 0x72B132, 0x000000, 0xC0C0C0, 0xF2ACA6,
    0x8ED4DA, 0xEB9EFD, 0x95E283, 0xB8AEFF, 0xC8D24F, 0xEAB87D, 0xDBC55E, 0xB4DC50, 0xF2A3D3, 0x8EDDAD, 0xA5BBFF,
    0xCCA4FF, 0xA2E162, 0x000000, 0xFFFFFF, 0xFFECE6, 0xCEFFFF, 0xFFDEFF, 0xD5FFC3, 0xF8EEFF, 0xFFFF8F, 0xFFF8BD,
    0xFFFF9E, 0xF4FF90, 0xFFE3FF, 0xCEFFED, 0xE5FBFF, 0xFFE4FF, 0xE2FFA2};
const uint32_t kPalNtsc[128] = {
    0x000000, 0x202020, 0x540F12, 0x00312E, 0x500E23, 0x00321D, 0x15175F, 0x2B2900, 0x541400, 0x451F00, 0x013300,
    0x540F15, 0x003220, 0x002556, 0x410D40, 0x003308, 0x000000, 0x303030, 0x641F22, 0x00413E, 0x601E33, 0x00422D,
    0x25276F, 0x3B3900, 0x64240B, 0x552F00, 0x11430E, 0x641F25, 0x004230, 0x053566, 0x511D50, 0x0A4318, 0x000000,
    0x404040, 0x742F32, 0x0C514E, 0x702E43, 0x10523D, 0x35377F, 0x4B4901, 0x74341B, 0x653F05, 0x21531E, 0x742F35,
    0x0F5240, 0x154576, 0x612D60, 0x1A5328, 0x000000, 0x505050, 0x843F42, 0x1C615E, 0x803E53, 0x20624D, 0x45478F,
    0x5B5911, 0x84442B, 0x754F15, 0x31632E, 0x843F45, 0x1F6250, 0x255586, 0x713D70, 0x2A6338, 0x000000, 0x787878,
    0xAC676A, 0x448986, 0xA8667B, 0x488A75, 0x6D6FB7, 0x838139, 0xAC6C53, 0x9D773D, 0x598B56, 0xAC676D, 0x478A78,
    0x4D7DAE, 0x996598, 0x528B60, 0x000000, 0x909090, 0xC47F82, 0x5CA19E, 0xC07E93, 0x60A28D, 0x8587CF, 0x9B9951,
    0xC4846B, 0xB58F55, 0x71A36E, 0xC47F85, 0x5FA290, 0x6595C6, 0xB17DB0, 0x6AA378, 0x000000, 0xC0C0C0, 0xF4AFB2,
    0x8CD1CE, 0xF0AEC3, 0x90D2BD, 0xB5B7FF, 0xCBC981, 0xF4B49B, 0xE5BF85, 0xA1D39E, 0xF4AFB5, 0x8FD2C0, 0x95C5F6,
    0xE1ADE0, 0x9AD3A8, 0x000000, 0xFFFFFF, 0xFFEFF2, 0xCCFFFF, 0xFFEEFF, 0xD0FFFD, 0xF5F7FF, 0xFFFFC1, 0xFFF4DB,
    0xFFFFC5, 0xE1FFDE, 0xFFEFF5, 0xCFFFFF, 0xD5FFFF, 0xFFEDFF, 0xDAFFE8};

// The registers kept per raster line for the picture: $FF15-$FF19 (the four backgrounds, the border), $FF07.
constexpr uint8_t kLineReg[6] = {0x15, 0x16, 0x17, 0x18, 0x19, 0x07};
constexpr int kMaxLines = 312;

struct State {
  uint8_t ram[65536];
  uint8_t ted[64];          // $FF00.. as written ($FF09 = the flags; the timers' latches are below)
  uint8_t irq;              // $FF09's flags: bit 1 raster, 3 / 4 / 6 timers 1 / 2 / 3
  int32_t timer[3];         // counters (single-clock cycles), counting down
  uint16_t t_start[3];      // the values written ($FF00-$FF05)
  bool t_run[3];
  uint64_t t_frac;          // single-clock ticks owed (CPU cycles x frame ticks, in CPU-cycle units)
  uint8_t kbd_latch;        // $FD30
  uint8_t kbd_val;          // $FF08 as last latched
  bool rom_on;              // $FF3E / $FF3F
  uint8_t line_regs[kMaxLines][6];
  int line_done, last_line;
  uint16_t line_cpu_at[kMaxLines + 1];   // this frame: the CPU cycle each raster line starts at (the TED's steals)
  uint16_t bgw[64], bgw_last[64];
  uint8_t bgv[64], bgv_last[64];   // (the values written)
  int bgw_n, bgw_last_n;
  m6502::Cpu cpu;
  uint8_t joy[3];           // ports 1 / 2: active-high up down left right fire (bits 0-4)
  int cpu_carry;
  uint64_t mt, frame_mt;
  int frame_want;
  bool in_free;
  uint8_t free_sp;
  bool in_irq;
  uint8_t irq_sp;
  bool pass_on, pass_wait;
  uint16_t pass_hist[384];
  int pass_hist_at, pass_hist_n;
  uint32_t pass_hist_sum;
  uint64_t pass_mt;
  int pass_real;
  bool prg_pending;
  uint8_t port_ddr, port_data;   // the 7501's $00 / $01
};
State g;
uint8_t g_basic[0x4000], g_kernal[0x4000];
std::string g_rom_dir;
std::vector<uint8_t> g_prg;
bool (*g_keys)(unsigned) = nullptr;
Timing g_time = kPal;
const uint32_t* g_pal = kPalPal;
uint16_t g_mask = 0x3FFF;
uint64_t* g_pc_profile = nullptr;   // (tests: SetPcProfile)

// ---- the TED's sound (VICE's ted-sound.c, after SDL-YAPE: GPL-2) -------------------------------------------------
// Two square voices (voice 2 or noise), each a 10-bit counter at the double clock / 8 toggling its output when it
// passes 1024 from its register + 1; the 4-bit volume through the chip's levels.
struct TedSound {
  static constexpr int kPrec = 12;
  static constexpr uint32_t kReload = 0x400u << kPrec;
  uint32_t accu[2], reload[2];
  uint8_t sign[2], cached[2];
  uint8_t on[2], noise, digital, volume, lfsr;
  uint8_t data[5];   // $FF0E, $FF0F, $FF10, $FF11, $FF12 (bits 0-1)
  uint32_t step;
};
TedSound g_snd;
const int16_t kVolume[64] = {
    0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0x0000, 0x0000, 0x0000, 0x024a, 0x064a, 0x0a4a, 0x0e4a, 0x124a, 0x164a, 0x1a4a, 0x1e4a, 0x1e4a,
    0x1e4a, 0x1e4a, 0x1e4a, 0x1e4a, 0x1e4a, 0x1e4a, 0x0000, 0x024a, 0x064a, 0x0a4a, 0x0e4a, 0x124a, 0x164a,
    0x1a4a, 0x1e4a, 0x1e4a, 0x1e4a, 0x1e4a, 0x1e4a, 0x1e4a, 0x1e4a, 0x1e4a, 0x0000, 0x0494, 0x0cd4, 0x1596,
    0x1f30, 0x29a2, 0x34ec, 0x410e, 0x4e08, 0x4e08, 0x4e08, 0x4e08, 0x4e08, 0x4e08, 0x4e08, 0x4e08};
constexpr int kRate = 48000;
void SndShift() {
  const uint8_t r = g_snd.lfsr;
  g_snd.lfsr = uint8_t(r << 1 | (((r >> 7) ^ (r >> 5) ^ (r >> 4) ^ (r >> 1)) & 1));
}
void SndInit() {
  std::memset(&g_snd, 0, sizeof g_snd);
  g_snd.lfsr = 0xFF;
  g_snd.step = uint32_t((g_time.clock / 8.0) * double(1 << TedSound::kPrec) / kRate + 0.5);
}
void SndWrite(int reg, uint8_t v) {
  TedSound& s = g_snd;
  auto freq_set = [&](int voice, unsigned freq) {
    if (freq == 0x3FE) {
      s.sign[voice] = voice ? 0x20 : 0x10;
      s.cached[voice] = uint8_t(s.volume | s.on[voice] | (voice ? s.noise >> 1 : 0));
    }
    s.reload[voice] = ((freq + 1) & 0x3FF) << TedSound::kPrec;
  };
  switch (reg) {
    case 0x0E: s.data[0] = v; freq_set(0, unsigned(s.data[0] | s.data[4] << 8)); break;
    case 0x0F: s.data[1] = v; freq_set(1, unsigned(s.data[1] | s.data[2] << 8)); break;
    case 0x10: s.data[2] = v & 3; freq_set(1, unsigned(s.data[1] | s.data[2] << 8)); break;
    case 0x12: s.data[4] = v & 3; freq_set(0, unsigned(s.data[0] | s.data[4] << 8)); break;
    case 0x11:
      s.volume = v & 0x0F;
      s.on[0] = v & 0x10;
      s.on[1] = v & 0x20;
      s.noise = (v & 0x60) == 0x40 ? 0x40 : 0;
      s.digital = v & 0x80;
      if (s.digital) {
        s.sign[0] = 0x10, s.accu[0] = s.reload[0];
        s.sign[1] = 0x20, s.accu[1] = s.reload[1];
        s.lfsr = 0xFF;
      }
      s.cached[0] = uint8_t(s.volume | (s.sign[0] & s.on[0]));
      s.cached[1] = uint8_t(s.volume | (s.sign[1] & s.on[1]) | (((s.lfsr & 1) ? 0x40 : 0) & s.noise) >> 1);
      s.data[3] = v;
      break;
  }
}
int16_t SndSample() {
  TedSound& s = g_snd;
  if (s.digital) return kVolume[s.data[3] & 0x3F];
  for (int v = 0; v < 2; ++v) {
    if ((s.reload[v] & (0x3FFu << TedSound::kPrec)) == (0x3FFu << TedSound::kPrec)) continue;
    if ((s.accu[v] += s.step) >= TedSound::kReload) {
      s.sign[v] ^= v ? 0x20 : 0x10;
      if (v == 0) s.cached[0] = uint8_t(s.volume | (s.sign[0] & s.on[0]));
      else {
        s.cached[1] = uint8_t(s.volume | (s.sign[1] & s.on[1]) | (((s.lfsr & 1) ? 0x40 : 0) & s.noise) >> 1);
        SndShift();
      }
      s.accu[v] = s.reload[v] + (s.accu[v] - TedSound::kReload);
    }
  }
  return kVolume[(s.cached[0] | s.cached[1]) & 0x3F];
}
struct SndWriteAt { uint64_t mt; uint8_t reg, value; };
std::vector<SndWriteAt> g_snd_writes;
double g_snd_carry = 0;   // samples owed

lr::Frame g_frame;
std::vector<int16_t> g_audio;
double g_clock = 0;
bool g_quiet = false;
void (*g_observer)(double) = nullptr;
uint16_t g_sync_pc = 0;
uint32_t g_sync_count = 0;
uint16_t g_free_pc = 0, g_pass_pc = 0, g_log_pc = 0;
int g_pass_cycles = 0;
bool g_pass_follow = false;
double g_pass_scale = 1.0;   // (SetPassClock's scale: the Game speed)
constexpr int kPassHist = 384;
// CPU cycles without a pass: out of the main loop (as c64lite: following - Voidrunner C16 - its own long passes,
// the enemy batch's ~16,000 every 288 passes, go in the share, and the pass exit says when it's out).
constexpr int kPassOut = 16000, kPassOutFollow = 60000;
uint16_t g_pass_exit = 0;
void (*g_log)(uint32_t, uint32_t) = nullptr;
uint32_t g_log_cycles = 0;

int PassShare() {
  if (!g_pass_follow) return int(g_pass_cycles * g_pass_scale + 0.5);
  const uint32_t sum = g.pass_hist_sum + uint32_t(kPassHist - g.pass_hist_n) * uint32_t(g_pass_cycles);
  return int(double(sum) / kPassHist * g_pass_scale);   // (truncated: at 1, exactly as before)
}

// ---- timing: the CPU's share of each raster line ----------------------------------------------------------------
// The TED steals: on the lines it fetches characters (the screen's, 0..203 while it's on) every other cycle of 4..100
// (49 of 114 - the CPU gets 65), on the others its 5 refresh cycles (109 left); and 40 more on each DMA line - as
// VICE (ted-fetch.c): the attributes on lines 0..$CA with (line & 7) == the vertical scroll, the codes on the line
// after (1..$CB) - two a character row. (The line before, as first written, put a DMA line under every other step
// of Voidrunner's 4-line raster chain: its bands came out 6 and 2 lines tall; VICE's are all 4.)
// A DMA line's steal: VICE takes (40 + 3) x 2 double-clock slots from the fetch cycle (ted-fetch.c), on top of
// the fetch line's every other cycle - 44 more than a fetch line, measured (a counting loop, SEI: 2165.32 loops a
// frame NTSC vs VICE's 2165.34; PAL 2844.2 vs 2843.2). 40, as first written, gave the CPU ~200 cycles a frame too
// many (+1.2% NTSC, +0.9% PAL). In play (Enhanced off, frames an enemy step, types 8 / 2): NTSC 4.69 / 4.95 vs
// VICE 4.66 / 4.93 (was 4.45 / 4.82: ~4% fast), PAL 2.56 / 2.61 vs 2.55 / 2.61. (With a raster IRQ chain the loop
// still ran ~0.3% fast - one cycle more an interrupt matched that, but made play ~1% slow: left out.)
constexpr int kDmaSteal = 44;
int LineCpu(int l) {
  const bool on = (g.ted[0x06] & 0x10) != 0;
  int c = (on && l < 0xCC) ? 65 : 109;
  const int ys = g.ted[0x06] & 7;
  if (on && (((l & 7) == ys && l < 0xCB) || ((l & 7) == ((ys + 1) & 7) && l >= 1 && l <= 0xCB))) c -= kDmaSteal;
  return c;
}
void MakeLineTable() {
  int at = 0;
  for (int l = 0; l < g_time.lines; ++l) {
    g.line_cpu_at[l] = uint16_t(at);
    at += LineCpu(l);
  }
  g.line_cpu_at[g_time.lines] = uint16_t(at);
}
int FrameCpu() { return g.line_cpu_at[g_time.lines]; }
// The raster line now (ahead: so many CPU cycles on - a load reads on its last cycle).
int RasterLine(int ahead = 0) {
  const int e = int(g.mt - g.frame_mt) + ahead;
  const uint16_t* s = g.line_cpu_at;
  const int l = int(std::upper_bound(s, s + g_time.lines, uint16_t(std::clamp(e, 0, 65535))) - s) - 1;
  return std::clamp(l, 0, g_time.lines - 1);
}

// ---- the timers (single clock = the double clock / 2) -----------------------------------------------------------
void TimersTick(int n) {
  static const uint8_t bit[3] = {0x08, 0x10, 0x40};
  for (int t = 0; t < 3; ++t) {
    if (!g.t_run[t]) continue;
    g.timer[t] -= n;
    while (g.timer[t] <= 0) {
      g.irq |= bit[t];
      // timer 1 reloads its start value; 2 and 3 run on from $FFFF
      g.timer[t] += t == 0 ? (g.t_start[0] ? g.t_start[0] : 65536) : 65536;
    }
  }
}
bool IrqLine() { return (g.irq & g.ted[0x0A] & 0x5A) != 0; }

// ---- keyboard + joysticks --------------------------------------------------------------------------------------
// kMatrix[$FD30 bit][$FF08 bit] (RETROK codes, 0: none) - the Plus/4 / C16 matrix.
const unsigned kMatrix[8][8] = {
    {RETROK_BACKSPACE, RETROK_RETURN, '\\', RETROK_F7, RETROK_F1, RETROK_F2, RETROK_F3, '@'},
    {'3', 'w', 'a', '4', 'z', 's', 'e', RETROK_LSHIFT},
    {'5', 'r', 'd', '6', 'c', 'f', 't', 'x'},
    {'7', 'y', 'g', '8', 'b', 'h', 'u', 'v'},
    {'9', 'i', 'j', '0', 'm', 'k', 'o', 'n'},
    {RETROK_DOWN, 'p', 'l', RETROK_UP, '.', ';', '-', ','},
    {RETROK_LEFT, '*', '\'', RETROK_RIGHT, RETROK_ESCAPE, '=', '+', '/'},
    {'1', RETROK_HOME, RETROK_LCTRL, '2', RETROK_SPACE, RETROK_TAB, 'q', RETROK_END}};
void LatchKeys(uint8_t sel) {   // a write to $FF08: the rows of the columns $FD30 picks, the joysticks $FF08 picks
  uint8_t v = 0xFF;
  if (g_keys)
    for (int c = 0; c < 8; ++c)
      if (!(g.kbd_latch >> c & 1))
        for (int r = 0; r < 8; ++r)
          if (kMatrix[c][r] && g_keys(kMatrix[c][r])) v &= uint8_t(~(1 << r));
  if (!(sel & 4)) {   // joystick 1: directions on bits 0-3, fire bit 6
    v &= uint8_t(~(g.joy[1] & 15));
    if (g.joy[1] & 16) v &= uint8_t(~0x40);
  }
  if (!(sel & 2)) {   // joystick 2: fire bit 7
    v &= uint8_t(~(g.joy[2] & 15));
    if (g.joy[2] & 16) v &= uint8_t(~0x80);
  }
  g.kbd_val = v;
}

// ---- the bus ------------------------------------------------------------------------------------------------------
void FillLines(int to) {
  to = std::min(to, g_time.lines - 1);
  for (int l = g.line_done + 1; l <= to; ++l)
    for (int k = 0; k < 6; ++k) g.line_regs[l][k] = g.ted[kLineReg[k]];
  g.line_done = std::max(g.line_done, to);
}

uint8_t TedRead(int r) {
  switch (r) {
    case 0x00: case 0x02: case 0x04: return uint8_t(g.timer[r / 2]);
    case 0x01: case 0x03: case 0x05: return uint8_t(g.timer[r / 2] >> 8);
    case 0x08: return g.kbd_val;
    case 0x09: return uint8_t(g.irq | 0x25 | (IrqLine() ? 0x80 : 0));
    case 0x0A: return uint8_t((g.ted[0x0A] & 0x5F) | 0xA0);
    case 0x0C: return uint8_t(g.ted[0x0C] | 0xFC);
    case 0x10: return uint8_t((g.ted[0x10] & 3) | 0xC0);
    case 0x12: return uint8_t(g.ted[0x12] | 0xC0);
    case 0x13: return uint8_t((g.ted[0x13] & 0xFE) | (g.rom_on ? 1 : 0));
    case 0x15: case 0x16: case 0x17: case 0x18: case 0x19: return uint8_t(g.ted[r] | 0x80);
    case 0x1C: return uint8_t((RasterLine(3) >> 8) | 0xFE);
    case 0x1D: return uint8_t(RasterLine(3));
    case 0x1E: return 0;
    case 0x1F: return uint8_t(0x80 | ((RasterLine(3) - (g.ted[0x06] & 7)) & 7));
  }
  return r < 0x20 ? g.ted[r] : 0xFF;
}
void TedWrite(int r, uint8_t v) {
  switch (r) {
    case 0x00: case 0x02: case 0x04: {   // a start value's low byte: the timer stops, loaded
      const int t = r / 2;
      g.t_start[t] = uint16_t((g.t_start[t] & 0xFF00) | v);
      g.timer[t] = g.t_start[t];
      g.t_run[t] = false;
      return;
    }
    case 0x01: case 0x03: case 0x05: {   // its high byte: loaded and running
      const int t = r / 2;
      g.t_start[t] = uint16_t((g.t_start[t] & 0xFF) | v << 8);
      g.timer[t] = g.t_start[t] ? g.t_start[t] : 65536;
      g.t_run[t] = true;
      return;
    }
    case 0x08: LatchKeys(v); return;
    case 0x09: g.irq &= uint8_t(~(v & 0x5E)); return;   // (acknowledged)
    case 0x0A: g.ted[0x0A] = v & 0x5F; return;
    case 0x0E: case 0x0F: case 0x10: case 0x11: case 0x12:
      if (!g_quiet) g_snd_writes.push_back({g.mt, uint8_t(r), v});
      break;
    case 0x15: case 0x16: case 0x17: case 0x18: case 0x19: case 0x07:
      FillLines(RasterLine() - 1);   // (from this line on)
      if (r == 0x15 && g.bgw_n < 64) g.bgv[g.bgw_n] = v, g.bgw[g.bgw_n++] = uint16_t(RasterLine());
      break;
    case 0x1A: case 0x1B: case 0x1C: case 0x1D: case 0x1E: case 0x1F: break;
  }
  if (r < 0x20) g.ted[r] = v;
  if (r == 0x3E) g.rom_on = true;
  if (r == 0x3F) g.rom_on = false;
}

uint8_t Read(void*, uint16_t a) {
  if (a < 2) return a == 0 ? g.port_ddr : uint8_t((g.port_data & g.port_ddr) | (0xFF & ~g.port_ddr));
  if (a >= 0xFF00 && a < 0xFF20) return TedRead(a & 0x1F);
  if (a >= 0xFD00 && a < 0xFF00) {
    if (a >= 0xFD30 && a < 0xFD40) return g.kbd_latch;
    return g.rom_on ? g_kernal[a - 0xC000] : g.ram[a & g_mask];   // (nothing else on a C16)
  }
  if (a >= 0x8000 && g.rom_on) return a < 0xC000 ? g_basic[a - 0x8000] : g_kernal[a - 0xC000];
  return g.ram[a & g_mask];
}

void Write(void*, uint16_t a, uint8_t v) {
  if (a < 2) {
    if (a == 0) g.port_ddr = v; else g.port_data = v;
    return;
  }
  if (a >= 0xFF00 && a < 0xFF40) {
    TedWrite(a & 0x3F, v);
    if (a < 0xFF20) return;
  } else if (a >= 0xFD00 && a < 0xFF00) {
    if (a >= 0xFD30 && a < 0xFD40) g.kbd_latch = v;
    return;   // ($FDD0: the function ROMs' select - none on a C16)
  }
  g.ram[a & g_mask] = v;   // (under the ROMs too)
}

const m6502::Bus kBus{nullptr, Read, Write};

// BASIC waits for a line: the warm start's IMAIN vector ($0302) - there the program goes in and RUN is typed.
uint16_t MainVector() { return uint16_t(g.ram[0x0302] | g.ram[0x0303] << 8); }
void InjectProgram() {
  g.prg_pending = false;
  const uint16_t at = uint16_t(g_prg[0] | g_prg[1] << 8), end = uint16_t(at + g_prg.size() - 2);
  for (size_t i = 2; i < g_prg.size(); ++i) g.ram[uint16_t(at + i - 2) & g_mask] = g_prg[i];
  // (BASIC's variable pointers, and the KERNAL LOAD's end address $9D / $9E - Matrix's relocator copies down from it)
  for (int p : {0x2D, 0x2F, 0x31, 0x9D}) { g.ram[p] = uint8_t(end); g.ram[p + 1] = uint8_t(end >> 8); }
  const char run[] = {'R', 'U', 'N', 13};
  for (int i = 0; i < 4; ++i) g.ram[0x0527 + i] = uint8_t(run[i]);   // (the keyboard buffer, its count at $EF)
  g.ram[0xEF] = 4;
}

// ---- the picture --------------------------------------------------------------------------------------------------
// What the TED reads for characters: RAM, or the KERNAL ROM's character set ($FF12 bit 2).
uint8_t CharByte(uint16_t addr) {
  if (g.ted[0x12] & 4) return addr >= 0xC000 ? g_kernal[addr - 0xC000] : (addr >= 0x8000 ? g_basic[addr - 0x8000] : 0);
  return g.ram[addr & g_mask];
}
uint16_t ScreenBase() { return uint16_t((g.ted[0x14] & 0xF8) << 8); }   // colours; the codes $400 on
uint16_t CharBase() { return uint16_t((g.ted[0x13] & 0xFC) << 8); }

const uint8_t* RowRegs(int py) {
  static uint8_t now[6];
  const int line = py + kTopLine;
  if (g.line_done >= g_time.lines - 1 && line >= 0 && line < g_time.lines) return g.line_regs[line];
  for (int k = 0; k < 6; ++k) now[k] = g.ted[kLineReg[k]];
  return now;
}

// One character's 8 pixels of row y (reverse: the TED's 128-character mode shows codes 128-255 inverted - but not in
// multicolour mode, hi-res characters there too: the code's top bit is just dropped (VICE ted-draw.c _draw_mc_text;
// Voidrunner's ships, $E0+, are arrows, not boxes with arrows cut out)).
uint8_t GlyphBits(uint8_t ch, int y, uint8_t ff07) {
  const bool rev = !(ff07 & 0x80) && !(ff07 & 0x10) && (ch & 0x80);
  const uint8_t c = (ff07 & 0x80) ? ch : uint8_t(ch & 0x7F);
  const uint8_t b = CharByte(uint16_t(CharBase() + c * 8 + y));
  return rev ? uint8_t(~b) : b;
}

void RenderInto(lr::Frame& out, CellFn swap, BgFn bgfn) {
  out.width = kPicW;
  out.height = kPicH;
  out.pixels.resize(size_t(kPicW) * kPicH);
  static uint8_t cell_ch[1000], cell_cl[1000];
  const uint16_t base = ScreenBase();
  for (int c = 0; c < 1000; ++c) {
    cell_cl[c] = g.ram[uint16_t(base + c) & g_mask];
    cell_ch[c] = g.ram[uint16_t(base + 0x400 + c) & g_mask];
    if (swap) swap(c, &cell_ch[c], &cell_cl[c]);
  }
  const bool screen_on = (g.ted[0x06] & 0x10) != 0;
  for (int py = 0; py < kPicH; ++py) {
    const uint8_t* r = RowRegs(py);   // $FF15 $FF16 $FF17 $FF18 $FF19 $FF07
    uint32_t* row_px = &out.pixels[size_t(py) * kPicW];
    std::fill(row_px, row_px + kPicW, g_pal[r[4] & 0x7F]);
    const int sy = py - kScreenY;
    if (!screen_on || sy < 0 || sy >= 200) continue;
    const bool multi = (r[5] & 0x10) != 0;
    uint32_t bg = g_pal[r[0] & 0x7F];
    if (bgfn) bgfn(py + kTopLine, &bg);
    const uint32_t bg1 = g_pal[r[1] & 0x7F], bg2 = g_pal[r[2] & 0x7F];
    const int row = sy / 8, y = sy % 8;
    for (int col = 0; col < 40; ++col) {
      const uint8_t ch = cell_ch[row * 40 + col], cl = cell_cl[row * 40 + col];
      uint32_t* px = row_px + kScreenX + col * 8;
      if (multi && (cl & 8)) {
        const uint8_t bits = CharByte(uint16_t(CharBase() + ((r[5] & 0x80) ? ch : (ch & 0x7F)) * 8 + y));
        const uint32_t pal[4] = {bg, bg1, bg2, g_pal[cl & 0x77]};
        for (int x = 0; x < 8; x += 2) px[x] = px[x + 1] = pal[(bits >> (6 - x)) & 3];
      } else {
        const uint8_t bits = GlyphBits(ch, y, r[5]);
        const uint32_t fg = g_pal[cl & 0x7F];
        for (int x = 0; x < 8; ++x) px[x] = (bits & (0x80 >> x)) ? fg : bg;
      }
    }
  }
}
void Render() { RenderInto(g_frame, nullptr, nullptr); }

bool ReadFile(const std::string& path, std::vector<uint8_t>* d) {
  std::ifstream f(path, std::ios::binary);
  if (!f) return false;
  d->assign(std::istreambuf_iterator<char>(f), {});
  return true;
}
bool LoadRoms(std::string* err) {
  const bool ntsc = g_time.lines == kNtsc.lines;
  struct { const char* name; uint8_t* to; } roms[] = {
      {ntsc ? "kernal-318005-05.bin" : "kernal-318004-05.bin", g_kernal}, {"basic-318006-01.bin", g_basic}};
  for (auto& r : roms) {
    std::vector<uint8_t> d;
    const std::string p = g_rom_dir + "/" + r.name;
    if (!ReadFile(p, &d) || d.size() != 0x4000) { *err = "can't read the C16 ROM " + p; return false; }
    std::memcpy(r.to, d.data(), 0x4000);
  }
  return true;
}

}  // namespace

void SetRomDir(const std::string& dir) { g_rom_dir = dir; }
void SetNtsc(bool ntsc) {
  g_time = ntsc ? kNtsc : kPal;
  g_pal = ntsc ? kPalNtsc : kPalPal;
}
void SetRam64K(bool plus4) { g_mask = plus4 ? 0xFFFF : 0x3FFF; }
const Timing& Time() { return g_time; }
int FrameCpuCycles() {
  MakeLineTable();
  return FrameCpu();
}

bool Load(const std::string& prg, std::string* err) {
  if (!LoadRoms(err)) return false;
  std::vector<uint8_t> d;
  if (!ReadFile(prg, &d) || d.size() < 3) { *err = "can't read " + prg; return false; }
  if (d.size() >= 0x60 && std::memcmp(d.data(), "C64", 3) == 0) {   // a T64 tape image: its first program
    const uint8_t* e = &d[0x40];
    const uint16_t s0 = uint16_t(e[2] | e[3] << 8), e0 = uint16_t(e[4] | e[5] << 8);
    const size_t off = size_t(e[8] | e[9] << 8 | e[10] << 16), len = size_t(uint16_t(e0 - s0));
    if (off + len > d.size() || len == 0) { *err = prg + ": a T64 with no program"; return false; }
    std::vector<uint8_t> p = {uint8_t(s0), uint8_t(s0 >> 8)};
    p.insert(p.end(), d.begin() + long(off), d.begin() + long(off + len));
    d.swap(p);
  }
  const uint16_t at = uint16_t(d[0] | d[1] << 8);
  if (at + d.size() - 2 > size_t(g_mask) + 1) { *err = prg + " doesn't fit in memory"; return false; }
  std::memset(&g, 0, sizeof g);
  g.rom_on = true;
  g.port_ddr = 0x0F;
  g.port_data = 0xC8;
  g.kbd_latch = g.kbd_val = 0xFF;
  g.ted[0x06] = 0x1B;
  g.last_line = -1;
  g_prg = d;
  g.prg_pending = true;
  g_clock = 0;
  g_audio.clear();
  g_snd_writes.clear();
  SndInit();
  m6502::Reset(g.cpu, kBus);
  // The boot to READY, the program put in and RUN: unseen and silent, as VICE's autostart warps through it - until
  // the game's own code runs (the CPU out of the ROMs at a frame's end).
  const bool quiet = g_quiet;
  g_quiet = true;
  int f = 0;
  for (; f < 900 && (g.prg_pending || g.cpu.pc >= 0x8000) && !g.cpu.jammed; ++f) RunFrame();
  if (g.cpu.jammed || f == 900)
    std::fprintf(stderr, "c16lite: %s at $%04X after %d frames\n", g.cpu.jammed ? "CPU jammed" : "program not started",
                 g.cpu.pc, f);
  g_quiet = quiet;
  SndInit();
  SyncSound();
  Render();
  return true;
}

void SetJoystick(int port, uint16_t b) {
  uint8_t v = 0;
  if (b & (1u << lr::UP)) v |= 1;
  if (b & (1u << lr::DOWN)) v |= 2;
  if (b & (1u << lr::LEFT)) v |= 4;
  if (b & (1u << lr::RIGHT)) v |= 8;
  if (b & (1u << lr::B)) v |= 16;
  if (port >= 1 && port <= 2) g.joy[port] = v;
}
void SetKeyboard(bool (*held)(unsigned)) { g_keys = held; }

void (*g_frame_hook)() = nullptr;
// An undone call (SetUndoCall): its ranges kept when the CPU reaches `call` on a frame that says so, put back when it
// reaches `ret`. In the run-ahead snapshots (not the save states: they keep their size).
struct UndoCall {
  uint16_t call = 0, ret = 0;
  uint16_t lo[4] = {}, hi[4] = {};
  int n = 0;
};
UndoCall g_undo;
struct UndoState {
  bool frame = false, armed = false;
  uint8_t buf[2048] = {};
};
UndoState g_undo_st;
void UndoAt(uint16_t pc) {
  if (pc == g_undo.call && g_undo_st.frame && !g_undo_st.armed) {
    size_t at = 0;
    for (int k = 0; k < g_undo.n; ++k)
      for (uint32_t a = g_undo.lo[k]; a <= g_undo.hi[k] && at < sizeof g_undo_st.buf; ++a)
        g_undo_st.buf[at++] = g.ram[a & g_mask];
    g_undo_st.armed = true;
  } else if (pc == g_undo.ret && g_undo_st.armed) {
    size_t at = 0;
    for (int k = 0; k < g_undo.n; ++k)
      for (uint32_t a = g_undo.lo[k]; a <= g_undo.hi[k] && at < sizeof g_undo_st.buf; ++a)
        g.ram[a & g_mask] = g_undo_st.buf[at++];
    g_undo_st.armed = false;
  }
}
void RunFrame() {
  if (g_frame_hook) g_frame_hook();
  MakeLineTable();
  const int frame_cpu = FrameCpu(), frame_ticks = g_time.FrameTicks();
  const int want = frame_cpu - g.cpu_carry;
  const uint64_t start = g.mt;
  g.frame_mt = g.mt;
  g.line_done = -1;
  g.frame_want = want;
  g.bgw_n = 0;
  const double base = g_clock;
  int ran = 0, slice = 0, free_run = 0;
  auto advance = [&](int cycles) {   // machine time: the timers (single clock: the frame's ticks / 2), the raster
    if (cycles <= 0) return;
    g.mt += uint64_t(cycles);
    ran += cycles;
    slice += cycles;
    g.t_frac += uint64_t(cycles) * uint64_t(frame_ticks);
    const uint64_t per = uint64_t(frame_cpu) * 2;
    const int ticks = int(g.t_frac / per);
    g.t_frac %= per;
    if (ticks) TimersTick(ticks);
    const int line = RasterLine();
    if (line != g.last_line) {   // the raster passed the compare line
      const int cmp = g.ted[0x0B] | (g.ted[0x0A] & 1) << 8;
      const bool passed = line > g.last_line ? (cmp > g.last_line && cmp <= line) : (cmp > g.last_line || cmp <= line);
      if (passed) g.irq |= 0x02;
      g.last_line = line;
    }
  };
  if (g.cpu.jammed) {   // (once: an opcode our 6502 hasn't - the address and the byte)
    static uint16_t told = 0;
    if (told != g.cpu.pc + 1u)
      std::fprintf(stderr, "c16lite: CPU jammed at $%04X (opcode $%02X)\n", g.cpu.pc, Read(nullptr, g.cpu.pc));
    told = uint16_t(g.cpu.pc + 1);
  }
  while (ran < want && !g.cpu.jammed) {
    if (g.prg_pending && g.cpu.pc == MainVector() && g.cpu.pc >= 0x8000) InjectProgram();
    g.cpu.irq_line = IrqLine();
    const bool takes_irq = !g.in_irq && g.cpu.irq_line && !(g.cpu.p & 0x04);
    if (g.pass_wait && !g.in_irq && !takes_irq) {
      const uint64_t to = g.pass_mt + uint64_t(PassShare());
      if (to > g.mt) {
        advance(int(std::min<uint64_t>(to - g.mt, 4)));
        continue;
      }
      g.pass_wait = false;
      g.pass_on = true;
      g.pass_mt = g.mt;
      g.pass_real = 0;
    }
    const bool was_irq = g.in_irq;
    const uint16_t step_pc = g.cpu.pc;
    if (g_undo.call && !takes_irq) UndoAt(step_pc);
    const int n = m6502::Step(g.cpu, kBus);
    if (g_pc_profile) g_pc_profile[(was_irq || takes_irq ? 0x10000u : 0u) + step_pc] += uint64_t(n);
    if (takes_irq) {
      g.in_irq = true;
      g.irq_sp = g.cpu.s;
    }
    if (g_log_pc && !g.in_irq) {
      if (!g.in_free) g_log_cycles += uint32_t(n);
      if (g.cpu.pc == g_log_pc) { g_log(g_log_cycles, uint32_t(base)); g_log_cycles = 0; }
    }
    if (g.in_free) {
      free_run += n;
      if (g.cpu.s > g.free_sp || free_run > 4 * frame_cpu) g.in_free = false;
      if (g.in_irq && g.cpu.s > g.irq_sp) g.in_irq = false;
      continue;
    }
    int d = n;
    if (g_pass_pc && g.pass_on && !g.in_irq) {
      g.pass_real += n;
      if (g.pass_real > (g_pass_follow ? kPassOutFollow : kPassOut)) {
        g.pass_on = false;
      } else {
        const uint64_t to = g.pass_mt + uint64_t(std::min(g.pass_real, PassShare()));
        d = int(to > g.mt ? to - g.mt : 0);
      }
    }
    advance(d);
    if (g_pass_exit && g.pass_on && !g.in_irq && g.cpu.pc == g_pass_exit) g.pass_on = false;   // (out of the loop)
    if (g.in_irq) {
      if (g.cpu.s > g.irq_sp) g.in_irq = false;
      if (g.pass_on) g.pass_mt += uint64_t(d);
    }
    if (g_pass_pc && !g.in_irq && !was_irq && !takes_irq && g.cpu.pc == g_pass_pc && !g.pass_wait) {
      if (g.pass_on) {
        g.pass_wait = true;
        if (g_pass_follow) {
          uint16_t& h = g.pass_hist[g.pass_hist_at];
          if (g.pass_hist_n == kPassHist) g.pass_hist_sum -= h;
          else ++g.pass_hist_n;
          h = uint16_t(g.pass_real);
          g.pass_hist_sum += h;
          g.pass_hist_at = (g.pass_hist_at + 1) % kPassHist;
        }
      } else {
        g.pass_on = true;
        g.pass_mt = g.mt;
        g.pass_real = 0;
      }
    }
    if (g_free_pc && g.cpu.pc == g_free_pc) {
      g.in_free = true;
      g.free_sp = g.cpu.s;
      free_run = 0;
    }
    if (g_observer && (g_sync_pc ? g.cpu.pc == g_sync_pc && !was_irq : slice >= 256)) {
      slice = 0;
      ++g_sync_count;
      g_observer(base + std::min(1.0, double(ran) / want));
    } else if (!g_observer && g_sync_pc && g.cpu.pc == g_sync_pc && !was_irq) {
      ++g_sync_count;
    }
  }
  if (g_observer && !g_sync_pc) g_observer(base + 1.0);
  FillLines(g_time.lines - 1);
  std::memcpy(g.bgw_last, g.bgw, sizeof g.bgw);
  std::memcpy(g.bgv_last, g.bgv, sizeof g.bgv);
  g.bgw_last_n = g.bgw_n;
  g_clock = base + 1;
  g.cpu_carry = ran - want;
  if (g_quiet) {
    g_snd_writes.clear();
    Render();
    return;
  }
  // The sound: each register write at its share of the frame's real time, the samples the frame's time makes.
  const double samples = kRate / g_time.Fps() + g_snd_carry;
  const int count = int(samples);
  g_snd_carry = samples - count;
  size_t wi = 0;
  for (int k = 0; k < count; ++k) {
    const double t = double(k) / count;   // this sample's place in the frame
    while (wi < g_snd_writes.size() &&
           (ran > 0 ? double(g_snd_writes[wi].mt - start) / ran : 0.0) <= t) {
      SndWrite(g_snd_writes[wi].reg, g_snd_writes[wi].value);
      ++wi;
    }
    // (x0.414: VICE's level - its emulated C16 peaks at 8271 where the TED's full scale is 19976)
    const int16_t v = int16_t(SndSample() * 0.414f);
    g_audio.push_back(v);
    g_audio.push_back(v);
  }
  for (; wi < g_snd_writes.size(); ++wi) SndWrite(g_snd_writes[wi].reg, g_snd_writes[wi].value);
  g_snd_writes.clear();
  Render();
}

void SetFreeRoutine(uint16_t pc) { g_free_pc = pc; }
void SetPassClock(uint16_t pc, int cycles, bool follow, double scale) {
  g_pass_scale = scale;
  if (pc != g_pass_pc) g.pass_on = g.pass_wait = false;
  g_pass_pc = pc;
  g_pass_cycles = cycles;
  g_pass_follow = follow;
}
void SetPassExit(uint16_t pc) { g_pass_exit = pc; }
void SetFrameHook(void (*hook)()) { g_frame_hook = hook; }
void SetUndoCall(uint16_t call, uint16_t ret, const uint16_t (*ranges)[2], int n) {
  g_undo = UndoCall{};
  g_undo.call = call;
  g_undo.ret = ret;
  for (int k = 0; k < n && k < 4; ++k) g_undo.lo[k] = ranges[k][0], g_undo.hi[k] = ranges[k][1], ++g_undo.n;
  if (!call) g_undo_st = UndoState{};
}
void SetUndoFrame(bool undo) { g_undo_st.frame = undo; }
void SetPassLog(uint16_t pc, void (*log)(uint32_t, uint32_t)) {
  g_log_pc = log ? pc : 0;
  g_log = log;
  g_log_cycles = 0;
}
double Clock() { return g_clock; }
uint32_t SyncCount() { return g_sync_count; }
void SetObserver(void (*observer)(double), uint16_t sync_pc) {
  g_observer = observer;
  g_sync_pc = sync_pc;
}
void RenderScreen(lr::Frame& out, CellFn swap, BgFn bg) { RenderInto(out, swap, bg); }
int BgWriteLines(const uint16_t** lines, const uint8_t** values) {
  *lines = g.bgw_last;
  if (values) *values = g.bgv_last;
  return g.bgw_last_n;
}
uint32_t Rgb(int color) { return g_pal[color & 0x7F]; }
// (decoded with the registers of the line it lands on, as RenderInto: the current $FF07 is whatever the raster chain
// left at the frame's end - its 128-character mode showed the ship's $E0+ characters inverted)
void DrawGlyph(lr::Frame& out, int x0, int y0, uint8_t ch, uint8_t cl) {
  for (int y = 0; y < 8; ++y) {
    const int py = kScreenY + y0 + y;
    if (py < 0 || py >= int(out.height)) continue;
    const uint8_t* r = RowRegs(py);   // $FF15 $FF16 $FF17 $FF18 $FF19 $FF07
    const uint8_t ff07 = r[5];
    const bool multi = (ff07 & 0x10) && (cl & 8);
    const uint32_t pal[4] = {0, g_pal[r[1] & 0x7F], g_pal[r[2] & 0x7F], g_pal[cl & 0x77]};
    const uint8_t bits = multi ? CharByte(uint16_t(CharBase() + ((ff07 & 0x80) ? ch : (ch & 0x7F)) * 8 + y))
                               : GlyphBits(ch, y, ff07);
    for (int x = 0; x < 8; ++x) {
      const int px = kScreenX + x0 + x;
      if (px < 0 || px >= int(out.width)) continue;
      if (multi) {
        const int v = (bits >> (6 - (x & ~1))) & 3;
        if (v) out.pixels[size_t(py) * out.width + px] = pal[v];
      } else if (bits & (0x80 >> x)) {
        out.pixels[size_t(py) * out.width + px] = g_pal[cl & 0x7F];
      }
    }
  }
}
void DrawGlyphFine(lr::Frame& out, float x0, float y0, uint8_t ch, uint8_t cl) {
  const int S = int(std::max(1u, out.scale)), W = int(out.width), H = int(out.height);
  // (the glyph's fine origin, rounded once: every machine pixel of it S fine ones; each row decoded with the
  // registers of the picture row its top lands on)
  const int fx0 = int(std::lround((kScreenX + double(x0)) * S)), fy0 = int(std::lround((kScreenY + double(y0)) * S));
  for (int y = 0; y < 8; ++y) {
    const int prow = std::clamp((fy0 + y * S) / S, 0, kPicH - 1);
    const uint8_t* r = RowRegs(prow);   // $FF15 $FF16 $FF17 $FF18 $FF19 $FF07
    const uint8_t ff07 = r[5];
    const bool multi = (ff07 & 0x10) && (cl & 8);
    const uint32_t pal[4] = {0, g_pal[r[1] & 0x7F], g_pal[r[2] & 0x7F], g_pal[cl & 0x77]};
    const uint8_t bits = multi ? CharByte(uint16_t(CharBase() + ((ff07 & 0x80) ? ch : (ch & 0x7F)) * 8 + y))
                               : GlyphBits(ch, y, ff07);
    if (!bits) continue;
    for (int x = 0; x < 8; ++x) {
      uint32_t c = 0;
      if (multi) {
        const int v = (bits >> (6 - (x & ~1))) & 3;
        if (!v) continue;
        c = pal[v];
      } else {
        if (!(bits & (0x80 >> x))) continue;
        c = g_pal[cl & 0x7F];
      }
      for (int sy = 0; sy < S; ++sy) {
        const int py = fy0 + y * S + sy;
        if (py < 0 || py >= H) continue;
        for (int sx = 0; sx < S; ++sx) {
          const int px = fx0 + x * S + sx;
          if (px >= 0 && px < W) out.pixels[size_t(py) * W + px] = c;
        }
      }
    }
  }
}
uint8_t RowReg(int py, int k) { return RowRegs(std::clamp(py, 0, kPicH - 1))[k]; }
const lr::Frame& LastFrame() { return g_frame; }
uint8_t Peek(uint16_t a) { return g.ram[a & g_mask]; }
const uint8_t* Ram() {
  if (g_mask != 0xFFFF)   // (a C16: the 16K seen through the whole map)
    for (int k = 1; k < 4; ++k) std::memcpy(g.ram + k * 0x4000, g.ram, 0x4000);
  return g.ram;
}
uint8_t* RamW() { return g.ram; }
uint16_t RamMask() { return g_mask; }
std::vector<int16_t>& Audio() { return g_audio; }

bool SaveState(std::vector<uint8_t>& out) {
  out.assign(reinterpret_cast<const uint8_t*>(&g), reinterpret_cast<const uint8_t*>(&g) + sizeof g);
  return true;
}
// (+ the pass count: the views time steps by it - without it run-ahead's frames counted into the real ones')
void Snapshot(std::vector<uint8_t>& out) {
  out.resize(sizeof g + sizeof g_clock + sizeof g_undo_st + sizeof g_sync_count);
  std::memcpy(out.data(), &g, sizeof g);
  std::memcpy(out.data() + sizeof g, &g_clock, sizeof g_clock);
  std::memcpy(out.data() + sizeof g + sizeof g_clock, &g_undo_st, sizeof g_undo_st);
  std::memcpy(out.data() + sizeof g + sizeof g_clock + sizeof g_undo_st, &g_sync_count, sizeof g_sync_count);
}
void Restore(const std::vector<uint8_t>& in) {
  if (in.size() != sizeof g + sizeof g_clock + sizeof g_undo_st + sizeof g_sync_count) return;
  std::memcpy(&g, in.data(), sizeof g);
  std::memcpy(&g_clock, in.data() + sizeof g, sizeof g_clock);
  std::memcpy(&g_undo_st, in.data() + sizeof g + sizeof g_clock, sizeof g_undo_st);
  std::memcpy(&g_sync_count, in.data() + sizeof g + sizeof g_clock + sizeof g_undo_st, sizeof g_sync_count);
}
void SetQuiet(bool quiet) { g_quiet = quiet; }
void SyncSound() {
  for (int r = 0x0E; r <= 0x12; ++r) SndWrite(r, r == 0x10 ? g.ted[0x10] : g.ted[r]);
  SndWrite(0x11, g.ted[0x11]);
}
bool LoadState(const std::vector<uint8_t>& in) {
  if (in.size() != sizeof g) return false;
  std::memcpy(&g, in.data(), sizeof g);
  SndInit();
  SyncSound();
  Render();
  return true;
}
void SetPcProfile(uint64_t* counts) { g_pc_profile = counts; }
bool Jammed(uint16_t* pc) {
  if (pc) *pc = g.cpu.pc;
  return g.cpu.jammed;
}

}  // namespace c16lite
