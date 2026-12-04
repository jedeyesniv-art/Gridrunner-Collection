// vic20lite.cpp - see vic20lite.h.
#include "vic20lite.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>

#include "libretro.h"
#include "m6502.h"
#include "vicsound.h"

namespace vic20lite {
namespace {

// The VIC's colours as VICE's xvic shows them (its internal palette, measured from its picture: PAL, and NTSC with
// the NTSC chip's phase error).
const uint32_t kPalettePal[16] = {0x000000, 0xFFFFFF, 0x8B3518, 0x78D1FF, 0xAA43A9, 0x63D17D, 0x4F2EA9, 0xD1E75B,
                                  0xAB7616, 0xE2B5B1, 0xD5A1C2, 0xBDF8DE, 0xD3AAFB, 0xC0EFA1, 0xA2A3D9, 0xFEF5BE};
const uint32_t kPaletteNtsc[16] = {0x000000, 0xFFFFFF, 0x6B381B, 0x95C8E5, 0x8A5062, 0x76B09E, 0x372E6B, 0xD1DA9D,
                                   0x916E3E, 0xE4AE98, 0xD59A9C, 0xB3EEEC, 0xD3A8D5, 0xBDE8BB, 0x8096CE, 0xFFF2BA};

// A 6522 VIA: the ports, timer 1 (one-shot / free-running) and timer 2 (one-shot), the interrupt flags. Timers count
// down every cycle; an underflow sets its flag and (T1 free-running) reloads: a period of latch + 2 cycles.
struct Via {
  uint8_t orb, ora, ddrb, ddra, acr, pcr, ifr, ier, sr;
  int32_t t1, t2;        // counters (go below 0 at the underflow)
  uint16_t t1_latch;
  uint8_t t2_latch_lo;
  bool t1_armed, t2_armed;
};

struct State {
  uint8_t ram[0x4000];   // $0000-$03FF and $1000-$1FFF (the rest of the first 8K is unconnected), $2000-$3FFF the
                         // 8K expansion (block 1) when fitted
  uint8_t color[1024];   // $9400.. (4 bits)
  uint8_t vic[16];
  Via via1, via2;
  m6502::Cpu cpu;
  vicsound::State snd;
  uint64_t snd_cycle;    // the machine time (Time()) the sound has run to
  uint64_t mt;           // machine time (cycles): what the VIAs, the sound and the frame budget run on - the CPU's
                         // cycles, less a free routine's, or a pass clock's even share a pass
  uint64_t free_total;   // CPU cycles spent in the free routine
  bool in_free;          // in it now: until the stack rises above free_sp (its caller's RTS)
  uint8_t free_sp;
  bool pass_on;          // the pass clock is counting (the game is in its main loop)
  uint64_t pass_mt;      // machine time at the last pass's start
  int pass_real;         // CPU cycles since then
  uint8_t joy;           // active-high up down left right fire (bits 0-4)
  int cpu_carry;
  double clock;
  bool cart;             // a cartridge at $A000
  bool exp8k;            // 8K of expansion RAM at $2000-$3FFF (a program loading at $1201 needs it)
  bool prg_pending;      // a BASIC program waits for BASIC's READY to be put in RAM and RUN
};
State g;
uint8_t g_cart[0x2000];  // $A000-$BFFF
std::vector<uint8_t> g_prg;   // the BASIC program (load address first)
uint8_t g_basic[0x2000], g_kernal[0x2000], g_chargen[0x1000];
std::string g_rom_dir;
Timing g_time = kPal;
bool g_ntsc = false;
bool (*g_keys)(unsigned) = nullptr;
bool g_quiet = false;   // run-ahead frames: no sound
uint16_t g_free_pc = 0;  // SetFreeRoutine
uint16_t g_log_pc = 0;   // SetPassLog
void (*g_log)(uint32_t, uint32_t) = nullptr;
uint32_t g_log_cycles = 0;
uint16_t g_pass_pc = 0;  // SetPassClock
int g_pass_cycles = 0;
constexpr int kPassOut = 16000;   // CPU cycles without a pass: out of the main loop (title, explosion, level change)
void (*g_observer)(double) = nullptr;
uint16_t g_sync_pc = 0;   // the observer's moment: the CPU at this address (0: every slice)
lr::Frame g_frame;
std::vector<int16_t> g_audio, g_mono;

bool IsRam(uint16_t a) { return a < 0x0400 || (a >= 0x1000 && a < 0x2000) || (g.exp8k && a >= 0x2000 && a < 0x4000); }

// --- keyboard: the VIC-20's 8 x 8 matrix, VIA 2 port B drives the columns, port A reads the rows -------------------
// kMatrix[row (PA bit)][column (PB bit)]: RETROK codes (0: none). Shift = left shift.
const unsigned kMatrix[8][8] = {
    {'1', '3', '5', '7', '9', '+', 0, RETROK_BACKSPACE},
    {'`', 'w', 'r', 'y', 'i', 'p', '*', RETROK_RETURN},
    {RETROK_LCTRL, 'a', 'd', 'g', 'j', 'l', ';', RETROK_RIGHT},
    {RETROK_ESCAPE, RETROK_LSHIFT, 'x', 'v', 'n', ',', '/', RETROK_DOWN},
    {RETROK_SPACE, 'z', 'c', 'b', 'm', '.', RETROK_RSHIFT, RETROK_F1},
    {RETROK_TAB, 's', 'f', 'h', 'k', ':', '=', RETROK_F3},
    {'q', 'e', 't', 'u', 'o', '@', '^', RETROK_F5},
    {'2', '4', '6', '8', '0', '-', RETROK_HOME, RETROK_F7}};
bool KeyDown(int row, int col) { return g_keys && kMatrix[row][col] && g_keys(kMatrix[row][col]); }

// The pins as the VIAs see them (1 = high). VIA 1 port A: the joystick's up / down / left / fire (bits 2-5, low when
// pushed); VIA 2 port B bit 7: joystick right; VIA 2 ports A / B: the keyboard rows / columns.
uint8_t Via1PinsA() {
  uint8_t v = 0xFF;
  if (g.joy & 1) v &= ~0x04;
  if (g.joy & 2) v &= ~0x08;
  if (g.joy & 4) v &= ~0x10;
  if (g.joy & 16) v &= ~0x20;
  return v;
}
uint8_t Via2Out(const Via& v, bool b) {   // what the port drives (inputs float high)
  return b ? uint8_t(v.orb | ~v.ddrb) : uint8_t(v.ora | ~v.ddra);
}
uint8_t Via2PinsA() {
  const uint8_t cols = Via2Out(g.via2, true);
  uint8_t v = Via2Out(g.via2, false);
  for (int c = 0; c < 8; ++c)
    if (!(cols >> c & 1))
      for (int r = 0; r < 8; ++r)
        if (KeyDown(r, c)) v &= uint8_t(~(1 << r));
  return v;
}
uint8_t Via2PinsB() {
  const uint8_t rows = Via2Out(g.via2, false);
  uint8_t v = Via2Out(g.via2, true);
  for (int r = 0; r < 8; ++r)
    if (!(rows >> r & 1))
      for (int c = 0; c < 8; ++c)
        if (KeyDown(r, c)) v &= uint8_t(~(1 << c));
  if (g.joy & 8) v &= 0x7F;
  return v;
}

// --- VIA registers ---------------------------------------------------------------------------------------------------
uint8_t ViaRead(Via& v, int reg, uint8_t pins_a, uint8_t pins_b) {
  switch (reg) {
    case 0x0: return uint8_t((v.orb & v.ddrb) | (pins_b & ~v.ddrb));
    case 0x1:
    case 0xF: return uint8_t((v.ora & v.ddra) | (pins_a & ~v.ddra));
    case 0x2: return v.ddrb;
    case 0x3: return v.ddra;
    case 0x4: v.ifr &= ~0x40; return uint8_t(v.t1 & 0xFF);
    case 0x5: return uint8_t((v.t1 >> 8) & 0xFF);
    case 0x6: return uint8_t(v.t1_latch & 0xFF);
    case 0x7: return uint8_t(v.t1_latch >> 8);
    case 0x8: v.ifr &= ~0x20; return uint8_t(v.t2 & 0xFF);
    case 0x9: return uint8_t((v.t2 >> 8) & 0xFF);
    case 0xA: return v.sr;
    case 0xB: return v.acr;
    case 0xC: return v.pcr;
    case 0xD: return uint8_t(v.ifr | ((v.ifr & v.ier & 0x7F) ? 0x80 : 0));
    case 0xE: return uint8_t(v.ier | 0x80);
  }
  return 0xFF;
}
void ViaWrite(Via& v, int reg, uint8_t x) {
  switch (reg) {
    case 0x0: v.orb = x; break;
    case 0x1:
    case 0xF: v.ora = x; break;
    case 0x2: v.ddrb = x; break;
    case 0x3: v.ddra = x; break;
    case 0x4:
    case 0x6: v.t1_latch = uint16_t((v.t1_latch & 0xFF00) | x); break;
    case 0x5:
      v.t1_latch = uint16_t((v.t1_latch & 0xFF) | x << 8);
      v.t1 = v.t1_latch + 1;   // (loaded on the next cycle)
      v.ifr &= ~0x40;
      v.t1_armed = true;
      break;
    case 0x7: v.t1_latch = uint16_t((v.t1_latch & 0xFF) | x << 8); v.ifr &= ~0x40; break;
    case 0x8: v.t2_latch_lo = x; break;
    case 0x9:
      v.t2 = (v.t2_latch_lo | x << 8) + 1;
      v.ifr &= ~0x20;
      v.t2_armed = true;
      break;
    case 0xA: v.sr = x; break;
    case 0xB: v.acr = x; break;
    case 0xC: v.pcr = x; break;
    case 0xD: v.ifr &= uint8_t(~x & 0x7F); break;
    case 0xE: if (x & 0x80) v.ier |= x & 0x7F; else v.ier &= uint8_t(~x & 0x7F); break;
  }
}
void ViaTick(Via& v, int cycles) {
  v.t1 -= cycles;
  while (v.t1 < 0) {
    if (v.acr & 0x40) {          // free-running: flag every underflow, reload
      v.ifr |= 0x40;
      v.t1 += v.t1_latch + 2;
    } else {                     // one-shot: flag once, the counter rolls on
      if (v.t1_armed) v.ifr |= 0x40;
      v.t1_armed = false;
      v.t1 += 0x10000;
    }
  }
  if (!(v.acr & 0x20)) {         // (pulse counting: not modelled)
    v.t2 -= cycles;
    while (v.t2 < 0) {
      if (v.t2_armed) v.ifr |= 0x20;
      v.t2_armed = false;
      v.t2 += 0x10000;
    }
  }
}
bool ViaIrq(const Via& v) { return (v.ifr & v.ier & 0x7F) != 0; }

// --- the bus ---------------------------------------------------------------------------------------------------------
uint8_t Read(void*, uint16_t a) {
  if (a < 0x4000) return IsRam(a) ? g.ram[a] : uint8_t(a >> 8);
  if (a < 0x8000) return uint8_t(a >> 8);   // (unconnected)
  if (a < 0x9000) return g_chargen[a & 0xFFF];
  if (a < 0x9400) {
    if (a < 0x9100) {
      const int r = a & 0x0F;
      if (r == 3 || r == 4) {   // the raster line (machine time into the frame): $9004 bits 8-1, $9003 bit 7 bit 0
        const int line_cycles = g_ntsc ? 65 : 71;
        const int line = int(g.mt % uint64_t(g_time.frame_cycles)) / line_cycles;
        return r == 4 ? uint8_t(line >> 1) : uint8_t((g.vic[3] & 0x7F) | (line & 1) << 7);
      }
      return g.vic[r];
    }
    if (a & 0x10) return ViaRead(g.via1, a & 0x0F, Via1PinsA(), 0xFF);
    if (a & 0x20) return ViaRead(g.via2, a & 0x0F, Via2PinsA(), Via2PinsB());
    return 0xFF;
  }
  if (a < 0x9800) return uint8_t(0xF0 | g.color[a & 0x3FF]);
  if (a < 0xA000) return uint8_t(a >> 8);
  if (a < 0xC000) return g.cart ? g_cart[a & 0x1FFF] : uint8_t(a >> 8);
  if (a < 0xE000) return g_basic[a & 0x1FFF];
  return g_kernal[a & 0x1FFF];
}

// The machine's time: CPU cycles less those spent in the free routine (the VIAs and the sound run on it).
uint64_t Now() { return g.mt; }

void SoundTo(uint64_t cycle) {
  if (cycle > g.snd_cycle) vicsound::Run(g.snd, int(cycle - g.snd_cycle), g_mono);
  g.snd_cycle = std::max(g.snd_cycle, cycle);
}

void Write(void*, uint16_t a, uint8_t v) {
  if (a < 0x4000) {
    if (IsRam(a)) g.ram[a] = v;
    return;
  }
  if (a >= 0x9000 && a < 0x9400) {
    if (a < 0x9100) {
      const int r = a & 0x0F;
      g.vic[r] = v;
      if (r >= 10 && r <= 14 && !g_quiet) {   // the sound runs to this moment, then takes the change
        SoundTo(Now());
        vicsound::Write(g.snd, r, v);
      }
    } else if (a & 0x10) {
      ViaWrite(g.via1, a & 0x0F, v);
    } else if (a & 0x20) {
      ViaWrite(g.via2, a & 0x0F, v);
    }
    return;
  }
  if (a >= 0x9400 && a < 0x9800) g.color[a & 0x3FF] = v & 0x0F;
}

const m6502::Bus kBus{nullptr, Read, Write};

// BASIC's main loop (MAIN: JMP ($0302), the line input after READY.): the moment a program is loaded and RUN typed.
constexpr uint16_t kBasicMain = 0xC480;
void InjectProgram() {
  g.prg_pending = false;
  const uint16_t at = uint16_t(g_prg[0] | g_prg[1] << 8), end = uint16_t(at + g_prg.size() - 2);
  for (size_t i = 2; i < g_prg.size(); ++i) g.ram[at + i - 2] = g_prg[i];
  // BASIC's pointers as LOAD leaves them: the variables (and arrays, strings' end) start after the program
  for (int p : {0x2D, 0x2F, 0x31}) { g.ram[p] = uint8_t(end); g.ram[p + 1] = uint8_t(end >> 8); }
  const char run[] = "RUN\r";
  for (int i = 0; i < 4; ++i) g.ram[0x0277 + i] = uint8_t(run[i]);
  g.ram[0xC6] = 4;
}

// --- the picture -----------------------------------------------------------------------------------------------------
// What the VIC reads at its own address (14 bits): VIC $0000-$1FFF is the CPU's $8000-$9FFF, $2000-$3FFF its
// $0000-$1FFF.
uint8_t VicRead(uint16_t va) {
  va &= 0x3FFF;
  const uint16_t a = (va & 0x2000) ? uint16_t(va & 0x1FFF) : uint16_t(0x8000 | va);
  if (a < 0x2000) return IsRam(a) ? g.ram[a] : 0xFF;   // (the VIC sees no expansion RAM)
  if (a < 0x9000) return g_chargen[a & 0xFFF];
  if (a >= 0x9400 && a < 0x9800) return g.color[a & 0x3FF];
  return 0xFF;
}

// The screen's layout as the VIC registers set it.
struct Layout {
  int cols, rows, ch_h;
  uint16_t screen, chars, color;
};
Layout GetLayout() {
  Layout l;
  l.cols = std::min(g.vic[0x02] & 0x7F, 32);
  l.rows = std::min((g.vic[0x03] >> 1) & 0x3F, 32);
  l.ch_h = (g.vic[0x03] & 1) ? 16 : 8;
  l.screen = uint16_t(((g.vic[0x05] >> 4) << 10) | ((g.vic[0x02] & 0x80) << 2));
  l.chars = uint16_t((g.vic[0x05] & 0x0F) << 10);
  l.color = uint16_t((g.vic[0x02] & 0x80) ? 0x200 : 0);
  return l;
}
const uint32_t* Palette() { return g_ntsc ? kPaletteNtsc : kPalettePal; }

// One character's pixels at VIC pixel (x0, y0) of the screen area (drawn 2 wide); opaque draws the background too.
void PutChar(lr::Frame& out, const Layout& l, int x0, int y0, uint8_t ch, uint8_t cl, bool opaque) {
  const uint32_t* pal = Palette();
  const uint8_t r0f = g.vic[0x0F];
  const uint32_t border = pal[r0f & 7], bg = pal[r0f >> 4], aux = pal[g.vic[0x0E] >> 4], fg = pal[cl & 7];
  const bool reverse = !(r0f & 8);
  for (int y = 0; y < l.ch_h; ++y) {
    const int py = kScreenY + y0 + y;
    if (py < 0 || py >= int(out.height)) continue;
    const uint8_t bits = VicRead(uint16_t(l.chars + ch * l.ch_h + y));
    for (int x = 0; x < 8; ++x) {
      const int px = kScreenX + (x0 + x) * 2;
      if (px < 0 || px + 1 >= int(out.width)) continue;
      uint32_t c;
      if (cl & 8) {   // multicolour: pairs of pixels - background, border, character, auxiliary
        const int v = (bits >> (6 - (x & 6))) & 3;
        if (v == 0 && !opaque) continue;
        c = v == 0 ? bg : v == 1 ? border : v == 2 ? fg : aux;
      } else {
        const bool on = ((bits >> (7 - x)) & 1) != reverse;
        if (!on && !opaque) continue;
        c = on ? fg : bg;
      }
      out.pixels[size_t(py) * out.width + px] = out.pixels[size_t(py) * out.width + px + 1] = c;
    }
  }
}

void RenderInto(lr::Frame& out, CellFn swap) {
  out.width = kPicW;
  out.height = kPicH;
  out.pixels.assign(size_t(kPicW) * kPicH, Palette()[g.vic[0x0F] & 7]);
  const Layout l = GetLayout();
  for (int row = 0; row < l.rows; ++row)
    for (int col = 0; col < l.cols; ++col) {
      const int cell = row * l.cols + col;
      uint8_t ch = VicRead(uint16_t(l.screen + cell)), cl = g.color[(l.color + cell) & 0x3FF];
      if (swap) swap(cell, &ch, &cl);
      PutChar(out, l, col * 8, row * l.ch_h, ch, cl, true);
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
      {g_ntsc ? "kernal.901486-06.bin" : "kernal.901486-07.bin", g_kernal, sizeof g_kernal},
      {"basic-901486-01.bin", g_basic, sizeof g_basic},
      {"chargen-901460-03.bin", g_chargen, sizeof g_chargen}};
  for (auto& r : roms) {
    std::vector<uint8_t> d;
    const std::string p = g_rom_dir + "/" + r.name;
    if (!ReadFile(p, &d) || d.size() != r.size) { *err = "can't read the VIC-20 ROM " + p; return false; }
    std::memcpy(r.to, d.data(), r.size);
  }
  return true;
}

}  // namespace

void SetRomDir(const std::string& dir) { g_rom_dir = dir; }
void SetNtsc(bool ntsc) {
  g_ntsc = ntsc;
  g_time = ntsc ? kNtsc : kPal;
}
const Timing& Time() { return g_time; }

bool Load(const std::string& prg, std::string* err) {
  if (!LoadRoms(err)) return false;
  std::vector<uint8_t> d;
  if (!ReadFile(prg, &d) || d.size() < 3) { *err = "can't read " + prg; return false; }
  const uint16_t at = uint16_t(d[0] | d[1] << 8);
  std::memset(&g, 0, sizeof g);
  std::memset(g_cart, 0xFF, sizeof g_cart);
  g_prg.clear();
  if (at == 0xA000 && d.size() - 2 <= sizeof g_cart) {
    std::memcpy(g_cart, d.data() + 2, d.size() - 2);
    g.cart = true;
  } else if ((at == 0x1001 || at == 0x1201) && at + d.size() - 2 <= 0x4000) {
    // a BASIC program: unexpanded ($1001) or with 8K ($1201 - the KERNAL then puts the screen at $1000, BASIC after);
    // put in RAM once BASIC is READY, then RUN typed (as VICE's autostart)
    g.exp8k = at == 0x1201 || at + d.size() - 2 > 0x2000;
    g_prg = d;
    g.prg_pending = true;
  } else {
    *err = prg + ": not a cartridge at $A000 or a program at $1001 / $1201";
    return false;
  }
  // Power on: RAM as VICE fills it ($00 / $FF in 64-byte runs is close enough: the game clears what it uses),
  // the VIAs' registers zero (ports inputs), then the KERNAL's reset (it finds the cartridge's "A0CBM").
  g.via1.t1 = g.via1.t2 = g.via2.t1 = g.via2.t2 = 0xFFFF;
  vicsound::Init(g.snd, g_time.clock, 48000);
  g_mono.clear();
  g_audio.clear();
  m6502::Reset(g.cpu, kBus);
  Render();
  return true;
}

void SetJoystick(uint16_t b) {
  uint8_t v = 0;
  if (b & (1u << lr::UP)) v |= 1;
  if (b & (1u << lr::DOWN)) v |= 2;
  if (b & (1u << lr::LEFT)) v |= 4;
  if (b & (1u << lr::RIGHT)) v |= 8;
  if (b & (1u << lr::B)) v |= 16;
  g.joy = v;
}
void SetKeyboard(bool (*held)(unsigned)) { g_keys = held; }

void RunFrame() {
  const int want = g_time.frame_cycles - g.cpu_carry;
  const double base = g.clock;
  int ran = 0, slice = 0, free_run = 0;
  while (ran < want && !g.cpu.jammed) {
    g.cpu.irq_line = ViaIrq(g.via2);
    const bool nmi = ViaIrq(g.via1);
    if (g.prg_pending && g.cpu.pc == kBasicMain) InjectProgram();
    const int n = m6502::Step(g.cpu, kBus);
    if (g_log_pc) {
      g_log_cycles += uint32_t(n);
      if (g.cpu.pc == g_log_pc) { g_log(g_log_cycles, uint32_t(base)); g_log_cycles = 0; }
    }
    if (g.in_free) {   // the free routine: the CPU runs, the machine's time stands still
      g.free_total += uint64_t(n);
      free_run += n;
      if (g.cpu.s > g.free_sp || free_run > 4 * g_time.frame_cycles) g.in_free = false;   // returned (or stuck)
      continue;
    }
    // the machine time this instruction takes: its cycles, or under the pass clock as much of the pass's even share
    // as is left (a long pass waits at the share's end; a short one is topped up when the next pass starts)
    int d = n;
    if (g_pass_pc && g.pass_on) {
      g.pass_real += n;
      if (g.pass_real > kPassOut) {
        g.pass_on = false;   // out of the main loop: real time until it's back
      } else {
        const uint64_t to = g.pass_mt + uint64_t(std::min(g.pass_real, g_pass_cycles));
        d = int(to > g.mt ? to - g.mt : 0);
      }
    }
    auto advance = [&](int cycles) {
      if (cycles <= 0) return;
      ViaTick(g.via1, cycles);
      ViaTick(g.via2, cycles);
      g.mt += uint64_t(cycles);
      ran += cycles;
      slice += cycles;
    };
    advance(d);
    if (!nmi && ViaIrq(g.via1)) g.cpu.nmi_pending = true;   // (VIA 1 drives the NMI: an edge)
    if (g_pass_pc && g.cpu.pc == g_pass_pc) {   // a pass starts: the last one took exactly its share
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
  g.cpu_carry = ran - want;
  g.clock = base + 1;
  if (g_observer && !g_sync_pc) g_observer(g.clock);
  if (g_quiet) { Render(); return; }
  SoundTo(Now());
  for (int16_t s : g_mono) {   // (x1: level to be matched with VICE's)
    g_audio.push_back(s);
    g_audio.push_back(s);
  }
  g_mono.clear();
  Render();
}

const lr::Frame& LastFrame() { return g_frame; }
std::vector<int16_t>& Audio() { return g_audio; }
double Clock() { return g.clock; }
void SetFreeRoutine(uint16_t pc) { g_free_pc = pc; }
void SetPassLog(uint16_t pc, void (*log)(uint32_t, uint32_t)) {
  g_log_pc = log ? pc : 0;
  g_log = log;
  g_log_cycles = 0;
}
void SetPassClock(uint16_t pc, int cycles, double scale) {
  if (pc != g_pass_pc) g.pass_on = false;
  g_pass_pc = pc;
  g_pass_cycles = int(cycles * scale + 0.5);
}

void SetObserver(void (*observer)(double), uint16_t sync_pc) {
  g_observer = observer;
  g_sync_pc = sync_pc;
}

uint8_t Peek(uint16_t a) {
  if (a >= 0x9400 && a < 0x9800) return g.color[a & 0x3FF];
  if (a >= 0x9000 && a < 0x9100) return g.vic[a & 0x0F];
  if (a < 0x4000) return IsRam(a) ? g.ram[a] : 0xFF;
  if (a >= 0xA000 && a < 0xC000) return g_cart[a & 0x1FFF];
  return 0xFF;
}

bool SaveState(std::vector<uint8_t>& out) {
  out.assign(reinterpret_cast<const uint8_t*>(&g), reinterpret_cast<const uint8_t*>(&g) + sizeof g);
  return true;
}
void Snapshot(std::vector<uint8_t>& out) { SaveState(out); }
void Restore(const std::vector<uint8_t>& in) {
  if (in.size() == sizeof g) std::memcpy(&g, in.data(), sizeof g);
}
void SetQuiet(bool quiet) { g_quiet = quiet; }
bool LoadState(const std::vector<uint8_t>& in) {
  if (in.size() != sizeof g) return false;
  std::memcpy(&g, in.data(), sizeof g);   // (the sound's state is in it too)
  g_mono.clear();
  Render();
  return true;
}
void RenderScreen(lr::Frame& out, CellFn swap) { RenderInto(out, swap); }
void DrawGlyph(lr::Frame& out, int x, int y, uint8_t ch, uint8_t col) { PutChar(out, GetLayout(), x, y, ch, col, false); }
uint8_t ScreenChar(int cell) { const Layout l = GetLayout(); return VicRead(uint16_t(l.screen + cell)); }
uint8_t ScreenColor(int cell) { const Layout l = GetLayout(); return g.color[(l.color + cell) & 0x3FF]; }
const uint8_t* Ram() { return g.ram; }

bool Jammed(uint16_t* pc) {
  if (pc) *pc = g.cpu.pc;
  return g.cpu.jammed;
}

}  // namespace vic20lite
