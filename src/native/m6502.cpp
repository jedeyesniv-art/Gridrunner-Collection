// m6502.cpp - see m6502.h. Timings: the documented base cycles, +1 for reads that cross a page (abs,X / abs,Y /
// (zp),Y), +1 for a taken branch and +1 more when it crosses a page. Read-modify-write instructions do their dummy
// write (some I/O cares; ours doesn't, but it keeps the access pattern honest).
#include "m6502.h"

namespace m6502 {
namespace {

enum : uint8_t { C = 0x01, Z = 0x02, I = 0x04, D = 0x08, B = 0x10, U = 0x20, V = 0x40, N = 0x80 };

struct Ctx {
  Cpu& c;
  const Bus& bus;
  int cyc = 0;
  uint8_t rd(uint16_t a) { return bus.read(bus.ctx, a); }
  void wr(uint16_t a, uint8_t v) { bus.write(bus.ctx, a, v); }
  uint8_t fetch() { return rd(c.pc++); }
  uint16_t fetch16() { uint16_t lo = fetch(); return uint16_t(lo | fetch() << 8); }
  void push(uint8_t v) { wr(uint16_t(0x100 | c.s--), v); }
  uint8_t pop() { return rd(uint16_t(0x100 | ++c.s)); }
  void nz(uint8_t v) { c.p = uint8_t((c.p & ~(N | Z)) | (v & N) | (v ? 0 : Z)); }
  void flag(uint8_t f, bool on) { c.p = on ? uint8_t(c.p | f) : uint8_t(c.p & ~f); }

  // addressing modes: the effective address (penalty: +1 cycle when a read crosses a page)
  uint16_t zp() { return fetch(); }
  uint16_t zpx() { return uint8_t(fetch() + c.x); }
  uint16_t zpy() { return uint8_t(fetch() + c.y); }
  uint16_t ab() { return fetch16(); }
  uint16_t abx(bool penalty) {
    const uint16_t b = fetch16(), a = uint16_t(b + c.x);
    if (penalty && (a & 0xFF00) != (b & 0xFF00)) ++cyc;
    return a;
  }
  uint16_t aby(bool penalty) {
    const uint16_t b = fetch16(), a = uint16_t(b + c.y);
    if (penalty && (a & 0xFF00) != (b & 0xFF00)) ++cyc;
    return a;
  }
  uint16_t izx() {
    const uint8_t z = uint8_t(fetch() + c.x);
    return uint16_t(rd(z) | rd(uint8_t(z + 1)) << 8);
  }
  uint16_t izy(bool penalty) {
    const uint8_t z = fetch();
    const uint16_t b = uint16_t(rd(z) | rd(uint8_t(z + 1)) << 8), a = uint16_t(b + c.y);
    if (penalty && (a & 0xFF00) != (b & 0xFF00)) ++cyc;
    return a;
  }

