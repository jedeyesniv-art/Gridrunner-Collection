// c64lite.cpp - see c64lite.h.
#include "c64lite.h"

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <cstring>
#include <fstream>

#include "libretro.h"
#include "m6502.h"
#include "sid.h"   // reSID (third_party/resid)

namespace c64lite {

// VICE's "pepto-pal" palette.
const uint32_t kPalette[16] = {0x000000, 0xFFFFFF, 0x68372B, 0x70A4B2, 0x6F3D86, 0x588D43, 0x352879, 0xB8C76F,
                               0x6F4F25, 0x433900, 0x9A6759, 0x444444, 0x6C6C6C, 0x9AD284, 0x6C5EB5, 0x959595};

namespace {

struct State {
  uint8_t ram[65536];
  uint8_t color[1024];   // colour RAM ($D800, 4 bits)
  uint8_t vic[64];       // $D000.. (mirrored every 64 bytes)
  uint8_t sid[32];       // $D400.. (the last value written to each register)
  m6502::Cpu cpu;
  uint8_t joy[3];        // ports 1 / 2: active-high up down left right fire (bits 0-4)
  int irq_clock;         // cycles towards the next KERNAL timer IRQ
  int cpu_carry;         // cycles the last frame ran over
};
State g;
bool (*g_keys)(unsigned) = nullptr;
Timing g_time = kPal;
// The SID: reSID (a 6581, the original C64's), fed the game's register writes at the moments they happen.
reSID::SID g_sid;
struct SidWrite { uint64_t cycle; uint8_t reg, value; };
std::vector<SidWrite> g_sid_writes;   // this frame's, CPU cycle stamped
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

// The KERNAL's key code ($C5) of the first held key we know, else $40 (none).
uint8_t KeyCode() {
  if (!g_keys) return 0x40;
  static const struct { unsigned k; uint8_t code; } map[] = {
      {RETROK_RETURN, 1},  {RETROK_F7, 3},  {RETROK_F1, 4},     {RETROK_F3, 5},  {RETROK_F5, 6},  {'3', 8},
      {'w', 9},            {'a', 10},       {'4', 11},          {'z', 12},       {'s', 13},       {'e', 14},
      {'5', 16},           {'r', 17},       {'d', 18},          {'6', 19},       {'c', 20},       {'f', 21},
      {'t', 22},           {'x', 23},       {'7', 24},          {'y', 25},       {'g', 26},       {'8', 27},
      {'b', 28},           {'h', 29},       {'u', 30},          {'v', 31},       {'9', 32},       {'i', 33},
      {'j', 34},           {'0', 35},       {'m', 36},          {'k', 37},       {'o', 38},       {'n', 39},
      {'p', 41},           {'l', 42},       {'1', 56},          {'2', 59},       {RETROK_SPACE, 60}, {'q', 62}};
  for (const auto& m : map)
    if (g_keys(m.k)) return m.code;
  return 0x40;
}

uint8_t Read(void*, uint16_t a) {
  if (a >= 0xD000 && a < 0xE000) {   // I/O
    if (a >= 0xD800 && a < 0xDC00) return uint8_t(0xF0 | g.color[a & 0x3FF]);
    if (a >= 0xDC00 && a < 0xDD00) {   // CIA 1: port A ($DC00) = joystick 2, port B ($DC01) = joystick 1
      const int reg = a & 0x0F;
      if (reg == 0) return uint8_t(~g.joy[2]);
      if (reg == 1) return uint8_t(~g.joy[1]);
      return 0xFF;
    }
    if (a < 0xD400) return g.vic[a & 0x3F];
    return 0;
  }
  if (a == 0x00C5) return KeyCode();   // the last key pressed (the KERNAL's IRQ would keep it up to date)
  return g.ram[a];
}

void Write(void*, uint16_t a, uint8_t v) {
  if (a >= 0xD000 && a < 0xE000) {
    if (a >= 0xD800 && a < 0xDC00) g.color[a & 0x3FF] = v & 0x0F;
    else if (a < 0xD400) g.vic[a & 0x3F] = v;
    else if (a < 0xD800) {
      g.sid[a & 0x1F] = v;
      if (!g_quiet) g_sid_writes.push_back({g.cpu.cycles, uint8_t(a & 0x1F), v});
    }
    return;
  }
  g.ram[a] = v;
}

const m6502::Bus kBus{nullptr, Read, Write};

// The screen as the VIC shows it: standard / multicolour text from screen + colour memory and the character set
// ($D018 picks both in VIC bank 0), the border round it.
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
      uint8_t ch = g.ram[uint16_t(screen + row * 40 + col)], cl = g.color[row * 40 + col];
      if (swap) swap(row * 40 + col, &ch, &cl);
      const uint8_t* glyph = &g.ram[uint16_t(chars + ch * 8)];
      for (int y = 0; y < 8; ++y) {
        uint32_t* px = &out.pixels[size_t(kScreenY + row * 8 + y) * kPicW + kScreenX + col * 8];
        const uint8_t bits = glyph[y];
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

}  // namespace

bool Load(const std::string& prg, uint16_t start, std::string* err) {
  std::ifstream f(prg, std::ios::binary);
  const std::vector<uint8_t> d((std::istreambuf_iterator<char>(f)), {});
  if (d.size() < 3) { *err = "can't read " + prg; return false; }
  std::memset(&g, 0, sizeof g);
  const uint16_t at = uint16_t(d[0] | d[1] << 8);
  if (at + d.size() - 2 > 0x10000) { *err = prg + " doesn't fit in memory"; return false; }
  std::memcpy(&g.ram[at], d.data() + 2, d.size() - 2);
  if (start == 0 && at == 0x0801) {   // a BASIC stub: its first line's SYS <address>
    for (size_t i = 0x0805; i < 0x0820; ++i)
      if (g.ram[i] == 0x9E) {
        unsigned n = 0;
        for (size_t j = i + 1; j < i + 8; ++j)
          if (g.ram[j] >= '0' && g.ram[j] <= '9') n = n * 10 + (g.ram[j] - '0');
          else if (g.ram[j] != ' ' && g.ram[j] != '(') break;
        start = uint16_t(n);
        break;
      }
  }
  if (start == 0) { *err = prg + ": no start address (no SYS line)"; return false; }
  // The KERNAL routines a game may call while it sets itself up (IOINIT, RAMTAS, RESTOR, the screen editor's
  // init, CHROUT ...): RTS stubs - the game draws its screen itself and needs nothing they do.
  for (uint16_t k : {0xFDA3, 0xFD50, 0xFD15, 0xE518, 0xFFD2, 0xFF81, 0xFF84, 0xFF87, 0xFF8A, 0xFFE4, 0xFFE1})
    g.ram[k] = 0x60;
  g.vic[0x18] = 0x14;   // as the KERNAL leaves it: screen $0400, ROM characters ($1000)
  g.vic[0x20] = 14;
  g.vic[0x21] = 6;
  g.cpu.pc = start;
  g.cpu.s = 0xF6;       // (as after BASIC's SYS)
  g.cpu.p = 0x24;
  g_audio.clear();
  SidInit();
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
  // The KERNAL's timer IRQ (keyboard scan, clock, cursor) runs every 16421 cycles while interrupts are on (the game
  // CLIs at start): we don't run it, but its time is the game's speed - kIrqCycles of each frame's CPU time per IRQ
  // (measured against VICE's x64sc: the droid train's moves line up; tools note in NOTES.md).
  const int frame_cycles = g_time.frame_cycles;
  int budget = g_time.CpuCycles();
  g.irq_clock += frame_cycles;
  while (g.irq_clock >= g_time.irq_period) {
    g.irq_clock -= g_time.irq_period;
    if (!(g.cpu.p & 0x04)) budget -= kIrqCycles;
  }
  const int want = budget - g.cpu_carry;   // (the last frame's last instruction ran over by cpu_carry)
  const uint64_t start = g.cpu.cycles;
  // the observer told the clock (the frame's CPU work spread over its time): each time the CPU reaches the sync
  // address (the top of the game's main loop - its variables are all settled there), else after every slice
  const double base = g_clock;
  int ran = 0;
  if (g_observer && g_sync_pc) {
    while (ran < want && !g.cpu.jammed) {
      ran += m6502::Step(g.cpu, kBus);
      if (g.cpu.pc == g_sync_pc) g_observer(base + std::min(1.0, double(ran) / want));
    }
  } else {
    while (ran < want && !g.cpu.jammed) {
      ran += m6502::Run(g.cpu, kBus, std::min(kSliceCycles, want - ran));
      if (g_observer) g_observer(base + std::min(1.0, double(ran) / want));
    }
  }
  g_clock = base + 1;
  g.cpu_carry = ran - want;
  if (g_quiet) { Render(); return; }
  // The sound: the frame's real time is frame_cycles (the CPU had `ran` of them - the VIC and the KERNAL's IRQ took
  // the rest), so each register write lands at its share of the frame, then reSID runs to the frame's end.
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
double Clock() { return g_clock; }
void SetObserver(void (*observer)(double), uint16_t sync_pc) {
  g_observer = observer;
  g_sync_pc = sync_pc;
}
void RenderScreen(lr::Frame& out, CellFn swap) { RenderInto(out, swap); }

void DrawGlyph(lr::Frame& out, int x0, int y0, uint8_t ch, uint8_t cl) {
  const uint8_t d018 = g.vic[0x18], d016 = g.vic[0x16];
  const uint16_t chars = uint16_t(((d018 >> 1) & 7) * 0x800);
  const uint8_t* glyph = &g.ram[uint16_t(chars + ch * 8)];
  const bool multi = (d016 & 0x10) != 0 && (cl & 8);
  const uint32_t pal[4] = {0, kPalette[g.vic[0x22] & 15], kPalette[g.vic[0x23] & 15], kPalette[cl & 7]};
  for (int y = 0; y < 8; ++y) {
    const int py = kScreenY + y0 + y;
    if (py < 0 || py >= int(out.height)) continue;
    const uint8_t bits = glyph[y];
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
