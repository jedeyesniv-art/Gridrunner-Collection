// c64lite.cpp - see c64lite.h.
#include "c64lite.h"

#include <algorithm>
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
  int last_line;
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
uint16_t g_sync_pc = 0;                  // the observer's moment: the CPU at this address (0: every slice)
uint16_t g_free_pc = 0, g_pass_pc = 0, g_log_pc = 0;
int g_pass_cycles = 0;
constexpr int kPassOut = 16000;          // CPU cycles without a pass: out of the main loop
void (*g_log)(uint32_t, uint32_t) = nullptr;
uint32_t g_log_cycles = 0;

int Lines() { return g_time.frame_cycles / g_time.line_cycles; }
// The raster line: the frame's machine time so far, spread over its lines (the CPU's budget is the frame).
int RasterLine() {
  const double f = g.frame_want > 0 ? double(g.mt - g.frame_mt) / g.frame_want : 0.0;
  return std::clamp(int(f * Lines()), 0, Lines() - 1);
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

uint8_t IoRead(uint16_t a) {
  if (a < 0xD400) {
    const int r = a & 0x3F;
    if (r == 0x12) return uint8_t(RasterLine());
    if (r == 0x11) return uint8_t((g.vic[0x11] & 0x7F) | (RasterLine() >> 8) << 7);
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
      else g.vic[r] = v;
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
void RenderInto(lr::Frame& out, CellFn swap) {
  out.width = kPicW;
  out.height = kPicH;
  out.pixels.assign(size_t(kPicW) * kPicH, kPalette[g.vic[0x20] & 15]);
  const uint8_t d018 = g.vic[0x18], d016 = g.vic[0x16];
  const uint16_t screen = uint16_t((d018 >> 4) * 0x400), chars = uint16_t(((d018 >> 1) & 7) * 0x800);
  const bool multi = (d016 & 0x10) != 0;
  const uint32_t bg = kPalette[g.vic[0x21] & 15], bg1 = kPalette[g.vic[0x22] & 15], bg2 = kPalette[g.vic[0x23] & 15];
  for (int row = 0; row < 25; ++row)
    for (int col = 0; col < 40; ++col) {
      uint8_t ch = VicRead(uint16_t(screen + row * 40 + col)), cl = g.color[row * 40 + col];
      if (swap) swap(row * 40 + col, &ch, &cl);
      for (int y = 0; y < 8; ++y) {
        uint32_t* px = &out.pixels[size_t(kScreenY + row * 8 + y) * kPicW + kScreenX + col * 8];
        const uint8_t bits = VicRead(uint16_t(chars + ch * 8 + y));
        if (multi && (cl & 8)) {
          const uint32_t pal[4] = {bg, bg1, bg2, kPalette[cl & 7]};
          for (int x = 0; x < 8; x += 2) px[x] = px[x + 1] = pal[(bits >> (6 - x)) & 3];
        } else {
          for (int x = 0; x < 8; ++x) px[x] = (bits & (0x80 >> x)) ? kPalette[cl] : bg;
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

void RunFrame() {
  const int frame_cycles = g_time.frame_cycles, cpu_cycles = g_time.CpuCycles();
  const int want = cpu_cycles - g.cpu_carry;   // (the last frame's last instruction ran over by cpu_carry)
  const uint64_t start = g.mt;
  g.frame_mt = g.mt;
  g.frame_want = want;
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
    if (line != g.last_line) {
      g.last_line = line;
      if (line == (g.vic[0x12] | (g.vic[0x11] & 0x80) << 1)) g.vic_irq |= 1;
    }
  };
  while (ran < want && !g.cpu.jammed) {
    if (g.prg_pending && g.cpu.pc == kBasicMain) InjectProgram();
    g.cpu.irq_line = CiaIrq(g.cia1) || (g.vic_irq & g.vic[0x1A] & 0x0F);
    const bool nmi = CiaIrq(g.cia2);
    const bool takes_irq = !g.in_irq && g.cpu.irq_line && !(g.cpu.p & 0x04);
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
      if (g.pass_real > kPassOut) {
        g.pass_on = false;
      } else {
        const uint64_t to = g.pass_mt + uint64_t(std::min(g.pass_real, g_pass_cycles));
        d = int(to > g.mt ? to - g.mt : 0);
      }
    }
    advance(d);
    if (g.in_irq) {
      if (g.cpu.s > g.irq_sp) g.in_irq = false;   // (its RTI)
      if (g.pass_on) g.pass_mt += uint64_t(d);     // (the pass's share doesn't pay for it)
    }
    if (!nmi && CiaIrq(g.cia2)) g.cpu.nmi_pending = true;   // (CIA 2 drives the NMI: an edge)
    if (g_pass_pc && !g.in_irq && g.cpu.pc == g_pass_pc) {   // a pass starts: the last one took exactly its share
      if (g.pass_on) {
        const uint64_t to = g.pass_mt + uint64_t(g_pass_cycles);
        if (to > g.mt) advance(int(to - g.mt));
      }
      g.pass_on = true;
      g.pass_mt = g.mt;
      g.pass_real = 0;
    }
    if (g_free_pc && g.cpu.pc == g_free_pc) {
      g.in_free = true;
      g.free_sp = g.cpu.s;
      free_run = 0;
    }
    if (g_observer && (g_sync_pc ? g.cpu.pc == g_sync_pc : slice >= kSliceCycles)) {
      slice = 0;
      g_observer(base + std::min(1.0, double(ran) / want));
    }
  }
  if (g_observer && !g_sync_pc) g_observer(base + 1.0);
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
void SetPassClock(uint16_t pc, int cycles) {
  if (pc != g_pass_pc) g.pass_on = false;
  g_pass_pc = pc;
  g_pass_cycles = cycles;
}
void SetPassLog(uint16_t pc, void (*log)(uint32_t, uint32_t)) {
  g_log_pc = log ? pc : 0;
  g_log = log;
  g_log_cycles = 0;
}
double Clock() { return g_clock; }
void SetObserver(void (*observer)(double), uint16_t sync_pc) {
  g_observer = observer;
  g_sync_pc = sync_pc;
}
void RenderScreen(lr::Frame& out, CellFn swap) { RenderInto(out, swap); }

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
const Timing& Time() { return g_time; }
const lr::Frame& LastFrame() { return g_frame; }
uint8_t Peek(uint16_t a) { return (a >= 0xD800 && a < 0xDC00) ? g.color[a & 0x3FF] : g.ram[a]; }
const uint8_t* Ram() { return g.ram; }
std::vector<int16_t>& Audio() { return g_audio; }

bool SaveState(std::vector<uint8_t>& out) {
  out.assign(reinterpret_cast<const uint8_t*>(&g), reinterpret_cast<const uint8_t*>(&g) + sizeof g);
  return true;
}
void Snapshot(std::vector<uint8_t>& out) {
  out.resize(sizeof g + sizeof g_clock);
  std::memcpy(out.data(), &g, sizeof g);
  std::memcpy(out.data() + sizeof g, &g_clock, sizeof g_clock);
}
void Restore(const std::vector<uint8_t>& in) {
  if (in.size() != sizeof g + sizeof g_clock) return;
  std::memcpy(&g, in.data(), sizeof g);
  std::memcpy(&g_clock, in.data() + sizeof g, sizeof g_clock);
}
void SetQuiet(bool quiet) { g_quiet = quiet; }
bool LoadState(const std::vector<uint8_t>& in) {
  if (in.size() != sizeof g) return false;
  std::memcpy(&g, in.data(), sizeof g);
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
