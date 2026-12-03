// amiga.cpp - see amiga.h. Register behaviour from the Amiga Hardware Reference Manual (3rd edition).
#include "amiga.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace amiga {
namespace {

constexpr uint32_t kStubBase = 0xF80000;  // where the exception vectors point until the game sets its own: RTE
constexpr int kCpuPerLine = kLineCC * 2;  // 454 CPU cycles a line
constexpr double kEclock = kCpuHz / 10.0;
constexpr int kKeyTimeoutLines = kLines * 8;  // no handshake: the keyboard sends the next key anyway

uint32_t BE32(const uint8_t* p) { return uint32_t(p[0]) << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

// Custom register word indexes (address $DFF000 + 2 * index).
enum : uint16_t {
  DMACONR = 0x002 / 2, VPOSR = 0x004 / 2, VHPOSR = 0x006 / 2, JOY0DAT = 0x00A / 2, JOY1DAT = 0x00C / 2,
  CLXDAT = 0x00E / 2, ADKCONR = 0x010 / 2, POT0DAT = 0x012 / 2, POT1DAT = 0x014 / 2, POTINP = 0x016 / 2,
  SERDATR = 0x018 / 2, INTENAR = 0x01C / 2, INTREQR = 0x01E / 2,
  BLTCON0 = 0x040 / 2, BLTCON1 = 0x042 / 2, BLTAFWM = 0x044 / 2, BLTALWM = 0x046 / 2, BLTCPTH = 0x048 / 2,
  BLTBPTH = 0x04C / 2, BLTAPTH = 0x050 / 2, BLTDPTH = 0x054 / 2, BLTSIZE = 0x058 / 2, BLTCMOD = 0x060 / 2,
  BLTBMOD = 0x062 / 2, BLTAMOD = 0x064 / 2, BLTDMOD = 0x066 / 2, BLTCDAT = 0x070 / 2, BLTBDAT = 0x072 / 2,
  BLTADAT = 0x074 / 2, COP1LCH = 0x080 / 2, COP2LCH = 0x084 / 2, COPJMP1 = 0x088 / 2, COPJMP2 = 0x08A / 2,
  DIWSTRT = 0x08E / 2, DIWSTOP = 0x090 / 2, DDFSTRT = 0x092 / 2, DDFSTOP = 0x094 / 2, DMACON = 0x096 / 2,
  INTENA = 0x09A / 2, INTREQ = 0x09C / 2, ADKCON = 0x09E / 2, AUD0LCH = 0x0A0 / 2, BPL1PTH = 0x0E0 / 2,
  BPLCON0 = 0x100 / 2, BPLCON1 = 0x102 / 2, BPLCON2 = 0x104 / 2, BPL1MOD = 0x108 / 2, BPL2MOD = 0x10A / 2,
  SPR0PTH = 0x120 / 2, SPR0POS = 0x140 / 2, COLOR00 = 0x180 / 2, COPCON = 0x02E / 2, POTGO = 0x034 / 2,
};

// DMACON bits.
enum : uint16_t { kDmaAud = 0xF, kDmaSpr = 0x20, kDmaBlt = 0x40, kDmaCop = 0x80, kDmaBpl = 0x100, kDmaEn = 0x200 };

uint32_t Rgb12(uint16_t c) {
  const uint32_t r = (c >> 8) & 15, g = (c >> 4) & 15, b = c & 15;
  return 0xFF000000u | (r * 17) << 16 | (g * 17) << 8 | (b * 17);
}

uint16_t Minterm(uint8_t lf, uint16_t a, uint16_t b, uint16_t c) {
  uint16_t d = 0;
  if (lf & 0x01) d |= ~a & ~b & ~c;
  if (lf & 0x02) d |= ~a & ~b & c;
  if (lf & 0x04) d |= ~a & b & ~c;
  if (lf & 0x08) d |= ~a & b & c;
  if (lf & 0x10) d |= a & ~b & ~c;
  if (lf & 0x20) d |= a & ~b & c;
  if (lf & 0x40) d |= a & b & ~c;
  if (lf & 0x80) d |= a & b & c;
  return d;
}

}  // namespace

// ---- disk ----

bool ReadAdf(const std::vector<uint8_t>& d, std::map<std::string, std::vector<uint8_t>>* files, std::string* error) {
  constexpr int B = 512;
  if (d.size() < 1760 * B || std::memcmp(d.data(), "DOS", 3) != 0) return *error = "not an AmigaDOS disk", false;
  const bool ffs = d[3] & 1;
  auto blk = [&](uint32_t n) { return n < d.size() / B ? &d[size_t(n) * B] : nullptr; };
  auto L = [&](const uint8_t* b, int off) { return int32_t(BE32(b + (off >= 0 ? off : B + off))); };
  std::function<void(uint32_t, const std::string&, int)> walk = [&](uint32_t dir, const std::string& path, int depth) {
    const uint8_t* b = blk(dir);
    if (!b || depth > 8) return;
    for (int i = 0; i < 72; ++i) {
      for (uint32_t h = uint32_t(L(b, 24 + 4 * i)), guard = 0; h && guard < 1000; ++guard) {
        const uint8_t* e = blk(h);
        if (!e) break;
        const int n = std::min<int>(e[B - 80], 30);
        const std::string name = path + "/" + std::string(reinterpret_cast<const char*>(e + B - 79), n);
        if (L(e, -4) == 2) {
          walk(h, name, depth + 1);
        } else {
          std::vector<uint8_t> data;
          const uint32_t size = uint32_t(L(e, -188));
          for (const uint8_t* fb = e; fb && data.size() < size;) {
            const int count = L(fb, 8);
            for (int k = 0; k < count && k < 72; ++k) {
              const uint8_t* db = blk(uint32_t(L(fb, B - 204 - 4 * k)));
              if (!db) break;
              if (ffs) data.insert(data.end(), db, db + B);
              else data.insert(data.end(), db + 24, db + 24 + std::min(L(db, 12), 488));
            }
            const int32_t ext = L(fb, -8);
            fb = ext ? blk(uint32_t(ext)) : nullptr;
          }
          data.resize(std::min<size_t>(data.size(), size));
          (*files)[name] = std::move(data);
        }
        h = uint32_t(L(e, -16));
      }
    }
  };
  walk(880, "", 0);
  return true;
}

// ---- machine ----

Machine::Machine() : chip_(kChipSize), slow_(kSlowSize) {
  for (int v = 2; v < 64; ++v) {  // every vector to the RTE stub until the game sets its own
    const uint32_t a = kStubBase;
    chip_[v * 4] = uint8_t(a >> 24), chip_[v * 4 + 1] = uint8_t(a >> 16), chip_[v * 4 + 2] = uint8_t(a >> 8),
    chip_[v * 4 + 3] = uint8_t(a);
  }
  // CIA-A as AmigaOS leaves it for a program: the overlay off and the power LED bright (so the audio filter on).
  cia_[0].ddra = 0x03, cia_[0].pra = 0xFC;
  cpu::Init(this);
}

bool Machine::LoadProgram(const std::vector<uint8_t>& b, std::string* error) {
  auto be = [&](size_t o) { return o + 4 <= b.size() ? BE32(&b[o]) : 0u; };
  if (be(0) != 0x3F3) return *error = "not an AmigaDOS program", false;
  size_t o = 4;
  while (be(o)) o += 4 + 4 * be(o);  // resident library names
  o += 4;
  const uint32_t first = be(o + 4), last = be(o + 8);
  o += 12;
  std::vector<uint32_t> base, size;
  uint32_t at = kSlowBase + 0x1000;  // AmigaDOS puts a program in "fast" (here slow) RAM when it has some
  for (uint32_t i = 0; i <= last - first; ++i, o += 4) {
    const uint32_t longs = be(o) & 0x3FFFFFFF;
    base.push_back(at + 8);  // (DOS's segment list links before each hunk)
    size.push_back(longs * 4);
    at += (longs * 4 + 8 + 7) & ~7u;
  }
  if (at > kSlowBase + kSlowSize) return *error = "program too big", false;
  int h = -1;
  while (o + 4 <= b.size()) {
    const uint32_t t = be(o) & 0x3FFFFFFF;
    o += 4;
    if (t == 0x3E9 || t == 0x3EA) {  // CODE / DATA
      if (++h >= int(base.size())) break;
      const uint32_t n = be(o) * 4;
      o += 4;
      std::memcpy(Mem(base[h]), &b[o], std::min<size_t>(n, b.size() - o));
      o += n;
    } else if (t == 0x3EB) {  // BSS
      ++h, o += 4;
    } else if (t == 0x3EC) {  // RELOC32
      for (uint32_t c; (c = be(o)) != 0;) {
        const uint32_t to = be(o + 4);
        o += 8;
        for (uint32_t k = 0; k < c; ++k, o += 4) {
          uint8_t* p = Mem(base[h] + be(o));
          const uint32_t v = BE32(p) + base[to];
          p[0] = uint8_t(v >> 24), p[1] = uint8_t(v >> 16), p[2] = uint8_t(v >> 8), p[3] = uint8_t(v);
        }
      }
    } else if (t == 0x3F2) {  // END
    } else {
      break;
    }
  }
  // Started as DOS starts a program: user mode, its own stack, a0 = the command line.
  cpu::Set(cpu::SR, 0x0000);
  cpu::Set(cpu::USP, 0x7F000);
  cpu::Set(cpu::A7, 0x7F000);
  cpu::Set(cpu::SSP, 0x7FF00);
  cpu::Set(cpu::A0, 0);
  cpu::Set(cpu::D0, 0);
  cpu::Set(cpu::PC, base[0]);
  return true;
}

uint8_t* Machine::Mem(uint32_t a) {
  a &= 0xFFFFFF;
  if (a < 0x200000) return &chip_[a & (kChipSize - 1)];
  if (a >= kSlowBase && a < kSlowBase + kSlowSize) return &slow_[a - kSlowBase];
  return nullptr;
}

uint32_t Machine::Read8(uint32_t a) {
  a &= 0xFFFFFF;
  if (uint8_t* p = Mem(a)) return *p;
  if (a >= 0xDFF000 && a < 0xE00000) {
    const uint16_t w = CustomRead((a & 0x1FE) / 2);
    return a & 1 ? w & 0xFF : w >> 8;
  }
  if ((a & 0xFFF000) == 0xBFE000 && (a & 1)) return CiaRead(0, (a >> 8) & 15);
  if ((a & 0xFFF000) == 0xBFD000 && !(a & 1)) return CiaRead(1, (a >> 8) & 15);
  if (a >= kStubBase && a < kStubBase + 2) return a == kStubBase ? 0x4E : 0x73;  // RTE
  return 0;
}

uint32_t Machine::Read16(uint32_t a) {
  a &= 0xFFFFFE;
  if (uint8_t* p = Mem(a)) return uint32_t(p[0]) << 8 | p[1];
  if (a >= 0xDFF000 && a < 0xE00000) return CustomRead((a & 0x1FE) / 2);
  if (a == kStubBase) return 0x4E73;
  return Read8(a) << 8 | Read8(a + 1);
}

void Machine::Write8(uint32_t a, uint8_t v) {
  a &= 0xFFFFFF;
  if (uint8_t* p = Mem(a)) { *p = v; return; }
  if (a >= 0xDFF000 && a < 0xE00000) {  // a byte write to a custom register writes the byte to both halves
    CustomWrite((a & 0x1FE) / 2, uint16_t(v << 8 | v));
    return;
  }
  if ((a & 0xFFF000) == 0xBFE000 && (a & 1)) return CiaWrite(0, (a >> 8) & 15, v);
  if ((a & 0xFFF000) == 0xBFD000 && !(a & 1)) return CiaWrite(1, (a >> 8) & 15, v);
}

void Machine::Write16(uint32_t a, uint16_t v) {
  a &= 0xFFFFFE;
  if (uint8_t* p = Mem(a)) { p[0] = uint8_t(v >> 8), p[1] = uint8_t(v); return; }
  if (a >= 0xDFF000 && a < 0xE00000) return CustomWrite((a & 0x1FE) / 2, v);
  Write8(a, uint8_t(v >> 8));
  Write8(a + 1, uint8_t(v));
}

int Machine::InterruptAck(int level) { return -1; }  // autovectors (Musashi: M68K_INT_ACK_AUTOVECTOR)

bool Machine::IllegalOpcode(int opcode) {
  const uint32_t pc = cpu::Get(cpu::PPC) & 0xFFFFFF;
  auto h = hooks_.find(pc);
  if (h == hooks_.end()) return false;
  h->second.fn(*this);
  return true;
}

void Machine::Hook(uint32_t addr, std::function<void(Machine&)> fn) {
  addr &= 0xFFFFFF;
  uint8_t* p = Mem(addr);
  if (!p) return;
  HookEntry e{std::move(fn), uint16_t(p[0] << 8 | p[1])};
  if (auto old = hooks_.find(addr); old != hooks_.end() && e.orig == 0x4AFC) e.orig = old->second.orig;  // again
  p[0] = 0x4A, p[1] = 0xFC;  // ILLEGAL
  hooks_[addr] = std::move(e);
}

// ---- savestates ----

namespace {
constexpr uint32_t kStateVersion = 2;  // (2: the line colours)
struct StateWriter {
  std::vector<uint8_t>* out;
  template <class T>
  StateWriter& operator()(const T& v) {
    static_assert(std::is_trivially_copyable_v<T>);
    const uint8_t* b = reinterpret_cast<const uint8_t*>(&v);
    out->insert(out->end(), b, b + sizeof v);
    return *this;
  }
  template <class T>
  StateWriter& operator()(const std::vector<T>& v) {
    return (*this)(uint32_t(v.size())), Raw(v.data(), v.size() * sizeof(T));
  }
  StateWriter& operator()(const std::deque<uint8_t>& d) {
    (*this)(uint32_t(d.size()));
    for (uint8_t b : d) (*this)(b);
    return *this;
  }
  StateWriter& Raw(const void* p, size_t n) {
    const uint8_t* b = static_cast<const uint8_t*>(p);
    out->insert(out->end(), b, b + n);
    return *this;
  }
};
struct StateReader {
  const std::vector<uint8_t>& in;
  size_t at = 0;
  bool ok = true;
  template <class T>
  StateReader& operator()(T& v) {
    static_assert(std::is_trivially_copyable_v<T>);
    return Raw(&v, sizeof v);
  }
  template <class T>
  StateReader& operator()(std::vector<T>& v) {
    uint32_t n = 0;
    (*this)(n);
    if (!ok || n != v.size()) return ok = false, *this;  // (RAM, the picture: their sizes are fixed)
    return Raw(v.data(), n * sizeof(T));
  }
  StateReader& operator()(std::deque<uint8_t>& d) {
    uint32_t n = 0;
    (*this)(n);
    if (!ok || n > 4096) return ok = false, *this;
    d.assign(n, 0);
    for (uint8_t& b : d) (*this)(b);
    return *this;
  }
  StateReader& Raw(void* p, size_t n) {
    if (!ok || at + n > in.size()) return ok = false, *this;
    std::memcpy(p, in.data() + at, n), at += n;
    return *this;
  }
};
}  // namespace

// Every member that makes up the machine's state. Left out: hooks_ (the live ones stay), audio_ (cleared),
// sample_rate_ (a setting), custom_writes / log_custom / io_logged_ (tests), the public flags.
template <class Io>
void Machine::StateFields(Io& io) {
  io(chip_)(slow_)(speed_)(frames_)(line_)(cpu_line_start_);
  io(dmacon_)(intena_)(intreq_)(adkcon_)(r_)(bzero_);
  io(cop_pc_)(cop_waiting_)(cop_done_)(cop_w1_)(cop_w2_);
  io(frame_)(line_colours_)(drawing_colours_)(bplpt_)(frame_bpl1_)(spr_)(diw_x0_)(diw_x1_)(diw_y0_)(diw_y1_);
  io(bltpt_)(voice_)(audio_acc_)(led_)(rc_)(cia_)(keys_)(key_wait_);
  io(mouse_x_)(mouse_y_)(mouse_buttons_)(joy1_);
}

void Machine::SaveState(std::vector<uint8_t>* out) {
  StateWriter w{out};
  w(kStateVersion);
  // RAM without the hooks' patches.
  std::vector<std::pair<uint8_t*, uint16_t>> patched;
  for (auto& [addr, h] : hooks_)
    if (uint8_t* p = Mem(addr); p && p[0] == 0x4A && p[1] == 0xFC) patched.push_back({p, h.orig});
  for (auto& [p, orig] : patched) p[0] = uint8_t(orig >> 8), p[1] = uint8_t(orig);
  StateFields(w);
  for (auto& [p, orig] : patched) p[0] = 0x4A, p[1] = 0xFC;
}

bool Machine::LoadState(const std::vector<uint8_t>& in, std::string* error) {
  StateReader r{in};
  uint32_t version = 0;
  r(version);
  if (!r.ok || version != kStateVersion) return *error = "made by another version", false;
  Machine copy = *this;  // (into a copy first: a damaged file changes nothing)
  copy.StateFields(r);
  if (!r.ok || r.at != in.size()) return *error = "damaged", false;
  copy.audio_.clear();
  *this = std::move(copy);
  for (auto& [addr, h] : hooks_)  // the hooks back where their instructions are
    if (uint8_t* p = Mem(addr); p && (p[0] << 8 | p[1]) == h.orig) p[0] = 0x4A, p[1] = 0xFC;
  return true;
}

// ---- input ----

void Machine::MouseInput(int dx, int dy, uint8_t buttons) {
  mouse_x_ = uint8_t(mouse_x_ + dx);
  mouse_y_ = uint8_t(mouse_y_ + dy);
  mouse_buttons_ = uint8_t((buttons & 2 ? 1 : 0) | (buttons & 1 ? 2 : 0));  // (kept as bit 0 left, bit 1 right)
}

void Machine::KeyEvent(uint8_t rawkey, bool down) { keys_.push_back(uint8_t((rawkey & 0x7F) | (down ? 0 : 0x80))); }

// ---- custom chips ----

int Machine::BeamH() const {
  const int c = cpu::CyclesRun() / speed_;
  return std::min(kLineCC - 1, (cpu_line_start_ + c) / 2);
}

uint16_t Machine::CustomRead(uint32_t reg) {
  switch (reg) {
    case DMACONR: return uint16_t((dmacon_ & 0x07FF) | (bzero_ ? 0x2000 : 0));
    case VPOSR: return uint16_t((line_ >> 8) & 1);  // OCS PAL Agnus (id 0), long frames
    case VHPOSR: return uint16_t((line_ & 0xFF) << 8 | (BeamH() & 0xFF));
    case JOY0DAT: return uint16_t(mouse_y_ << 8 | mouse_x_);
    case JOY1DAT: {
      const bool u = joy1_ & 1, d = joy1_ & 2, l = joy1_ & 4, r = joy1_ & 8;
      return uint16_t((l ? 0x200 : 0) | (r ? 0x2 : 0) | ((u ^ l) ? 0x100 : 0) | ((d ^ r) ? 0x1 : 0));
    }
    case CLXDAT: return 0;
    case ADKCONR: return adkcon_;
    case POTINP: {  // right mouse button: DATLY (bit 10) low when pressed
      uint16_t v = 0xFFFF;
      if (mouse_buttons_ & 2) v &= ~0x0400;
      return v;
    }
    case SERDATR: return 0x3000;  // transmit buffer empty
    case INTENAR: return intena_;
    case INTREQR: return intreq_;
    default:
      if (reg == BLTDPTH || reg == BLTDPTH + 1) return 0;
      return 0;
  }
}

void Machine::UpdateIrq() {
  const uint16_t on = (intena_ & 0x4000) ? (intena_ & intreq_ & 0x3FFF) : 0;
  int level = 0;
  if (on & 0x2000) level = 6;
  else if (on & 0x1800) level = 5;
  else if (on & 0x0780) level = 4;
  else if (on & 0x0070) level = 3;
  else if (on & 0x0008) level = 2;
  else if (on & 0x0007) level = 1;
  cpu::SetIrq(level);
}

void Machine::CustomWrite(uint32_t reg, uint16_t v, bool copper) {
  reg &= 0xFF;
  ++custom_writes[uint16_t(reg * 2)];
  if (log_custom > 0) {
    --log_custom;
    std::fprintf(stderr, "amiga: %s $DFF%03X = %04X (line %d)\n", copper ? "cop" : "cpu", reg * 2, v, line_);
  }
  r_[reg] = v;
  auto set_clr = [](uint16_t& r, uint16_t v) { r = (v & 0x8000) ? (r | (v & 0x7FFF)) : (r & ~v); };
  switch (reg) {
    case DMACON: {
      const uint16_t before = dmacon_;
      set_clr(dmacon_, v);
      AudioDmaChanged(before);
      break;
    }
    case INTENA: set_clr(intena_, v); UpdateIrq(); break;
    case INTREQ: set_clr(intreq_, v); UpdateIrq(); break;
    case ADKCON: set_clr(adkcon_, v); break;
    case COPJMP1: cop_pc_ = (uint32_t(r_[COP1LCH]) << 16 | r_[COP1LCH + 1]) & 0x7FFFE, cop_waiting_ = cop_done_ = false; break;
    case COPJMP2: cop_pc_ = (uint32_t(r_[COP2LCH]) << 16 | r_[COP2LCH + 1]) & 0x7FFFE, cop_waiting_ = cop_done_ = false; break;
    case DIWSTRT: diw_y0_ = v >> 8, diw_x0_ = v & 0xFF; break;
    case DIWSTOP:
      diw_y1_ = (v >> 8) | ((v & 0x8000) ? 0 : 0x100);
      diw_x1_ = (v & 0xFF) | 0x100;
      break;
    case BLTSIZE: Blit(); break;
    default:
      if (reg >= BPL1PTH && reg < BPL1PTH + 12) {
        const int p = (reg - BPL1PTH) / 2;
        bplpt_[p] = (uint32_t(r_[BPL1PTH + p * 2]) << 16 | r_[BPL1PTH + p * 2 + 1]) & 0x7FFFE;
      } else if (reg >= SPR0PTH && reg < SPR0PTH + 16) {
        const int s = (reg - SPR0PTH) / 2;
        spr_[s].pt = (uint32_t(r_[SPR0PTH + s * 2]) << 16 | r_[SPR0PTH + s * 2 + 1]) & 0x7FFFE;
      } else if (reg >= SPR0POS && reg < SPR0POS + 32) {  // CPU / copper writing a sprite's registers directly
        const int s = (reg - SPR0POS) / 4, k = (reg - SPR0POS) & 3;
        Sprite& sp = spr_[s];
        if (k == 0) sp.hstart = (sp.hstart & 1) | ((v & 0xFF) << 1), sp.vstart = (sp.vstart & 0x100) | (v >> 8);
        else if (k == 1) {
          sp.vstop = (v >> 8) | ((v & 2) << 7);
          sp.vstart = (sp.vstart & 0xFF) | ((v & 4) << 6);
          sp.hstart = (sp.hstart & ~1) | (v & 1);
          sp.attached = v & 0x80;
          sp.armed = false;
        } else if (k == 2) sp.data = v, sp.armed = true;
        else sp.datb = v;
      } else if (reg >= AUD0LCH && reg < AUD0LCH + 32) {
        // AUDxLC / LEN / PER / VOL: read when a voice (re)starts; nothing to do now
      }
      break;
  }
}

// ---- copper ----

void Machine::CopperRun(int line, int hpos) {
  if (!(dmacon_ & kDmaEn) || !(dmacon_ & kDmaCop) || cop_done_) return;
  for (int guard = 0; guard < 4000; ++guard) {
    if (cop_waiting_) {
      const int vp = cop_w1_ >> 8, hp = cop_w1_ & 0xFE;
      const int ve = ((cop_w2_ >> 8) & 0x7F) | 0x80, he = cop_w2_ & 0xFE;
      const int v8 = line & 0xFF;
      const bool past = (v8 & ve) > (vp & ve) || ((v8 & ve) == (vp & ve) && (hpos & he) >= (hp & he));
      if (line > 255 && vp == 0xFF) {  // waiting for the end of line 255 once we're past it
      } else if (!past) {
        return;
      }
      cop_waiting_ = false;
      if (cop_w2_ & 1) {  // SKIP: past = skip the next instruction
        cop_pc_ += 4;
        continue;
      }
    }
    const uint16_t w1 = ChipWord(cop_pc_), w2 = ChipWord(cop_pc_ + 2);
    cop_pc_ = (cop_pc_ + 4) & 0x7FFFE;
    if (!(w1 & 1)) {  // MOVE
      const uint32_t reg = (w1 & 0x1FE) / 2;
      if (reg < 0x20 || (reg < 0x40 && !(r_[COPCON] & 2))) {  // protected register: the copper stops
        cop_done_ = true;
        return;
      }
      CustomWrite(reg, w2, true);
      if (reg == COPJMP1 || reg == COPJMP2) continue;
    } else {  // WAIT / SKIP
      if (w1 == 0xFFFF && w2 == 0xFFFE) { cop_done_ = true; return; }
      cop_w1_ = w1, cop_w2_ = w2;
      cop_waiting_ = true;
      if (w2 & 1) {  // SKIP: evaluated now
        const int vp = w1 >> 8, hp = w1 & 0xFE, ve = ((w2 >> 8) & 0x7F) | 0x80, he = w2 & 0xFE, v8 = line & 0xFF;
        const bool past = (v8 & ve) > (vp & ve) || ((v8 & ve) == (vp & ve) && (hpos & he) >= (hp & he));
        cop_waiting_ = false;
        if (past) cop_pc_ = (cop_pc_ + 4) & 0x7FFFE;
      }
    }
  }
}

// ---- frame ----

bool Machine::RunFrame() {
  for (line_ = 0; line_ < kLines; ++line_) {
    if (line_ == 0) {
      intreq_ |= 0x20;  // VERTB
      UpdateIrq();
      cop_pc_ = (uint32_t(r_[COP1LCH]) << 16 | r_[COP1LCH + 1]) & 0x7FFFE;
      cop_waiting_ = cop_done_ = false;
      CiaTod(0);
      for (Sprite& s : spr_) s.armed = false, s.done = false;
    }
    CopperRun(line_, 0x30);
    SpriteLine(line_);
    if (line_ >= kCanvasY0 && line_ < kCanvasY0 + kCanvasH && !sandbox) RenderLine(line_);
    // the CPU: one line's time
    cpu_line_start_ = 0;
    for (int run = 0, want = kCpuPerLine * speed_; run < want;) {
      const int n = cpu::Execute(want - run);
      run += n;
      cpu_line_start_ = run / speed_;
    }
    CopperRun(line_, 0xE2);
    CiaTick(0, 0), CiaTick(1, 0);
    CiaTod(1);
    AudioRun(kLineCC);
    // The keyboard: one key into CIA-A's serial register, the next only after the program's handshake (CRA's
    // SPMODE pulsed to output: a game that polls once a frame gets every key) or, as the real keyboard, a timeout.
    if (key_wait_ > 0) --key_wait_;
    if (!keys_.empty() && key_wait_ == 0) {
      uint8_t k = keys_.front();
      keys_.pop_front();
      const uint8_t rot = uint8_t((k << 1) | (k >> 7));
      cia_[0].sdr = uint8_t(~rot);
      CiaInterrupt(0, 8);
      key_wait_ = kKeyTimeoutLines;
    }
  }
  if (!sandbox) frame_ = drawing_, line_colours_ = drawing_colours_;
  ++frames_;
  return true;
}

int Machine::WindowX() const { return std::clamp(diw_x0_ - kCanvasX0, 0, kCanvasW); }
int Machine::WindowY() const { return std::clamp(diw_y0_ - kCanvasY0, 0, kCanvasH); }
int Machine::WindowW() const { return std::clamp(diw_x1_ - diw_x0_, 0, kCanvasW - WindowX()); }
int Machine::WindowH() const { return std::clamp(diw_y1_ - diw_y0_, 0, kCanvasH - WindowY()); }

void Machine::SpriteLine(int line) {
  if (!(dmacon_ & kDmaEn) || !(dmacon_ & kDmaSpr) || line < 25) return;
  for (Sprite& s : spr_) {
    if (s.done) continue;
    if (line == 25 || (s.armed && line == s.vstop)) {  // fetch POS / CTL
      const uint16_t pos = ChipWord(s.pt), ctl = ChipWord(s.pt + 2);
      s.pt = (s.pt + 4) & 0x7FFFE;
      s.vstart = (pos >> 8) | ((ctl & 4) << 6);
      s.vstop = (ctl >> 8) | ((ctl & 2) << 7);
      s.hstart = ((pos & 0xFF) << 1) | (ctl & 1);
      s.attached = ctl & 0x80;
      s.armed = true;
      s.data = s.datb = 0;
      if (pos == 0 && ctl == 0) s.done = true, s.armed = false;
      if (line == 25 && s.vstart <= line) {}  // starts on a later line
      continue;
    }
    if (s.armed && line >= s.vstart && line < s.vstop) {
      s.data = ChipWord(s.pt), s.datb = ChipWord(s.pt + 2);
      s.pt = (s.pt + 4) & 0x7FFFE;
    } else if (s.armed && line >= s.vstop) {
      s.data = s.datb = 0;
    }
  }
}

void Machine::RenderLine(int line) {
  uint32_t* out = &drawing_[size_t(line - kCanvasY0) * kCanvasW];
  const uint16_t* col = &r_[COLOR00];
  const uint32_t border = Rgb12(col[0]);
  std::fill(out, out + kCanvasW, border);
  uint8_t idx[kCanvasW + 64];
  std::memset(idx, 0, sizeof idx);
  const uint16_t con0 = r_[BPLCON0];
  const int planes = (con0 >> 12) & 7;
  const bool hires = con0 & 0x8000, dpf = con0 & 0x400, ham = con0 & 0x800;
  const bool in_v = line >= diw_y0_ && line < diw_y1_;
  const bool bpl = (dmacon_ & kDmaEn) && (dmacon_ & kDmaBpl) && planes > 0 && in_v;
  if (bpl && line == diw_y0_) frame_bpl1_ = bplpt_[0];
  if (in_v && line - diw_y0_ < kLineColourRows)  // the colours as the line starts (the remaster's rasters)
    for (int i = 0; i < 16; ++i) drawing_colours_[size_t(line - diw_y0_) * 16 + i] = Rgb12(col[i]);
  if (bpl) {
    const int ddf0 = r_[DDFSTRT] & 0xFC, ddf1 = r_[DDFSTOP] & 0xFC;
    const int words = std::max(0, (ddf1 - ddf0) / (hires ? 4 : 8) + 1) * (hires ? 1 : 1);
    const int x0 = ddf0 * 2 + 17 - kCanvasX0;  // first pixel, canvas lowres x
    const int scroll1 = r_[BPLCON1] & 15, scroll2 = (r_[BPLCON1] >> 4) & 15;
    const int px_per_word = hires ? 8 : 16;  // lowres pixels a fetched word covers
    for (int p = 0; p < planes && p < 6; ++p) {
      const int scroll = (p & 1) ? scroll2 : scroll1;
      uint32_t pt = bplpt_[p];
      for (int w = 0; w < words; ++w) {
        const uint16_t data = ChipWord(pt);
        pt += 2;
        for (int b = 0; b < 16; ++b) {
          if (!(data & (0x8000 >> b))) continue;
          const int x = x0 + scroll + w * px_per_word + (hires ? b / 2 : b);
          if (x >= 0 && x < kCanvasW) idx[x] |= uint8_t(1 << p);
        }
      }
      const int16_t mod = int16_t((p & 1) ? r_[BPL2MOD] : r_[BPL1MOD]);
      bplpt_[p] = (pt + mod) & 0x7FFFE;
    }
  }
  // playfield colours inside the window
  const int wx0 = diw_x0_ - kCanvasX0, wx1 = diw_x1_ - kCanvasX0;
  uint32_t ham_prev = col[0];
  for (int x = 0; x < kCanvasW; ++x) {
    if (!bpl || x < wx0 || x >= wx1) continue;
    const int i = idx[x];
    if (ham && planes == 6) {
      const int ctl = i >> 4, v = i & 15;
      uint32_t c = ham_prev;
      if (ctl == 0) c = col[v];
      else if (ctl == 1) c = (c & 0xFF0) | v;
      else if (ctl == 2) c = (c & 0x0FF) | (v << 8);
      else c = (c & 0xF0F) | (v << 4);
      ham_prev = c;
      out[x] = Rgb12(uint16_t(c));
    } else if (dpf) {
      const int pf1 = (i & 1) | ((i >> 1) & 2) | ((i >> 2) & 4), pf2 = ((i >> 1) & 1) | ((i >> 2) & 2) | ((i >> 3) & 4);
      const bool pf2_front = r_[BPLCON2] & 0x40;
      int c = 0;
      if (pf2_front) c = pf2 ? 8 + pf2 : (pf1 ? pf1 : 0);
      else c = pf1 ? pf1 : (pf2 ? 8 + pf2 : 0);
      out[x] = Rgb12(col[c]);
    } else if (planes == 6 && i >= 32) {  // extra half-brite
      const uint16_t c = col[i & 31];
      out[x] = Rgb12(uint16_t((c >> 1) & 0x777));
    } else {
      out[x] = Rgb12(col[i & 31]);
    }
  }
  // sprites (in front of the playfields; sprite 0 highest)
  if ((dmacon_ & kDmaEn) && (dmacon_ & kDmaSpr)) {
    for (int s = 7; s >= 0; --s) {
      const Sprite& sp = spr_[s];
      if (!sp.armed || line < sp.vstart || line >= sp.vstop) continue;
      if ((s & 1) && sp.attached) {
        const Sprite& ev = spr_[s - 1];
        for (int b = 0; b < 16; ++b) {
          const int x = sp.hstart + 1 + b - kCanvasX0;
          if (x < 0 || x >= kCanvasW || x < wx0 || x >= wx1) continue;
          const int v = ((ev.data >> (15 - b)) & 1) | (((ev.datb >> (15 - b)) & 1) << 1) |
                        (((sp.data >> (15 - b)) & 1) << 2) | (((sp.datb >> (15 - b)) & 1) << 3);
          if (v) out[x] = Rgb12(col[16 + v]);
        }
        continue;
      }
      if (!(s & 1) && s + 1 < 8 && spr_[s + 1].attached && spr_[s + 1].armed) continue;  // drawn with its pair
      const int base = 16 + (s / 2) * 4;
      for (int b = 0; b < 16; ++b) {
        const int x = sp.hstart + 1 + b - kCanvasX0;
        if (x < 0 || x >= kCanvasW || x < wx0 || x >= wx1) continue;
        const int v = ((sp.data >> (15 - b)) & 1) | (((sp.datb >> (15 - b)) & 1) << 1);
        if (v) out[x] = Rgb12(col[base + v]);
      }
    }
  }
}

// ---- blitter ----

void Machine::Blit() {
  const uint16_t size = r_[BLTSIZE];
  for (int c = 0; c < 4; ++c) {
    static const int regs[4] = {BLTAPTH, BLTBPTH, BLTCPTH, BLTDPTH};
    bltpt_[c] = (uint32_t(r_[regs[c]]) << 16 | r_[regs[c] + 1]) & 0x7FFFE;
  }
  if (r_[BLTCON1] & 1) {
    BlitLine();
  } else {
    const int h = (size >> 6) ? (size >> 6) : 1024, w = (size & 63) ? (size & 63) : 64;
    const uint16_t con0 = r_[BLTCON0], con1 = r_[BLTCON1];
    const bool use_a = con0 & 0x800, use_b = con0 & 0x400, use_c = con0 & 0x200, use_d = con0 & 0x100;
    const int ash = con0 >> 12, bsh = con1 >> 12;
    const bool desc = con1 & 2, ife = con1 & 8, efe = con1 & 16, fci = con1 & 4;
    const uint8_t lf = uint8_t(con0);
    const int step = desc ? -2 : 2;
    const int16_t amod = int16_t(r_[BLTAMOD]), bmod = int16_t(r_[BLTBMOD]), cmod = int16_t(r_[BLTCMOD]),
                  dmod = int16_t(r_[BLTDMOD]);
    uint16_t adat = r_[BLTADAT], bdat = r_[BLTBDAT], cdat = r_[BLTCDAT];
    uint16_t aprev = 0, bprev = 0;
    bool zero = true;
    for (int y = 0; y < h; ++y) {
      bool carry = fci;
      for (int x = 0; x < w; ++x) {
        if (use_a) adat = ChipWord(bltpt_[0]), bltpt_[0] += step;
        if (use_b) bdat = ChipWord(bltpt_[1]), bltpt_[1] += step;
        if (use_c) cdat = ChipWord(bltpt_[2]), bltpt_[2] += step;
        uint16_t a = adat;
        if (x == 0) a &= r_[BLTAFWM];
        if (x == w - 1) a &= r_[BLTALWM];
        uint16_t as, bs;
        if (!desc) {
          as = uint16_t((uint32_t(aprev) << 16 | a) >> ash);
          bs = uint16_t((uint32_t(bprev) << 16 | bdat) >> bsh);
        } else {
          as = uint16_t((uint32_t(a) << 16 | aprev) >> (16 - ash));
          bs = uint16_t((uint32_t(bdat) << 16 | bprev) >> (16 - bsh));
        }
        aprev = a, bprev = bdat;
        uint16_t d = Minterm(lf, as, bs, cdat);
        if (desc && (ife || efe)) {
          uint16_t out = 0;
          for (int bit = 0; bit < 16; ++bit) {
            const bool b = (d >> bit) & 1;
            if (b) carry = !carry;
            if (efe ? carry : (carry || b)) out |= uint16_t(1 << bit);
          }
          d = out;
        }
        if (d) zero = false;
        if (use_d) PutChipWord(bltpt_[3], d), bltpt_[3] += step;
      }
      if (use_a) bltpt_[0] += desc ? -amod : amod;
      if (use_b) bltpt_[1] += desc ? -bmod : bmod;
      if (use_c) bltpt_[2] += desc ? -cmod : cmod;
      if (use_d) bltpt_[3] += desc ? -dmod : dmod;
    }
    bzero_ = zero;
    r_[BLTADAT] = adat, r_[BLTBDAT] = bdat, r_[BLTCDAT] = cdat;
  }
  // the pointers as the blit left them (games read none of them back, but continue from them)
  static const int regs[4] = {BLTAPTH, BLTBPTH, BLTCPTH, BLTDPTH};
  for (int c = 0; c < 4; ++c) r_[regs[c]] = uint16_t(bltpt_[c] >> 16), r_[regs[c] + 1] = uint16_t(bltpt_[c]);
  intreq_ |= 0x40;  // BLIT done (at once: the blitter takes no time here)
  UpdateIrq();
}

void Machine::BlitLine() {
  const uint16_t con0 = r_[BLTCON0], con1 = r_[BLTCON1];
  const int len = (r_[BLTSIZE] >> 6) ? (r_[BLTSIZE] >> 6) : 1024;
  const uint8_t lf = uint8_t(con0);
  int shift = con0 >> 12;            // the pixel's bit in the word
  int tshift = con1 >> 12;           // texture rotation
  uint32_t pt = bltpt_[2];           // C (and D) address
  int16_t err = int16_t(r_[BLTAPTH + 1]);
  bool sign = con1 & 0x40;
  const bool sud = con1 & 0x10, sul = con1 & 0x08, aul = con1 & 0x04, sing = con1 & 0x02;
  const int16_t amod = int16_t(r_[BLTAMOD]), bmod = int16_t(r_[BLTBMOD]), cmod = int16_t(r_[BLTCMOD]);
  const uint16_t adat = r_[BLTADAT], bdat = r_[BLTBDAT];
  bool dot_this_row = false;
  bool zero = true;
  auto incx = [&] { if (++shift == 16) shift = 0, pt += 2; };
  auto decx = [&] { if (--shift < 0) shift = 15, pt -= 2; };
  auto incy = [&] { pt += cmod; dot_this_row = false; };
  auto decy = [&] { pt -= cmod; dot_this_row = false; };
  for (int i = 0; i < len; ++i) {
    const uint16_t a = uint16_t(adat >> shift);
    const uint16_t b = ((bdat >> tshift) & 1) ? 0xFFFF : 0;
    const uint16_t c = ChipWord(pt);
    uint16_t d = Minterm(lf, a, b, c);
    if (sing && dot_this_row) d = c;
    if (d != c || !sing || !dot_this_row) {
      PutChipWord(pt, d);
      if (d) zero = false;
    }
    dot_this_row = true;
    tshift = (tshift - 1) & 15;
    if (!sign) {  // error >= 0: the minor step
      err = int16_t(err + amod);
      if (sud) { if (sul) decx(); else incx(); }
      else { if (sul) decy(); else incy(); }
    } else {
      err = int16_t(err + bmod);
    }
    if (sud) { if (aul) decy(); else incy(); }
    else { if (aul) decx(); else incx(); }
    sign = err < 0;
  }
  bzero_ = zero;
  r_[BLTAPTH + 1] = uint16_t(err);
}

// ---- audio ----

void Machine::AudioDmaChanged(uint16_t before) {
  const bool en = dmacon_ & kDmaEn, was_en = before & kDmaEn;
  for (int ch = 0; ch < 4; ++ch) {
    const bool on = en && (dmacon_ & (1 << ch)), was = was_en && (before & (1 << ch));
    Voice& vc = voice_[ch];
    if (on && !was) {  // start: latch the location and length, raise the voice's interrupt
      const int base = AUD0LCH + ch * 8;
      vc.pt = (uint32_t(r_[base]) << 16 | r_[base + 1]) & 0x7FFFE;
      vc.len = r_[base + 2] ? r_[base + 2] : 0x10000;
      vc.byte = 2;  // fetch at once
      vc.cc = 0;
      vc.on = true;
      intreq_ |= uint16_t(0x80 << ch);
      UpdateIrq();
    } else if (!on && was) {
      vc.on = false;
      vc.sample = 0;
    }
  }
}

// Paula's output, one sample at our rate at a time: each voice's level averaged over the sample's time (its bytes
// step at the voice's period: a box filter, no aliasing from point sampling), then the A500's filters - the fixed RC
// low-pass (~4.4 kHz, 6 dB / octave) and the "LED" filter (a 12 dB / octave Butterworth at ~3.3 kHz), on while the
// power LED is bright (CIA-A PRA bit 1 low), as the game leaves it.
void Machine::AudioRun(int cc) {
  const double cc_per_sample = (kCpuHz / 2.0) / sample_rate_;
  audio_acc_ += cc;
  while (audio_acc_ >= cc_per_sample) {
    audio_acc_ -= cc_per_sample;
    float lr[2] = {0, 0};
    for (int ch = 0; ch < 4; ++ch) {
      Voice& vc = voice_[ch];
      const int base = AUD0LCH + ch * 8;
      double level = 0;  // the voice's byte, averaged over this sample
      if (vc.on) {
        const int per = std::max<int>(r_[base + 3], 124);
        double left = cc_per_sample;
        while (left > 0) {
          if (vc.cc > 0) {
            const double step = std::min<double>(left, vc.cc);
            level += vc.sample * step;
            vc.cc -= step, left -= step;
            continue;
          }
          vc.cc += per;
          if (vc.byte >= 2) {  // next word
            if (vc.len <= 0) {  // block done: loop from the location latched again
              vc.pt = (uint32_t(r_[base]) << 16 | r_[base + 1]) & 0x7FFFE;
              vc.len = r_[base + 2] ? r_[base + 2] : 0x10000;
              intreq_ |= uint16_t(0x80 << ch);
              UpdateIrq();
            }
            vc.word = ChipWord(vc.pt);
            vc.pt = (vc.pt + 2) & 0x7FFFE;
            --vc.len;
            vc.byte = 0;
          }
          vc.sample = int8_t(vc.byte == 0 ? vc.word >> 8 : vc.word & 0xFF);
          ++vc.byte;
        }
        level /= cc_per_sample;
      }
      const int vol = std::min<int>(r_[base + 4] & 0x7F, 64);
      lr[(ch == 0 || ch == 3) ? 0 : 1] += float(level * vol / (128.0 * 64.0 * 2.0));
    }
    if (sandbox) continue;
    if (filter_rate_ != sample_rate_) {  // the filters' coefficients for our rate
      filter_rate_ = sample_rate_;
      const double pi = 3.14159265358979;
      rc_k_ = float(1.0 - std::exp(-2.0 * pi * 4420.0 / sample_rate_));
      const double w = std::tan(pi * 3275.0 / sample_rate_), q = std::sqrt(2.0);  // bilinear Butterworth
      const double n = 1.0 / (1.0 + q * w + w * w);
      led_b0_ = float(w * w * n), led_a1_ = float(2.0 * (w * w - 1.0) * n), led_a2_ = float((1.0 - q * w + w * w) * n);
    }
    const bool led = !((cia_[0].pra | ~cia_[0].ddra) & 2);
    for (int s = 0; s < 2; ++s) {
      float y = rc_[s] += (lr[s] - rc_[s]) * rc_k_;
      Biquad& f = led_[s];
      const float out = led_b0_ * (y + 2 * f.x1 + f.x2) - led_a1_ * f.y1 - led_a2_ * f.y2;
      f.x2 = f.x1, f.x1 = y, f.y2 = f.y1, f.y1 = out;
      audio_.push_back(led ? out : y);
    }
  }
}

// ---- CIAs ----

void Machine::CiaInterrupt(int n, int bit) {
  Cia& c = cia_[n];
  c.icr |= uint8_t(bit);
  if (c.imask & bit) {
    c.icr |= 0x80;
    intreq_ |= n == 0 ? 0x0008 : 0x2000;
    UpdateIrq();
  }
}

void Machine::CiaTick(int n, int) {
  Cia& c = cia_[n];
  c.eclock_acc += kCpuPerLine / 10.0;
  const int e = int(c.eclock_acc);
  c.eclock_acc -= e;
  int a_under = 0;
  if ((c.cra & 1) && !(c.cra & 0x20)) {
    c.ta -= e;
    while (c.ta < 0) {
      ++a_under;
      CiaInterrupt(n, 1);
      if (c.cra & 8) { c.cra &= ~1; c.ta = c.ta_latch; break; }
      c.ta += c.ta_latch + 1;
    }
  }
  if (c.crb & 1) {
    const int mode = (c.crb >> 5) & 3;
    const int ticks = mode == 0 ? e : (mode == 2 ? a_under : 0);
    c.tb -= ticks;
    while (c.tb < 0) {
      CiaInterrupt(n, 2);
      if (c.crb & 8) { c.crb &= ~1; c.tb = c.tb_latch; break; }
      c.tb += c.tb_latch + 1;
    }
  }
}

void Machine::CiaTod(int n) {
  Cia& c = cia_[n];
  c.tod = (c.tod + 1) & 0xFFFFFF;
  if (c.tod == c.alarm) CiaInterrupt(n, 4);
}

uint8_t Machine::CiaRead(int n, int reg) {
  Cia& c = cia_[n];
  switch (reg) {
    case 0:
      if (n == 0) {  // /FIR1 /FIR0 (active low), /RDY /TK0 /WPRO /CHNG high, LED, OVL
        uint8_t v = 0xFC & ~(c.ddra & 0x03 ? 0 : 0);
        if (mouse_buttons_ & 1) v &= ~0x40;
        if (joy1_ & 0x80) v &= ~0x80;
        return uint8_t((v & ~c.ddra) | (c.pra & c.ddra));
      }
      return uint8_t((0xFF & ~c.ddra) | (c.pra & c.ddra));
    case 1: return uint8_t((0xFF & ~c.ddrb) | (c.prb & c.ddrb));
    case 2: return c.ddra;
    case 3: return c.ddrb;
    case 4: return uint8_t(c.ta);
    case 5: return uint8_t(c.ta >> 8);
    case 6: return uint8_t(c.tb);
    case 7: return uint8_t(c.tb >> 8);
    case 8: return uint8_t(c.tod);
    case 9: return uint8_t(c.tod >> 8);
    case 10: return uint8_t(c.tod >> 16);
    case 12: return c.sdr;
    case 13: {
      const uint8_t v = c.icr;
      c.icr = 0;
      return v;
    }
    case 14: return c.cra;
    case 15: return c.crb;
    default: return 0xFF;
  }
}

void Machine::CiaWrite(int n, int reg, uint8_t v) {
  Cia& c = cia_[n];
  switch (reg) {
    case 0: c.pra = v; break;
    case 1: c.prb = v; break;
    case 2: c.ddra = v; break;
    case 3: c.ddrb = v; break;
    case 4: c.ta_latch = (c.ta_latch & 0xFF00) | v; break;
    case 5:
      c.ta_latch = (c.ta_latch & 0xFF) | (v << 8);
      if (!(c.cra & 1)) c.ta = c.ta_latch;
      if (c.cra & 8) c.ta = c.ta_latch, c.cra |= 1;  // one-shot: writing the high byte starts it
      break;
    case 6: c.tb_latch = (c.tb_latch & 0xFF00) | v; break;
    case 7:
      c.tb_latch = (c.tb_latch & 0xFF) | (v << 8);
      if (!(c.crb & 1)) c.tb = c.tb_latch;
      if (c.crb & 8) c.tb = c.tb_latch, c.crb |= 1;
      break;
    case 8: case 9: case 10: {
      const int shift = (reg - 8) * 8;
      uint32_t& t = (c.crb & 0x80) ? c.alarm : c.tod;
      t = (t & ~(0xFFu << shift)) | (uint32_t(v) << shift);
      break;
    }
    case 12: c.sdr = v; break;
    case 13:
      if (v & 0x80) c.imask |= v & 0x1F;
      else c.imask &= ~(v & 0x1F);
      if (c.icr & c.imask & 0x1F) CiaInterrupt(n, c.icr & c.imask & 0x1F);
      break;
    case 14:
      if (v & 0x10) c.ta = c.ta_latch;
      if (n == 0 && (v & 0x40) && key_wait_ > 2) key_wait_ = 2;  // the keyboard handshake: the next key soon
      c.cra = v & ~0x10;
      break;
    case 15:
      if (v & 0x10) c.tb = c.tb_latch;
      c.crb = v & ~0x10;
      break;
    default: break;
  }
}

}  // namespace amiga
