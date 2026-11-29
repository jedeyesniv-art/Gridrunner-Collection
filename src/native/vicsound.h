// vicsound.h - the VIC-20's sound (the VIC chip's three square-wave voices, noise and volume), for the native VIC-20
// ports. The model is VICE's (vic20sound.c, by Rami Rasanen and Ville-Matias Heikkila - GPL-2, as VICE 3.10): each
// voice an 8-bit shift register clocked at the CPU clock / 16, 8, 4 (noise 2) divided by its register, the noise
// voice gated by a 16-bit LFSR, the 4-bit volume through the chip's measured output voltages, then the VIC-20's
// output stage (1591 Hz low-pass, 159 Hz high-pass).
#pragma once
#include <cstdint>
#include <vector>

namespace vicsound {

struct State {
  struct Voice { uint8_t out, reg, shift; int16_t ctr; } ch[4];
  uint8_t volume;
  uint16_t lfsr;
  uint8_t lfsr0_old;
  int accum, accum_cycles;
  double leftover;          // cycles towards the next sample
  float highpass, lowpass;
};

// The CPU clock (Hz) and the output rate.
void Init(State& s, double cpu_clock, int rate);
void Write(State& s, int reg, uint8_t v);              // $900A..$900E (reg 10..14)
// Runs `cycles` CPU cycles, appending the samples they make (mono int16).
void Run(State& s, int cycles, std::vector<int16_t>& out);

}  // namespace vicsound