  void adc(uint8_t v) {
    const unsigned cin = c.p & C;
    if (c.p & D) {   // NMOS decimal: N, V, Z from the binary result (Z) / the intermediate (N, V), as real chips do
      unsigned lo = (c.a & 0x0F) + (v & 0x0F) + cin;
      if (lo > 9) lo += 6;
      unsigned hi = (c.a >> 4) + (v >> 4) + (lo > 0x0F);
      const uint8_t bin = uint8_t(c.a + v + cin);
      flag(Z, bin == 0);
      flag(N, (hi << 4) & 0x80);
      flag(V, (~(c.a ^ v) & (c.a ^ (hi << 4)) & 0x80) != 0);
      if (hi > 9) hi += 6;
      flag(C, hi > 0x0F);
      c.a = uint8_t((hi << 4) | (lo & 0x0F));
    } else {
      const unsigned r = c.a + v + cin;
      flag(C, r > 0xFF);
      flag(V, (~(c.a ^ v) & (c.a ^ r) & 0x80) != 0);
      c.a = uint8_t(r);
      nz(c.a);
    }
  }
  void sbc(uint8_t v) {
    const unsigned bin = unsigned(c.a) - v - (1 - (c.p & C));
    if (c.p & D) {
      int lo = (c.a & 0x0F) - (v & 0x0F) - (1 - (c.p & C));
      int hi = (c.a >> 4) - (v >> 4);
      if (lo < 0) { lo -= 6; --hi; }
      if (hi < 0) hi -= 6;
      flag(C, bin < 0x100);
      flag(V, ((c.a ^ v) & (c.a ^ bin) & 0x80) != 0);
      nz(uint8_t(bin));
      c.a = uint8_t(((hi & 0x0F) << 4) | (lo & 0x0F));
    } else {
      flag(C, bin < 0x100);
      flag(V, ((c.a ^ v) & (c.a ^ bin) & 0x80) != 0);
      c.a = uint8_t(bin);
      nz(c.a);
    }
  }
  void cmp(uint8_t r, uint8_t v) {
    flag(C, r >= v);
    nz(uint8_t(r - v));
  }
  void branch(bool take) {
    const int8_t off = int8_t(fetch());
    if (!take) return;
    const uint16_t to = uint16_t(c.pc + off);
    cyc += (to & 0xFF00) != (c.pc & 0xFF00) ? 2 : 1;
    c.pc = to;
  }
  // read-modify-write on memory (with the dummy write of the old value)
  template <typename F> void rmw(uint16_t a, F f) {
    uint8_t v = rd(a);
    wr(a, v);
    v = f(v);
    wr(a, v);
  }
  uint8_t asl(uint8_t v) { flag(C, v & 0x80); v = uint8_t(v << 1); nz(v); return v; }
  uint8_t lsr(uint8_t v) { flag(C, v & 1); v >>= 1; nz(v); return v; }
  uint8_t rol(uint8_t v) { const uint8_t r = uint8_t(v << 1 | (c.p & C)); flag(C, v & 0x80); nz(r); return r; }
  uint8_t ror(uint8_t v) { const uint8_t r = uint8_t(v >> 1 | (c.p & C) << 7); flag(C, v & 1); nz(r); return r; }
  void bit(uint8_t v) {
    flag(Z, (c.a & v) == 0);
    c.p = uint8_t((c.p & ~(N | V)) | (v & (N | V)));
  }
  void interrupt(uint16_t vector, bool brk) {
    push(uint8_t(c.pc >> 8));
    push(uint8_t(c.pc));
    push(uint8_t(c.p | U | (brk ? B : 0)));
    c.p |= I;
    c.pc = uint16_t(rd(vector) | rd(uint16_t(vector + 1)) << 8);
    cyc += 7;
  }
};

}  // namespace

void Reset(Cpu& c, const Bus& bus) {
  c.pc = uint16_t(bus.read(bus.ctx, 0xFFFC) | bus.read(bus.ctx, 0xFFFD) << 8);
  c.s = 0xFD;
  c.p = I | U;
  c.jammed = false;
}

int Step(Cpu& c, const Bus& bus) {
  if (c.jammed) return 0;
  Ctx x{c, bus};
  if (c.nmi_pending) {
    c.nmi_pending = false;
    x.interrupt(0xFFFA, false);
    c.cycles += x.cyc;
    return x.cyc;
  }
  if (c.irq_line && !(c.p & I)) {
    x.interrupt(0xFFFE, false);
    c.cycles += x.cyc;
    return x.cyc;
  }
  const uint16_t at = c.pc;
  const uint8_t op = x.fetch();
  uint8_t& A = c.a;
  switch (op) {
    // --- loads / stores ---
    case 0xA9: A = x.fetch(); x.nz(A); x.cyc += 2; break;
    case 0xA5: A = x.rd(x.zp()); x.nz(A); x.cyc += 3; break;
    case 0xB5: A = x.rd(x.zpx()); x.nz(A); x.cyc += 4; break;
    case 0xAD: A = x.rd(x.ab()); x.nz(A); x.cyc += 4; break;
    case 0xBD: A = x.rd(x.abx(true)); x.nz(A); x.cyc += 4; break;
    case 0xB9: A = x.rd(x.aby(true)); x.nz(A); x.cyc += 4; break;
    case 0xA1: A = x.rd(x.izx()); x.nz(A); x.cyc += 6; break;
    case 0xB1: A = x.rd(x.izy(true)); x.nz(A); x.cyc += 5; break;
    case 0xA2: c.x = x.fetch(); x.nz(c.x); x.cyc += 2; break;
    case 0xA6: c.x = x.rd(x.zp()); x.nz(c.x); x.cyc += 3; break;
    case 0xB6: c.x = x.rd(x.zpy()); x.nz(c.x); x.cyc += 4; break;
    case 0xAE: c.x = x.rd(x.ab()); x.nz(c.x); x.cyc += 4; break;
    case 0xBE: c.x = x.rd(x.aby(true)); x.nz(c.x); x.cyc += 4; break;
    case 0xA0: c.y = x.fetch(); x.nz(c.y); x.cyc += 2; break;
    case 0xA4: c.y = x.rd(x.zp()); x.nz(c.y); x.cyc += 3; break;
    case 0xB4: c.y = x.rd(x.zpx()); x.nz(c.y); x.cyc += 4; break;
    case 0xAC: c.y = x.rd(x.ab()); x.nz(c.y); x.cyc += 4; break;
    case 0xBC: c.y = x.rd(x.abx(true)); x.nz(c.y); x.cyc += 4; break;
    case 0x85: x.wr(x.zp(), A); x.cyc += 3; break;
    case 0x95: x.wr(x.zpx(), A); x.cyc += 4; break;
    case 0x8D: x.wr(x.ab(), A); x.cyc += 4; break;
    case 0x9D: x.wr(x.abx(false), A); x.cyc += 5; break;
    case 0x99: x.wr(x.aby(false), A); x.cyc += 5; break;
    case 0x81: x.wr(x.izx(), A); x.cyc += 6; break;
    case 0x91: x.wr(x.izy(false), A); x.cyc += 6; break;
    case 0x86: x.wr(x.zp(), c.x); x.cyc += 3; break;
    case 0x96: x.wr(x.zpy(), c.x); x.cyc += 4; break;
    case 0x8E: x.wr(x.ab(), c.x); x.cyc += 4; break;
    case 0x84: x.wr(x.zp(), c.y); x.cyc += 3; break;
    case 0x94: x.wr(x.zpx(), c.y); x.cyc += 4; break;
    case 0x8C: x.wr(x.ab(), c.y); x.cyc += 4; break;
    // --- transfers / stack ---
    case 0xAA: c.x = A; x.nz(c.x); x.cyc += 2; break;
    case 0xA8: c.y = A; x.nz(c.y); x.cyc += 2; break;
    case 0x8A: A = c.x; x.nz(A); x.cyc += 2; break;
    case 0x98: A = c.y; x.nz(A); x.cyc += 2; break;
    case 0xBA: c.x = c.s; x.nz(c.x); x.cyc += 2; break;
    case 0x9A: c.s = c.x; x.cyc += 2; break;
    case 0x48: x.push(A); x.cyc += 3; break;
    case 0x68: A = x.pop(); x.nz(A); x.cyc += 4; break;
    case 0x08: x.push(uint8_t(c.p | B | U)); x.cyc += 3; break;
    case 0x28: c.p = uint8_t((x.pop() & ~B) | U); x.cyc += 4; break;
    // --- arithmetic / logic ---
#define ALU(base, fn)                                                                   \
    case base + 0x09: fn(x.fetch()); x.cyc += 2; break;                                 \
    case base + 0x05: fn(x.rd(x.zp())); x.cyc += 3; break;                              \
    case base + 0x15: fn(x.rd(x.zpx())); x.cyc += 4; break;                             \
    case base + 0x0D: fn(x.rd(x.ab())); x.cyc += 4; break;                              \
    case base + 0x1D: fn(x.rd(x.abx(true))); x.cyc += 4; break;                         \
    case base + 0x19: fn(x.rd(x.aby(true))); x.cyc += 4; break;                         \
    case base + 0x01: fn(x.rd(x.izx())); x.cyc += 6; break;                             \
    case base + 0x11: fn(x.rd(x.izy(true))); x.cyc += 5; break;
#define ORA_(v) (A |= (v), x.nz(A))
#define AND_(v) (A &= (v), x.nz(A))
#define EOR_(v) (A ^= (v), x.nz(A))
#define ADC_(v) x.adc(v)
#define SBC_(v) x.sbc(v)
#define CMP_(v) x.cmp(A, v)
    ALU(0x00, ORA_)
    ALU(0x20, AND_)
    ALU(0x40, EOR_)
    ALU(0x60, ADC_)
    ALU(0xE0, SBC_)
    ALU(0xC0, CMP_)
#undef ALU
    case 0xE0: x.cmp(c.x, x.fetch()); x.cyc += 2; break;
    case 0xE4: x.cmp(c.x, x.rd(x.zp())); x.cyc += 3; break;
    case 0xEC: x.cmp(c.x, x.rd(x.ab())); x.cyc += 4; break;
    case 0xC0: x.cmp(c.y, x.fetch()); x.cyc += 2; break;
    case 0xC4: x.cmp(c.y, x.rd(x.zp())); x.cyc += 3; break;
    case 0xCC: x.cmp(c.y, x.rd(x.ab())); x.cyc += 4; break;
    case 0x24: x.bit(x.rd(x.zp())); x.cyc += 3; break;
    case 0x2C: x.bit(x.rd(x.ab())); x.cyc += 4; break;
    // --- increments / decrements ---
    case 0xE8: x.nz(++c.x); x.cyc += 2; break;
    case 0xC8: x.nz(++c.y); x.cyc += 2; break;
    case 0xCA: x.nz(--c.x); x.cyc += 2; break;
    case 0x88: x.nz(--c.y); x.cyc += 2; break;
#define RMW(base, fn)                                                                           \
    case base + 0x06: x.rmw(x.zp(), [&](uint8_t v) { return fn; }); x.cyc += 5; break;          \
    case base + 0x16: x.rmw(x.zpx(), [&](uint8_t v) { return fn; }); x.cyc += 6; break;         \
    case base + 0x0E: x.rmw(x.ab(), [&](uint8_t v) { return fn; }); x.cyc += 6; break;          \
    case base + 0x1E: x.rmw(x.abx(false), [&](uint8_t v) { return fn; }); x.cyc += 7; break;
    RMW(0xE0, (x.nz(uint8_t(v + 1)), uint8_t(v + 1)))
    RMW(0xC0, (x.nz(uint8_t(v - 1)), uint8_t(v - 1)))
    RMW(0x00, x.asl(v))
    RMW(0x40, x.lsr(v))
    RMW(0x20, x.rol(v))
    RMW(0x60, x.ror(v))
#undef RMW
    case 0x0A: A = x.asl(A); x.cyc += 2; break;
    case 0x4A: A = x.lsr(A); x.cyc += 2; break;
    case 0x2A: A = x.rol(A); x.cyc += 2; break;
    case 0x6A: A = x.ror(A); x.cyc += 2; break;
    // --- jumps / calls ---
    case 0x4C: c.pc = x.fetch16(); x.cyc += 3; break;
    case 0x6C: {   // the NMOS page-wrap bug: ($xxFF) reads its high byte from $xx00
      const uint16_t p = x.fetch16();
      c.pc = uint16_t(x.rd(p) | x.rd(uint16_t((p & 0xFF00) | uint8_t(p + 1))) << 8);
      x.cyc += 5;
      break;
    }
    case 0x20: {
      const uint16_t to = x.fetch16();
      const uint16_t ret = uint16_t(c.pc - 1);
      x.push(uint8_t(ret >> 8));
      x.push(uint8_t(ret));
      c.pc = to;
      x.cyc += 6;
      break;
    }
    case 0x60: { const uint16_t lo = x.pop(); c.pc = uint16_t((lo | x.pop() << 8) + 1); x.cyc += 6; break; }
    case 0x40: {
      c.p = uint8_t((x.pop() & ~B) | U);
      const uint16_t lo = x.pop();
      c.pc = uint16_t(lo | x.pop() << 8);
      x.cyc += 6;
      break;
    }
    case 0x00: ++c.pc; x.interrupt(0xFFFE, true); break;
    // --- branches ---
    case 0x10: x.branch(!(c.p & N)); x.cyc += 2; break;
    case 0x30: x.branch(c.p & N); x.cyc += 2; break;
    case 0x50: x.branch(!(c.p & V)); x.cyc += 2; break;
    case 0x70: x.branch(c.p & V); x.cyc += 2; break;
    case 0x90: x.branch(!(c.p & C)); x.cyc += 2; break;
    case 0xB0: x.branch(c.p & C); x.cyc += 2; break;
    case 0xD0: x.branch(!(c.p & Z)); x.cyc += 2; break;
    case 0xF0: x.branch(c.p & Z); x.cyc += 2; break;
    // --- flags ---
    case 0x18: c.p &= uint8_t(~C); x.cyc += 2; break;
    case 0x38: c.p |= C; x.cyc += 2; break;
    case 0x58: c.p &= uint8_t(~I); x.cyc += 2; break;
    case 0x78: c.p |= I; x.cyc += 2; break;
    case 0xB8: c.p &= uint8_t(~V); x.cyc += 2; break;
    case 0xD8: c.p &= uint8_t(~D); x.cyc += 2; break;
    case 0xF8: c.p |= D; x.cyc += 2; break;
    case 0xEA: x.cyc += 2; break;
    // --- the undocumented NOPs (every NMOS 6502 / the C16's 7501 has them; packers use the 3-byte ones to skip the
    // next instruction - Matrix C16's: $3C, $FC). Their operand fetched, the memory read not done (no I/O side effect).
    case 0x1A: case 0x3A: case 0x5A: case 0x7A: case 0xDA: case 0xFA: x.cyc += 2; break;
    case 0x80: case 0x82: case 0x89: case 0xC2: case 0xE2: x.fetch(); x.cyc += 2; break;
    case 0x04: case 0x44: case 0x64: x.zp(); x.cyc += 3; break;
    case 0x14: case 0x34: case 0x54: case 0x74: case 0xD4: case 0xF4: x.zpx(); x.cyc += 4; break;
    case 0x0C: x.ab(); x.cyc += 4; break;
    case 0x1C: case 0x3C: case 0x5C: case 0x7C: case 0xDC: case 0xFC: x.abx(true); x.cyc += 4; break;
    default:   // undocumented: stop here (pc at the opcode) so the machine can report it
      c.pc = at;
      c.jammed = true;
      return 0;
  }
  c.cycles += x.cyc;
  return x.cyc;
}

int Run(Cpu& c, const Bus& bus, int cycles) {
  int done = 0;
  while (done < cycles && !c.jammed) done += Step(c, bus);
  return done;
}

}  // namespace m6502
