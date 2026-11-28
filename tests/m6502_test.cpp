// m6502_test.cpp - runs Klaus Dormann's 6502 functional test (6502_functional_test.bin, 64K, start $0400; not in
// git: fetched into logs\) on our core. Success = the loop at $3469 (the test's "success" trap); any other self-jump
// is a failed test, reported with its address (look it up in the test's listing).
//   m6502_test <6502_functional_test.bin>
#include <cstdio>
#include <vector>

#include "../src/native/m6502.h"

static uint8_t g_mem[65536];

int main(int argc, char** argv) {
  if (argc < 2) { std::fprintf(stderr, "usage: m6502_test <6502_functional_test.bin>\n"); return 2; }
  FILE* f = std::fopen(argv[1], "rb");
  if (!f || std::fread(g_mem, 1, sizeof g_mem, f) != sizeof g_mem) { std::fprintf(stderr, "can't read %s\n", argv[1]); return 2; }
  std::fclose(f);
  m6502::Bus bus;
  bus.read = [](void*, uint16_t a) { return g_mem[a]; };
  bus.write = [](void*, uint16_t a, uint8_t v) { g_mem[a] = v; };
  m6502::Cpu c;
  c.pc = 0x0400;
  uint16_t last = 0xFFFF;
  for (uint64_t n = 0; n < 200000000ull; ++n) {
    const uint16_t pc = c.pc;
    m6502::Step(c, bus);
    if (c.jammed) { std::printf("JAM: undocumented opcode %02X at $%04X\n", g_mem[c.pc], c.pc); return 1; }
    if (c.pc == pc) {   // a jump / branch to itself: the test's trap
      std::printf("%s at $%04X after %llu cycles\n", pc == 0x3469 ? "PASSED" : "FAILED", pc,
                  (unsigned long long)c.cycles);
      return pc == 0x3469 ? 0 : 1;
    }
    last = pc;
  }
  std::printf("no result (last pc $%04X)\n", last);
  return 1;
}
