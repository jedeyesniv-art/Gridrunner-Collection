// m6502.h - a cycle-counted NMOS 6502 (all official opcodes, decimal mode; the undocumented ones stop the CPU and
// report). Used by the native 8-bit ports (gr64.exe ...): the original game code runs on it inside our own minimal
// machine, so its behaviour - CPU-speed timing included - is the original's, while the picture, sound and controls
// are ours (the "emulation++" route, as Llamasoft on the Atari runs the ST games on Musashi).
//
// Memory goes through the Bus: read / write callbacks with the address; most machines keep a flat 64K array and
// handle only their I/O pages in the callbacks.
#pragma once
#include <cstdint>

namespace m6502 {

struct Bus {
  void* ctx = nullptr;
  uint8_t (*read)(void* ctx, uint16_t addr) = nullptr;
  void (*write)(void* ctx, uint16_t addr, uint8_t value) = nullptr;
};

struct Cpu {
  uint16_t pc = 0;
  uint8_t a = 0, x = 0, y = 0, s = 0xFD;
  uint8_t p = 0x24;          // N V - B D I Z C (bit 5 always set)
  uint64_t cycles = 0;       // since power-on
  bool jammed = false;       // an undocumented opcode was met (pc points at it)
  bool irq_line = false;     // level-triggered IRQ (taken when I is clear)
  bool nmi_pending = false;  // edge: taken before the next instruction
};

void Reset(Cpu& c, const Bus& bus);           // pc from $FFFC
// Runs one instruction (or takes a pending interrupt); returns its cycles.
int Step(Cpu& c, const Bus& bus);
// Runs until at least `cycles` have passed (or the CPU jams); returns the cycles actually run.
int Run(Cpu& c, const Bus& bus, int cycles);

}  // namespace m6502
