// c64lite.cpp - see c64lite.h.
#include "c64lite.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>

#include "libretro.h"
#include "m6502.h"
#include "sid.h"   // reSID (third_party/resid)

namespace c64lite {

// VICE's "pepto-pal" palette.
const uint32_t kPalette[16] = {0x000000, 0xFFFFFF, 0x68372B, 0x70A4B2, 0x6F3D86, 0x588D43, 0x352879, 0xB8C76F,
                               0x6F4F25, 0x433900, 0x9A6759, 0x444444, 0x6C6C6C, 0x9AD284, 0x6C5EB5, 0x959595};

namespace {

// A 6526 CIA: the ports, timers A and B (one-shot / continuous, counting the clock), the interrupt flags and mask.
// (No TOD clock, no serial port: the KERNAL's IRQ and our games don't use them.)
struct Cia {
  uint8_t pra, prb, ddra, ddrb, cra, crb, icr, mask;
  int32_t ta, tb;         // counters
  uint16_t ta_latch, tb_latch;
};

struct State {
  uint8_t ram[65536];
  uint8_t color[1024];   // colour RAM ($D800, 4 bits)
  uint8_t vic[64];       // $D000.. (mirrored every 64 bytes; $D012 / $D011 bit 7 written = the raster compare)
  uint8_t vic_irq;       // $D019's flags (bit 0: the raster reached the compare line)
  // The registers the picture uses, line by line as the last frame set them (raster effects: Voidrunner changes the
  // background every 3 lines from its raster IRQ): kLineRegs of them for each raster line; line_done = the lines
  // filled so far this frame (a write at line L holds from L on).
  uint8_t line_regs[312][6];
  int line_done;
  int last_line;
  uint16_t bgw[64], bgw_last[64];   // the raster lines of $D021 writes: this frame's, the last frame's
  int bgw_n, bgw_last_n;
  uint8_t sid[32];       // $D400.. (the last value written to each register)
  uint8_t port_ddr, port_data;   // the 6510's $00 / $01 (memory banking)
  Cia cia1, cia2;
  m6502::Cpu cpu;
  uint8_t joy[3];        // ports 1 / 2: active-high up down left right fire (bits 0-4)
  int cpu_carry;         // cycles the last frame ran over
  uint64_t cia_frac;     // CIA ticks owed (machine cycles x frame_cycles, in CPU-cycle units)
  uint64_t mt;           // machine time (cycles): the CPU's, less a free routine's / a pass clock's even share a pass
  uint64_t frame_mt;     // machine time at this frame's start (the raster)
  int frame_want;        // this frame's CPU budget (the raster: a frame's budget spans all its lines)
  bool in_free;          // in the free routine: until the stack rises above free_sp
  uint8_t free_sp;
  bool in_irq;           // in an interrupt's handler: until its RTI (the stack above irq_sp)
  uint8_t irq_sp;
  bool pass_on;          // the pass clock is counting (the game is in its main loop)
  bool pass_wait;        // at the loop's top, waiting out the last pass's share (IRQs taken meanwhile)
  uint16_t pass_hist[384];   // following: the last passes' CPU cycles (ring), their sum, how many
  int pass_hist_at, pass_hist_n;
  uint32_t pass_hist_sum;
  uint64_t pass_mt;      // machine time at the last pass's start
  int pass_real;         // the game's CPU cycles since then (the IRQs' not counted)
  bool prg_pending;      // the program waits for BASIC's READY
};
State g;
uint8_t g_basic[0x2000], g_kernal[0x2000], g_chargen[0x1000];
std::string g_rom_dir;
std::vector<uint8_t> g_prg;
bool (*g_keys)(unsigned) = nullptr;
Timing g_time = kPal;
// The SID: reSID (a 6581, the original C64's), fed the game's register writes at the moments they happen.
reSID::SID g_sid;
struct SidWrite { uint64_t cycle; uint8_t reg, value; };
std::vector<SidWrite> g_sid_writes;   // this frame's, machine-time stamped
void SidInit() {
  g_sid.set_chip_model(reSID::MOS6581);
  g_sid.set_sampling_parameters(g_time.clock, reSID::SAMPLE_RESAMPLE, 48000);
  g_sid.reset();
  g_sid_writes.clear();
}
lr::Frame g_frame;
std::vector<int16_t> g_audio;
double g_clock = 0;                      // frames run (Clock)
bool g_quiet = false;                    // run-ahead frames: no sound
void (*g_observer)(double) = nullptr;
uint16_t g_sync_pc = 0;
uint32_t g_sync_count = 0;                // (SyncCount)                  // the observer's moment: the CPU at this address (0: every slice)
uint16_t g_free_pc = 0, g_pass_pc = 0, g_log_pc = 0;
int g_pass_cycles = 0;
bool g_pass_follow = false;
double g_pass_scale = 1.0;   // (SetPassClock's scale: the Game speed)
constexpr int kPassHist = 384;           // (following: the passes averaged - a whole number of the game's work cycles)
// CPU cycles without a pass: out of the main loop (the time from there on is real - a fixed share's games: Matrix's
// death runs out of the loop). Following (Voidrunner C64): its long passes are the game's own - the enemy batch passes
// reach ~25000 every 288 passes; cut off at 16000 they ran at real time (~0.6 frame), made alternate enemy steps
// early / late and played ~13% fast - so they go in the share, and the pass exit (SetPassExit: where the game leaves
// its loop - a death, a level's end) says it's out at once. (The history ring is uint16_t: under 65536.)
constexpr int kPassOut = 16000, kPassOutFollow = 60000;
uint16_t g_pass_exit = 0;
void (*g_log)(uint32_t, uint32_t) = nullptr;
uint32_t g_log_cycles = 0;

// A pass's share of machine time: fixed, or following the game - the mean of the last kPassHist passes' own cycles
// (the start value filling in until there are that many).
int PassShare() {
  if (!g_pass_follow) return int(g_pass_cycles * g_pass_scale + 0.5);
  const uint32_t sum = g.pass_hist_sum + uint32_t(kPassHist - g.pass_hist_n) * uint32_t(g_pass_cycles);
  return int(double(sum) / kPassHist * g_pass_scale);   // (truncated: at 1, exactly as before)
}
int Lines() { return g_time.frame_cycles / g_time.line_cycles; }
// The raster line: the frame's machine time so far (the CPU's budget is the frame), laid over the lines as a real
// C64 gives the CPU its time - a whole line's cycles, but 23 on a bad line (every 8th of the screen's, by $D011's
// vertical scroll). (Spread evenly, a raster IRQ handler's read of $D012 ~65 cycles in landed a line later than on
// the machine: Voidrunner's chain, which adds 3 to what it reads, stepped 4 lines and ran 50 lines too far.)
int RasterLine(int ahead = 0) {
  static int table_lines = 0;
  static uint16_t start[8][320];   // per vertical scroll: the CPU cycle each line starts at
  const int lines = Lines();
  if (table_lines != lines) {
    for (int ys = 0; ys < 8; ++ys) {
      int at = 0;
      for (int l = 0; l < lines; ++l) {
        start[ys][l] = uint16_t(at);
        at += g_time.line_cycles - ((l >= 0x30 && l <= 0xF7 && (l & 7) == ys) ? 40 : 0);
      }
    }
    table_lines = lines;
  }
  if (g.frame_want <= 0) return 0;
  const double e = double(g.mt - g.frame_mt + uint64_t(ahead)) * g_time.CpuCycles() / g.frame_want;
  const uint16_t* s = start[g.vic[0x11] & 7];
  const int l = int(std::upper_bound(s, s + lines, uint16_t(std::min(e, 65535.0))) - s) - 1;
  return std::clamp(l, 0, lines - 1);
}

// --- keyboard + joysticks: CIA 1 port A drives the keyboard's columns, port B reads its rows; joystick 2 is wired to
// port A, joystick 1 to port B - pins pulled low, as keys are ----------------------------------------------------
// kMatrix[column (PA bit)][row (PB bit)] (RETROK codes, 0: none); KERNAL key code = column x 8 + row.
const unsigned kMatrix[8][8] = {
    {RETROK_BACKSPACE, RETROK_RETURN, RETROK_RIGHT, RETROK_F7, RETROK_F1, RETROK_F3, RETROK_F5, RETROK_DOWN},
    {'3', 'w', 'a', '4', 'z', 's', 'e', RETROK_LSHIFT},
    {'5', 'r', 'd', '6', 'c', 'f', 't', 'x'},
    {'7', 'y', 'g', '8', 'b', 'h', 'u', 'v'},
    {'9', 'i', 'j', '0', 'm', 'k', 'o', 'n'},
    {'+', 'p', 'l', '-', '.', ';', '@', ','},
    {'\\', '*', '\'', RETROK_HOME, RETROK_RSHIFT, '=', '^', '/'},
    {'1', '`', RETROK_LCTRL, '2', RETROK_SPACE, RETROK_TAB, 'q', RETROK_ESCAPE}};
void Pins(uint8_t* pa, uint8_t* pb) {
  uint8_t a = uint8_t((g.cia1.pra | ~g.cia1.ddra) & ~g.joy[2]);
  uint8_t b = uint8_t((g.cia1.prb | ~g.cia1.ddrb) & ~g.joy[1]);
  if (g_keys)
    for (int pass = 0; pass < 2; ++pass)   // (a key joins its column and row lines: low on one pulls the other)
      for (int c = 0; c < 8; ++c)
        for (int r = 0; r < 8; ++r)
          if (kMatrix[c][r] && g_keys(kMatrix[c][r])) {
            if (!(a >> c & 1)) b &= uint8_t(~(1 << r));
            if (!(b >> r & 1)) a &= uint8_t(~(1 << c));
          }
  *pa = a;
  *pb = b;
}

// --- the CIAs ------------------------------------------------------------------------------------------------------
uint8_t CiaRead(Cia& c, int reg, bool is_cia1) {
  switch (reg) {
    case 0x0:
    case 0x1: {
      uint8_t pa = uint8_t(c.pra | ~c.ddra), pb = uint8_t(c.prb | ~c.ddrb);
      if (is_cia1) Pins(&pa, &pb);
      return reg == 0 ? pa : pb;
    }
    case 0x2: return c.ddra;
    case 0x3: return c.ddrb;
    case 0x4: return uint8_t(c.ta & 0xFF);
    case 0x5: return uint8_t((c.ta >> 8) & 0xFF);
    case 0x6: return uint8_t(c.tb & 0xFF);
    case 0x7: return uint8_t((c.tb >> 8) & 0xFF);
    case 0xD: {   // the flags (bit 7: one is enabled), cleared by the read
      const uint8_t v = uint8_t(c.icr | ((c.icr & c.mask) ? 0x80 : 0));
      c.icr = 0;
      return v;
    }
    case 0xE: return c.cra;
    case 0xF: return c.crb;
  }
  return 0;   // (TOD, serial)
}
void CiaWrite(Cia& c, int reg, uint8_t v) {
  switch (reg) {
    case 0x0: c.pra = v; break;
    case 0x1: c.prb = v; break;
    case 0x2: c.ddra = v; break;
    case 0x3: c.ddrb = v; break;
    case 0x4: c.ta_latch = uint16_t((c.ta_latch & 0xFF00) | v); break;
    case 0x5:
      c.ta_latch = uint16_t((c.ta_latch & 0xFF) | v << 8);
      if (!(c.cra & 1)) c.ta = c.ta_latch;   // (stopped: the counter loads)
      break;
    case 0x6: c.tb_latch = uint16_t((c.tb_latch & 0xFF00) | v); break;
    case 0x7:
      c.tb_latch = uint16_t((c.tb_latch & 0xFF) | v << 8);
      if (!(c.crb & 1)) c.tb = c.tb_latch;
      break;
    case 0xD:
      if (v & 0x80) c.mask |= v & 0x1F;
      else c.mask &= uint8_t(~v & 0x1F);
      break;
    case 0xE:
      if (v & 0x10) c.ta = c.ta_latch;   // force load (a strobe)
      c.cra = v & 0xEF;
      break;
    case 0xF:
      if (v & 0x10) c.tb = c.tb_latch;
      c.crb = v & 0xEF;
      break;
  }
}
// A timer counting `n` clocks: its underflows flag the ICR (bit) and reload from the latch (a period of latch + 1);
// one-shot stops at the first.
void TimerTick(int32_t& t, uint16_t latch, uint8_t& cr, uint8_t& icr, uint8_t bit, int n) {
  if (!(cr & 1) || (cr & 0x60)) return;   // (stopped, or counting something but the clock: not modelled)
  t -= n;
  while (t < 0) {
    icr |= bit;
    t += latch + 1;
    if (cr & 0x08) { cr &= 0xFE; t = latch; break; }
  }
}
void CiaTick(Cia& c, int n) {
  TimerTick(c.ta, c.ta_latch, c.cra, c.icr, 0x01, n);
  TimerTick(c.tb, c.tb_latch, c.crb, c.icr, 0x02, n);
}
bool CiaIrq(const Cia& c) { return (c.icr & c.mask) != 0; }

// --- the bus -------------------------------------------------------------------------------------------------------
// The 6510's port ($01; inputs float high): LORAM bit 0, HIRAM bit 1, CHAREN bit 2.
uint8_t PortBits() { return uint8_t(g.port_data | ~g.port_ddr); }
bool BasicIn() { return (PortBits() & 3) == 3; }
bool KernalIn() { return (PortBits() & 2) != 0; }
// $D000-$DFFF: 0 RAM, 1 I/O, 2 the character ROM
int DArea() {
  const uint8_t p = PortBits();
  if (!(p & 3)) return 0;
  return (p & 4) ? 1 : 2;
}

// The registers kept per line: $D016 (multicolour), $D018 (screen / characters), $D020 - $D023 (colours).
constexpr uint8_t kLineReg[6] = {0x16, 0x18, 0x20, 0x21, 0x22, 0x23};
void FillLines(int to) {   // lines line_done + 1 .. to hold the registers as they are now
  to = std::min(to, 311);
  for (int l = g.line_done + 1; l <= to; ++l)
    for (int k = 0; k < 6; ++k) g.line_regs[l][k] = g.vic[kLineReg[k]];
  g.line_done = std::max(g.line_done, to);
}

uint8_t IoRead(uint16_t a) {
  if (a < 0xD400) {
    const int r = a & 0x3F;
    // (an absolute load reads on its 4th cycle: 3 after the instruction's start, which is the machine time we have -
    // it decides whether a raster IRQ handler's read is still on the IRQ's line: Voidrunner's chain steps 4 lines)
    if (r == 0x12) return uint8_t(RasterLine(3));
    if (r == 0x11) return uint8_t((g.vic[0x11] & 0x7F) | (RasterLine(3) >> 8) << 7);
    if (r == 0x19) return uint8_t(g.vic_irq | 0x70 | ((g.vic_irq & g.vic[0x1A] & 0x0F) ? 0x80 : 0));
    if (r == 0x1A) return uint8_t(g.vic[0x1A] | 0xF0);
    return g.vic[r];
  }
  if (a < 0xD800) return 0;   // (the SID's readable registers: paddles / oscillator 3 - unused)
  if (a < 0xDC00) return uint8_t(0xF0 | g.color[a & 0x3FF]);
  if (a < 0xDD00) return CiaRead(g.cia1, a & 0x0F, true);
  if (a < 0xDE00) return CiaRead(g.cia2, a & 0x0F, false);
  return 0xFF;
}

uint8_t Read(void*, uint16_t a) {
  if (a < 2) return a == 0 ? g.port_ddr : uint8_t((g.port_data & g.port_ddr) | (0x17 & ~g.port_ddr));
  if (a >= 0xA000 && a < 0xC000 && BasicIn()) return g_basic[a & 0x1FFF];
  if (a >= 0xE000 && KernalIn()) return g_kernal[a & 0x1FFF];
  if (a >= 0xD000 && a < 0xE000) {
    const int area = DArea();
    if (area == 1) return IoRead(a);
    if (area == 2) return g_chargen[a & 0x0FFF];
  }
  return g.ram[a];
}

void Write(void*, uint16_t a, uint8_t v) {
  if (a < 2) {
    if (a == 0) g.port_ddr = v; else g.port_data = v;
    return;
  }
  if (a >= 0xD000 && a < 0xE000 && DArea() == 1) {
    if (a < 0xD400) {
      const int r = a & 0x3F;
      if (r == 0x19) g.vic_irq &= uint8_t(~v & 0x0F);   // (acknowledged)
      else {
        if (r == 0x16 || r == 0x18 || (r >= 0x20 && r <= 0x23)) FillLines(RasterLine() - 1);   // (from this line on)
        if (r == 0x21 && g.bgw_n < 64) g.bgw[g.bgw_n++] = uint16_t(RasterLine());
        g.vic[r] = v;
      }
    } else if (a < 0xD800) {
      g.sid[a & 0x1F] = v;
      if (!g_quiet) g_sid_writes.push_back({g.mt, uint8_t(a & 0x1F), v});
    } else if (a < 0xDC00) {
      g.color[a & 0x3FF] = v & 0x0F;
    } else if (a < 0xDD00) {
      CiaWrite(g.cia1, a & 0x0F, v);
    } else if (a < 0xDE00) {
      CiaWrite(g.cia2, a & 0x0F, v);
    }
    return;
  }
  g.ram[a] = v;   // (under the ROMs too)
}

const m6502::Bus kBus{nullptr, Read, Write};

// BASIC's main loop (MAIN: JMP ($0302) - the line input after READY.): the moment the program is loaded and RUN typed.
constexpr uint16_t kBasicMain = 0xA480;
void InjectProgram() {
  g.prg_pending = false;
  const uint16_t at = uint16_t(g_prg[0] | g_prg[1] << 8), end = uint16_t(at + g_prg.size() - 2);
  for (size_t i = 2; i < g_prg.size(); ++i) g.ram[uint16_t(at + i - 2)] = g_prg[i];
  for (int p : {0x2D, 0x2F, 0x31}) { g.ram[p] = uint8_t(end); g.ram[p + 1] = uint8_t(end >> 8); }
  const char run[] = {'R', 'U', 'N', 13};
  for (int i = 0; i < 4; ++i) g.ram[0x0277 + i] = uint8_t(run[i]);
  g.ram[0xC6] = 4;
}

// --- the picture ---------------------------------------------------------------------------------------------------
// What the VIC reads at its address (14 bits) in the bank CIA 2's port A picks; the character ROM shows at
// $1000-$1FFF of banks 0 and 2.
uint8_t VicRead(uint16_t va) {
  const int bank = 3 - (uint8_t(g.cia2.pra | ~g.cia2.ddra) & 3);
  va &= 0x3FFF;
  if ((bank == 0 || bank == 2) && va >= 0x1000 && va < 0x2000) return g_chargen[va & 0x0FFF];
  return g.ram[uint16_t(bank * 0x4000 + va)];
}

// The screen as the VIC shows it: standard / multicolour text from screen + colour memory and the character set
// ($D018 picks both in the VIC's bank), the border round it.
// The raster line of the picture's top row (the screen's first line, 51, is at kScreenY).
constexpr int kTopLine = 51 - kScreenY;
// The registers for picture row py (as the last frame had them on that line).
const uint8_t* RowRegs(int py) {
  static uint8_t now[6];
  const int line = py + kTopLine;
  if (g.line_done >= 311 && line >= 0 && line < 312) return g.line_regs[line];
  for (int k = 0; k < 6; ++k) now[k] = g.vic[kLineReg[k]];   // (none recorded yet: as they are)
  return now;
}

// The screen as the VIC shows it: standard / multicolour text from screen + colour memory and the character set
// ($D018 picks both in the VIC's bank), the border round it - each pixel row with its own line's registers.
void RenderInto(lr::Frame& out, CellFn swap, BgFn bgfn = nullptr) {
  out.width = kPicW;
  out.height = kPicH;
  out.pixels.resize(size_t(kPicW) * kPicH);
  static uint8_t cell_ch[1000], cell_cl[1000];
  for (int c = 0; c < 1000; ++c) cell_cl[c] = g.color[c];
  {
    const uint16_t screen = uint16_t((g.vic[0x18] >> 4) * 0x400);
    for (int c = 0; c < 1000; ++c) {
      cell_ch[c] = VicRead(uint16_t(screen + c));
      if (swap) swap(c, &cell_ch[c], &cell_cl[c]);
    }
  }
  for (int py = 0; py < kPicH; ++py) {
    const uint8_t* r = RowRegs(py);   // $D016 $D018 $D020 $D021 $D022 $D023
    uint32_t* row_px = &out.pixels[size_t(py) * kPicW];
    std::fill(row_px, row_px + kPicW, kPalette[r[2] & 15]);
    const int sy = py - kScreenY;
    if (sy < 0 || sy >= 200) continue;
    const uint16_t chars = uint16_t(((r[1] >> 1) & 7) * 0x800);
    const bool multi = (r[0] & 0x10) != 0;
    uint32_t bg = kPalette[r[3] & 15];
    if (bgfn) bgfn(py + kTopLine, &bg);
    const uint32_t bg1 = kPalette[r[4] & 15], bg2 = kPalette[r[5] & 15];
    const int row = sy / 8, y = sy % 8;
    for (int col = 0; col < 40; ++col) {
      const uint8_t ch = cell_ch[row * 40 + col], cl = cell_cl[row * 40 + col];
      uint32_t* px = row_px + kScreenX + col * 8;
      const uint8_t bits = VicRead(uint16_t(chars + ch * 8 + y));
      if (multi && (cl & 8)) {
        const uint32_t pal[4] = {bg, bg1, bg2, kPalette[cl & 7]};
        for (int x = 0; x < 8; x += 2) px[x] = px[x + 1] = pal[(bits >> (6 - x)) & 3];
      } else {
        for (int x = 0; x < 8; ++x) px[x] = (bits & (0x80 >> x)) ? kPalette[cl & 15] : bg;
      }
    }
  }
}

void Render() { RenderInto(g_frame, nullptr); }

bool ReadFile(const std::string& path, std::vector<uint8_t>* d) {
  std::ifstream f(path, std::ios::binary);
  if (!f) return false;
  d->assign(std::istreambuf_iterator<char>(f), {});
  return true;
}

bool LoadRoms(std::string* err) {
  struct { const char* name; uint8_t* to; size_t size; } roms[] = {
      {"kernal-901227-03.bin", g_kernal, sizeof g_kernal},
      {"basic-901226-01.bin", g_basic, sizeof g_basic},
      {"chargen-901225-01.bin", g_chargen, sizeof g_chargen}};
  for (auto& r : roms) {
    std::vector<uint8_t> d;
    const std::string p = g_rom_dir + "/" + r.name;
    if (!ReadFile(p, &d) || d.size() != r.size) { *err = "can't read the C64 ROM " + p; return false; }
    std::memcpy(r.to, d.data(), r.size);
  }
  return true;
}

}  // namespace

void SetRomDir(const std::string& dir) { g_rom_dir = dir; }

bool Load(const std::string& prg, uint16_t start, std::string* err) {
  (void)start;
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
  if (at + d.size() - 2 > 0x10000) { *err = prg + " doesn't fit in memory"; return false; }
  std::memset(&g, 0, sizeof g);
  // Power on: RAM all zeros (the games clear what they use; timing checked against VICE), then the KERNAL's reset.
  g.port_ddr = 0x2F;
  g.port_data = 0x37;
  g.cia1.ta = g.cia1.tb = g.cia2.ta = g.cia2.tb = 0xFFFF;
  g.cia1.ta_latch = g.cia1.tb_latch = g.cia2.ta_latch = g.cia2.tb_latch = 0xFFFF;
  g_prg = d;
  g.prg_pending = true;
  g_clock = 0;
  g_audio.clear();
  SidInit();
  m6502::Reset(g.cpu, kBus);
  // The boot to READY (the RAM test, BASIC's start-up) runs at once, unseen and silent: the game shows from the start,
  // as VICE's autostart warps through it
  const bool quiet = g_quiet;
  g_quiet = true;
  // (and on while the start-up screen shows - light blue border, blue background: Gridrunner runs the KERNAL's RAM
  // test itself first, a second and more of it)
  auto boot_screen = [] { return (g.vic[0x20] & 15) == 14 && (g.vic[0x21] & 15) == 6; };
  for (int f = 0; f < 900 && (g.prg_pending || boot_screen()) && !g.cpu.jammed; ++f) RunFrame();
  g_quiet = quiet;
  SidInit();
  for (int r = 0; r < 25; ++r) g_sid.write(reSID::reg8(r), g.sid[r]);   // (what the boot set)
  Render();
  return true;
}

// A new stick waits out an IRQ under way (applied at its RTI): port 1 shares CIA 1's port B with the keyboard rows,
// and the KERNAL's scan (in the IRQ) reads a held stick as keys - a stick that changed half-way through a scan left
// it a key no steady stick gives: down let go mid-scan read as P (row 1, column 5) and Gridrunner paused, waiting for
// P (owner, 2026-12-02: "the game crashed"). A real stick can do that too (it changes at any moment); ours changed
// only at frame ends, and an IRQ under way across one is when it happened. Not part of the state: set every frame.
uint8_t g_joy_next[3];
bool g_joy_due = false;
void ApplyJoystick() {
  g.joy[1] = g_joy_next[1];
  g.joy[2] = g_joy_next[2];
  g_joy_due = false;
}

void SetJoystick(int port, uint16_t b) {
  uint8_t v = 0;
  if (b & (1u << lr::UP)) v |= 1;
  if (b & (1u << lr::DOWN)) v |= 2;
  if (b & (1u << lr::LEFT)) v |= 4;
  if (b & (1u << lr::RIGHT)) v |= 8;
  if (b & (1u << lr::B)) v |= 16;
  if (port < 1 || port > 2) return;
  if (!g_joy_due) g_joy_next[1] = g.joy[1], g_joy_next[2] = g.joy[2];
  g_joy_next[port] = v;
  if (g.in_irq) g_joy_due = true;
  else ApplyJoystick();
}

void SetKeyboard(bool (*held)(unsigned)) { g_keys = held; }

void RunFrame() {
  const int frame_cycles = g_time.frame_cycles, cpu_cycles = g_time.CpuCycles();
  const int want = cpu_cycles - g.cpu_carry;   // (the last frame's last instruction ran over by cpu_carry)
  const uint64_t start = g.mt;
  g.frame_mt = g.mt;
  g.line_done = -1;
  g.frame_want = want;
  g.bgw_n = 0;
  // the observer told the clock (the frame's CPU work spread over its time): each time the CPU reaches the sync
  // address (the top of the game's main loop - its variables are all settled there), else after every slice
  const double base = g_clock;
  int ran = 0, slice = 0, free_run = 0;
  auto advance = [&](int cycles) {   // machine time: the CIAs (every clock: the bad lines' too), the raster
    if (cycles <= 0) return;
    g.mt += uint64_t(cycles);
    ran += cycles;
    slice += cycles;
    g.cia_frac += uint64_t(cycles) * uint64_t(frame_cycles);
    const int ticks = int(g.cia_frac / uint64_t(cpu_cycles));
    g.cia_frac %= uint64_t(cpu_cycles);
    if (ticks) {
      CiaTick(g.cia1, ticks);
      CiaTick(g.cia2, ticks);
    }
    const int line = RasterLine();
    if (line != g.last_line) {   // the raster passed the compare line (time may jump lines: the pass clock's top-ups)
      const int cmp = g.vic[0x12] | (g.vic[0x11] & 0x80) << 1;
      const bool passed = line > g.last_line ? (cmp > g.last_line && cmp <= line) : (cmp > g.last_line || cmp <= line);
      if (passed) g.vic_irq |= 1;
      g.last_line = line;
    }
  };
  while (ran < want && !g.cpu.jammed) {
    if (g_joy_due && !g.in_irq) ApplyJoystick();
    if (g.prg_pending && g.cpu.pc == kBasicMain) InjectProgram();
    g.cpu.irq_line = CiaIrq(g.cia1) || (g.vic_irq & g.vic[0x1A] & 0x0F);
    const bool nmi = CiaIrq(g.cia2);
    const bool takes_irq = !g.in_irq && g.cpu.irq_line && !(g.cpu.p & 0x04);
    // A pass starts when the last one's share is spent: the time passes as a CPU waiting at the loop's top would
    // spend it - a few cycles at a time, an IRQ taken the moment it comes (its handler outside the share). (Jumping
    // the time at once held each raster IRQ to the next pass: Voidrunner's 3-line chain ran 5.5 lines a step.)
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
    const int n = m6502::Step(g.cpu, kBus);
    if (takes_irq) {   // its handler runs until RTI: the machine's time, not the game's
      g.in_irq = true;
      g.irq_sp = g.cpu.s;
    }
    if (g_log_pc && !g.in_irq) {   // (the game's own cycles: not the IRQs', not a free routine's)
      if (!g.in_free) g_log_cycles += uint32_t(n);
      if (g.cpu.pc == g_log_pc) { g_log(g_log_cycles, uint32_t(base)); g_log_cycles = 0; }
    }
    if (g.in_free) {   // the free routine: the CPU runs, the machine's time stands still
      free_run += n;
      if (g.cpu.s > g.free_sp || free_run > 4 * frame_cycles) g.in_free = false;   // returned (or stuck)
      if (g.in_irq && g.cpu.s > g.irq_sp) g.in_irq = false;
      continue;
    }
    // the machine time this instruction takes: its cycles, or under the pass clock (the game's own work only) as much
    // of the pass's even share as is left (as vic20lite); an IRQ's handler takes its real time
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
      if (g.cpu.s > g.irq_sp) g.in_irq = false;   // (its RTI)
      if (g.pass_on) g.pass_mt += uint64_t(d);     // (the pass's share doesn't pay for it)
    }
    if (!nmi && CiaIrq(g.cia2)) g.cpu.nmi_pending = true;   // (CIA 2 drives the NMI: an edge)
    // the CPU reached the loop's top (not back there by an IRQ's RTI): the next pass starts once this one's share is
    // spent (above)
    if (g_pass_pc && !g.in_irq && !was_irq && !takes_irq && g.cpu.pc == g_pass_pc && !g.pass_wait) {
      if (g.pass_on) {
        g.pass_wait = true;
        if (g_pass_follow) {   // (this pass joins the average)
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
    // (at the sync address: once a pass - not again when an IRQ taken there returns to it)
    if (g_observer && (g_sync_pc ? g.cpu.pc == g_sync_pc && !was_irq : slice >= kSliceCycles)) {
      slice = 0;
      ++g_sync_count;
      g_observer(base + std::min(1.0, double(ran) / want));
    }
  }
  if (g_observer && !g_sync_pc) g_observer(base + 1.0);
  FillLines(311);
  std::memcpy(g.bgw_last, g.bgw, sizeof g.bgw);
  g.bgw_last_n = g.bgw_n;
  g_clock = base + 1;
  g.cpu_carry = ran - want;
  if (g_quiet) { Render(); return; }
  // The sound: the frame's real time is frame_cycles (the CPU had `ran` of them - the VIC took the rest), so each
  // register write lands at its share of the frame, then reSID runs to the frame's end.
  short buf[2048];
  int pos = 0;
  auto clock_to = [&](int t) {
    reSID::cycle_count delta = t - pos;
    while (delta > 0) {
      const int n = g_sid.clock(delta, buf, int(std::size(buf)));
      for (int k = 0; k < n; ++k) {   // (x0.74: VICE's level - its emulated C64 next to us measured 1.35x quieter)
        const int16_t v = int16_t(buf[k] * 0.74f);
        g_audio.push_back(v);
        g_audio.push_back(v);
      }
    }
    pos = t;
  };
  for (const SidWrite& w : g_sid_writes) {
    const double share = ran > 0 ? double(w.cycle - start) / ran : 0.0;
    clock_to(std::clamp(int(share * frame_cycles), pos, frame_cycles));
    g_sid.write(w.reg, w.value);
  }
  g_sid_writes.clear();
  clock_to(frame_cycles);
  Render();
}

void SetNtsc(bool ntsc) { g_time = ntsc ? kNtsc : kPal; }
void SetFreeRoutine(uint16_t pc) { g_free_pc = pc; }
void SetPassClock(uint16_t pc, int cycles, bool follow, double scale) {
  g_pass_scale = scale;
  if (pc != g_pass_pc) g.pass_on = g.pass_wait = false;
  g_pass_pc = pc;
  g_pass_cycles = cycles;
  g_pass_follow = follow;
}
void SetPassExit(uint16_t pc) { g_pass_exit = pc; }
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
void RenderScreen(lr::Frame& out, CellFn swap) { RenderInto(out, swap); }
void RenderScreen(lr::Frame& out, CellFn swap, BgFn bg) { RenderInto(out, swap, bg); }
int BgWriteLines(const uint16_t** lines) {
  *lines = g.bgw_last;
  return g.bgw_last_n;
}
uint32_t Rgb(int color) { return kPalette[color & 15]; }

void DrawGlyph(lr::Frame& out, int x0, int y0, uint8_t ch, uint8_t cl) {
  const uint8_t d018 = g.vic[0x18], d016 = g.vic[0x16];
  const uint16_t chars = uint16_t(((d018 >> 1) & 7) * 0x800);
  const bool multi = (d016 & 0x10) != 0 && (cl & 8);
  const uint32_t pal[4] = {0, kPalette[g.vic[0x22] & 15], kPalette[g.vic[0x23] & 15], kPalette[cl & 7]};
  for (int y = 0; y < 8; ++y) {
    const int py = kScreenY + y0 + y;
    if (py < 0 || py >= int(out.height)) continue;
    const uint8_t bits = VicRead(uint16_t(chars + ch * 8 + y));
    for (int x = 0; x < 8; ++x) {
      const int px = kScreenX + x0 + x;
      if (px < 0 || px >= int(out.width)) continue;
      if (multi) {
        const int v = (bits >> (6 - (x & ~1))) & 3;
        if (v) out.pixels[size_t(py) * out.width + px] = pal[v];
      } else if (bits & (0x80 >> x)) {
        out.pixels[size_t(py) * out.width + px] = kPalette[cl & 15];
      }
    }
  }
}
void DrawGlyphFine(lr::Frame& out, float x0, float y0, uint8_t ch, uint8_t cl) {
  const int S = int(std::max(1u, out.scale));
  const uint8_t d018 = g.vic[0x18], d016 = g.vic[0x16];
  const uint16_t chars = uint16_t(((d018 >> 1) & 7) * 0x800);
  const bool multi = (d016 & 0x10) != 0 && (cl & 8);
  const uint32_t pal[4] = {0, kPalette[g.vic[0x22] & 15], kPalette[g.vic[0x23] & 15], kPalette[cl & 7]};
  // (the glyph's fine origin, rounded once: every machine pixel of it S fine ones)
  const int fx0 = int(std::lround((kScreenX + double(x0)) * S)), fy0 = int(std::lround((kScreenY + double(y0)) * S));
  const int W = int(out.width), H = int(out.height);
  for (int y = 0; y < 8; ++y) {
    const uint8_t bits = VicRead(uint16_t(chars + ch * 8 + y));
    if (!bits) continue;
    for (int x = 0; x < 8; ++x) {
      uint32_t c = 0;
      if (multi) {
        const int v = (bits >> (6 - (x & ~1))) & 3;
        if (!v) continue;
        c = pal[v];
      } else {
        if (!(bits & (0x80 >> x))) continue;
        c = kPalette[cl & 15];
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
uint8_t RowReg(int py, int k) { return RowRegs(py)[k]; }
const Timing& Time() { return g_time; }
const lr::Frame& LastFrame() { return g_frame; }
uint8_t Peek(uint16_t a) { return (a >= 0xD800 && a < 0xDC00) ? g.color[a & 0x3FF] : g.ram[a]; }
const uint8_t* Ram() { return g.ram; }
uint8_t* RamW() { return g.ram; }
std::vector<int16_t>& Audio() { return g_audio; }

bool SaveState(std::vector<uint8_t>& out) {
  out.assign(reinterpret_cast<const uint8_t*>(&g), reinterpret_cast<const uint8_t*>(&g) + sizeof g);
  return true;
}
// (+ a stick waiting out an IRQ: 3 bytes next, 1 due; + the pass count - the views time steps by it: without it,
// run-ahead's frames counted into the real ones' and Voidrunner's enemy glides took ~16 frames for a 4-frame step)
constexpr size_t kSnapSize = sizeof(State) + sizeof(double) + 4 + sizeof(uint32_t);
void Snapshot(std::vector<uint8_t>& out) {
  out.resize(kSnapSize);
  std::memcpy(out.data(), &g, sizeof g);
  std::memcpy(out.data() + sizeof g, &g_clock, sizeof g_clock);
  std::memcpy(out.data() + sizeof g + sizeof g_clock, g_joy_next, 3);
  out[sizeof g + sizeof g_clock + 3] = g_joy_due ? 1 : 0;
  std::memcpy(out.data() + sizeof g + sizeof g_clock + 4, &g_sync_count, sizeof g_sync_count);
}
void Restore(const std::vector<uint8_t>& in) {
  if (in.size() != kSnapSize) return;
  std::memcpy(&g, in.data(), sizeof g);
  std::memcpy(&g_clock, in.data() + sizeof g, sizeof g_clock);
  std::memcpy(g_joy_next, in.data() + sizeof g + sizeof g_clock, 3);
  g_joy_due = in[sizeof g + sizeof g_clock + 3] != 0;
  std::memcpy(&g_sync_count, in.data() + sizeof g + sizeof g_clock + 4, sizeof g_sync_count);
}
void SetQuiet(bool quiet) { g_quiet = quiet; }
void SyncSid() {
  for (int r = 0; r < 25; ++r) g_sid.write(reSID::reg8(r), g.sid[r]);
}
bool LoadState(const std::vector<uint8_t>& in) {
  if (in.size() != sizeof g) return false;
  std::memcpy(&g, in.data(), sizeof g);
  g_joy_due = false;
  SidInit();   // (the registers again; the envelopes start over - a moment's difference in the sound)
  for (int r = 0; r < 25; ++r) g_sid.write(reSID::reg8(r), g.sid[r]);
  Render();
  return true;
}
bool Jammed(uint16_t* pc) {
  if (pc) *pc = g.cpu.pc;
  return g.cpu.jammed;
}

}  // namespace c64lite
