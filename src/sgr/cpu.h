// The 68000 as the machine sees it. Implemented by cpu_musashi.cpp (interpreter, the reference) - the static
// recompilation will implement the same interface.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace cpu {

// The machine the CPU runs in (the ST's or the Amiga's): its bus and the CPU callbacks.
class Bus {
 public:
  virtual ~Bus() = default;
  virtual uint32_t Read8(uint32_t a) = 0;
  virtual uint32_t Read16(uint32_t a) = 0;
  virtual void Write8(uint32_t a, uint8_t v) = 0;
  virtual void Write16(uint32_t a, uint16_t v) = 0;
  virtual uint32_t RamSize() const = 0;
  virtual uint8_t* Ram() = 0;
  virtual int InterruptAck(int level) = 0;
  virtual bool IllegalOpcode(int opcode) = 0;
  // Savestates: the machine's whole state (RAM without code hooks' patches, every device), and back.
  virtual void SaveState(std::vector<uint8_t>* out) = 0;
  virtual bool LoadState(const std::vector<uint8_t>& in, std::string* error) = 0;
};

enum Reg { D0 = 0, A0 = 8, A7 = 15, PC = 16, SR, USP, SSP, PPC };

void Init(Bus* machine);  // the machine's 68000
int Execute(int cycles);  // runs at least `cycles` (unless ended early); returns cycles run
int CyclesRun();          // cycles run so far in the current Execute (0 outside)
void EndSlice();          // makes the current Execute return after this instruction
// Inside a code hook: CPU time for the instruction it replaced (beyond the hook's own), so CPU-timed code keeps its pace.
void UseCycles(int cycles);
void SetIrq(int level);
uint32_t Get(Reg r);
void Set(Reg r, uint32_t v);
// If set, called before every instruction with its address and the interrupt mask (profiling; slow).
extern void (*g_profile)(uint32_t pc, int ipl);
// If set, called on every write with its address and the writing instruction's address (tests: who draws where).
extern void (*g_write_watch)(uint32_t a, uint32_t pc);

// The CPU's state, for running a copy of the machine and coming back (look-ahead).
std::vector<uint8_t> SaveContext();
void RestoreContext(const std::vector<uint8_t>& context);
// Savestates: the CPU's registers and state without its pointers (tables, callbacks), so a file written by one
// process loads in another. LoadCpu keeps the live pointers; false = from another build (size differs).
std::vector<uint8_t> SaveCpu();
bool LoadCpu(const std::vector<uint8_t>& state);
// Whose bus the CPU uses (Init sets it).
void SetMachine(Bus* machine);

// One-line disassembly (for traces).
const char* Disassemble(uint32_t pc, int* size);

}  // namespace cpu
