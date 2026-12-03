// The Amiga 500 as Super Gridrunner uses it: a 68000 with 512K chip RAM and 512K "slow" RAM, the OCS custom chips
// (Agnus: beam, DMA, copper, blitter; Denise: bitplanes and sprites; Paula: interrupts, audio, pots / ports) and the
// two 8520 CIAs (timers, TOD, keyboard serial, fire buttons). No Kickstart: the game takes the machine over, so its
// program is loaded straight from the disk (AmigaDOS hunks, relocated) and started as DOS would start it.
// Picture: drawn a line at a time (the copper runs between lines), lowres pixels.
#pragma once

#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <string>
#include <type_traits>
#include <vector>

#include "cpu.h"

namespace amiga {

constexpr uint32_t kChipSize = 0x80000;          // 512K chip RAM at 0
constexpr uint32_t kSlowBase = 0xC00000, kSlowSize = 0x80000;  // 512K trapdoor RAM
constexpr double kCpuHz = 7093790.0;            // PAL
constexpr int kLines = 312, kLineCC = 227;      // a PAL frame: lines, colour clocks a line (2 CPU cycles each)
constexpr int kCanvasX0 = 0x71, kCanvasW = 352;  // the picture we keep: lowres pixels from this beam x
constexpr int kCanvasY0 = 0x1A, kCanvasH = 286;  // and lines from this beam line

// The files of an AmigaDOS (OFS / FFS) floppy image: path ("/s-gridrunner") -> bytes. False: not a DOS disk.
bool ReadAdf(const std::vector<uint8_t>& adf, std::map<std::string, std::vector<uint8_t>>* files, std::string* error);

class Machine final : public cpu::Bus {
 public:
  Machine();
  // Places an AmigaDOS executable (hunks) in memory, relocated, and sets the CPU to start it.
  bool LoadProgram(const std::vector<uint8_t>& hunks, std::string* error);

  // CPU speed as a multiple of the A500's 7.09 MHz (1 = original).
  void SetCpuSpeed(int k) { speed_ = k < 1 ? 1 : k; }
  int CpuSpeed() const { return speed_; }

  // Runs one PAL frame (from the vertical blank to the next). Always true (the ST's returns false when its program
  // ends; the Amiga's never does).
  bool RunFrame();
  static constexpr double FrameHz() { return kCpuHz / (kLines * kLineCC * 2); }  // 50.08
  uint64_t Frames() const { return frames_; }

  // The last frame: kCanvasW x kCanvasH ARGB (lowres pixels; the beam window above).
  const uint32_t* Frame() const { return frame_.data(); }
  // The display window the game set (canvas coordinates), for cropping.
  int WindowX() const, WindowY() const, WindowW() const, WindowH() const;

  // Audio: stereo float pairs at the rate given, since the caller last drained it.
  void SetSampleRate(int rate) { sample_rate_ = rate; }
  std::vector<float>& Audio() { return audio_; }   // interleaved L, R

  // Input. The mouse in port 0 (counts, y down; buttons as st::Machine's: bit 1 left, bit 0 right), a joystick in port 1
  // (bits: 1 up, 2 down, 4 left, 8 right, 0x80 fire), keys as Amiga raw key codes.
  void MouseInput(int dx, int dy, uint8_t buttons);
  void SetJoystick(uint8_t state) { joy1_ = state; }
  void KeyEvent(uint8_t rawkey, bool down);

  // Bus.
  uint32_t Read8(uint32_t a) override;
  uint32_t Read16(uint32_t a) override;
  void Write8(uint32_t a, uint8_t v) override;
  void Write16(uint32_t a, uint16_t v) override;
  uint32_t RamSize() const override { return kChipSize; }
  uint8_t* Ram() override { return chip_.data(); }
  int InterruptAck(int level) override;
  bool IllegalOpcode(int opcode) override;
  uint8_t* Slow() { return slow_.data(); }
  // A custom register as last written ($DFF000 + offset), and the bitplane pointers as the last frame began.
  uint16_t Reg(uint32_t offset) const { return r_[(offset & 0x1FE) / 2]; }
  uint32_t FrameBpl1() const { return frame_bpl1_; }  // (= the screen shown: Super Gridrunner's plane 1)
  // The 16 colours (ARGB) each line of the display window started with in the last frame (copper rasters change
  // them): kLineColourRows x 16, from the window's first line.
  static constexpr int kLineColourRows = 256;
  const uint32_t* LineColours() const { return line_colours_.data(); }

  // Code hooks (as st::Machine's): the instruction at `addr` becomes ILLEGAL; reaching it runs `fn`, which does the
  // instruction's work and sets the PC. Savestates are written without the patches and put them back on a load.
  void Hook(uint32_t addr, std::function<void(Machine&)> fn);

  // Savestates (savestate.h): every part of the machine but the hooks (the live ones stay) and the audio produced.
  void SaveState(std::vector<uint8_t>* out) override;
  bool LoadState(const std::vector<uint8_t>& in, std::string* error) override;

  // A look-ahead copy (the machine is copyable; run it with cpu::SetMachine): no picture, no sound.
  bool sandbox = false;
  bool ahead = false;      // (st::Machine's run-ahead flag: unused here)
  bool trace_tos = false;  // (st::Machine's: logging from the look-ahead)

  // Tests: custom chip register writes logged (first n), and a count of each register written.
  int log_custom = 0;
  std::map<uint16_t, int> custom_writes;

 private:
  template <class Io>
  void StateFields(Io& io);

  // Memory.
  uint8_t* Mem(uint32_t a);  // RAM at a (chip mirrored in its 2 MB, slow RAM), or nullptr
  uint16_t ChipWord(uint32_t a) const { a &= kChipSize - 2; return uint16_t(chip_[a] << 8 | chip_[a + 1]); }
  void PutChipWord(uint32_t a, uint16_t v) { a &= kChipSize - 2; chip_[a] = uint8_t(v >> 8), chip_[a + 1] = uint8_t(v); }

  // Custom chips.
  uint16_t CustomRead(uint32_t reg);
  void CustomWrite(uint32_t reg, uint16_t v, bool copper = false);
  void UpdateIrq();
  int BeamH() const;  // colour clock in the current line (from the CPU's progress)
  void CopperRun(int line, int hpos);
  void RenderLine(int line);
  void SpriteLine(int line);
  void Blit();
  void BlitLine();
  void AudioRun(int cc);
  void AudioDmaChanged(uint16_t before);

  // CIAs (0 = A at $BFE001, 1 = B at $BFD000).
  uint8_t CiaRead(int n, int reg);
  void CiaWrite(int n, int reg, uint8_t v);
  void CiaTick(int n, int eclocks);
  void CiaTod(int n);
  void CiaInterrupt(int n, int bit);

  std::vector<uint8_t> chip_, slow_;
  int speed_ = 1;
  uint64_t frames_ = 0;
  int line_ = 0;           // the beam's line
  int cpu_line_start_ = 0;  // CPU cycles run in this line before the current slice

  // Agnus / Paula registers.
  uint16_t dmacon_ = 0, intena_ = 0, intreq_ = 0, adkcon_ = 0;
  uint16_t r_[0x100] = {};  // custom registers as written (by word index)
  bool bzero_ = true;

  // Copper.
  uint32_t cop_pc_ = 0;
  bool cop_waiting_ = false, cop_done_ = false;
  uint16_t cop_w1_ = 0, cop_w2_ = 0;

  // Denise.
  std::vector<uint32_t> frame_ = std::vector<uint32_t>(kCanvasW * kCanvasH);    // (vectors: a look-ahead
  std::vector<uint32_t> drawing_ = std::vector<uint32_t>(kCanvasW * kCanvasH);  // copy may be on the stack)
  std::vector<uint32_t> line_colours_ = std::vector<uint32_t>(kLineColourRows * 16);
  std::vector<uint32_t> drawing_colours_ = std::vector<uint32_t>(kLineColourRows * 16);
  uint32_t bplpt_[6] = {};
  uint32_t frame_bpl1_ = 0;  // BPL1PT at the window's first line (tests)
  struct Sprite {
    uint32_t pt = 0;
    int vstart = 0, vstop = 0, hstart = 0;
    bool attached = false, armed = false, done = false;
    uint16_t data = 0, datb = 0;
  } spr_[8];
  int diw_x0_ = 0x81, diw_x1_ = 0x1C1, diw_y0_ = 0x2C, diw_y1_ = 0x12C;

  // Blitter.
  uint32_t bltpt_[4] = {};  // A B C D

  // Audio.
  struct Voice {
    uint32_t pt = 0;
    int len = 0;           // words left
    double cc = 0;         // colour clocks until the next byte
    int byte = 0;          // 0 or 1 within the word
    uint16_t word = 0;
    int8_t sample = 0;
    bool on = false;
  } voice_[4];
  int sample_rate_ = 48000;
  double audio_acc_ = 0;  // colour clocks toward the next output sample
  std::vector<float> audio_;
  // The A500's output filters (AudioRun), per side.
  struct Biquad {
    float x1 = 0, x2 = 0, y1 = 0, y2 = 0;
  } led_[2];
  float rc_[2] = {};
  int filter_rate_ = 0;
  float rc_k_ = 1, led_b0_ = 1, led_a1_ = 0, led_a2_ = 0;

  // CIAs.
  struct Cia {
    uint8_t pra = 0xFF, prb = 0xFF, ddra = 0, ddrb = 0, sdr = 0, icr = 0, imask = 0, cra = 0, crb = 0;
    int ta = 0xFFFF, tb = 0xFFFF, ta_latch = 0xFFFF, tb_latch = 0xFFFF;
    uint32_t tod = 0, alarm = 0;
    double eclock_acc = 0;
  } cia_[2];
  std::deque<uint8_t> keys_;
  int key_wait_ = 0;  // lines until the next key may be sent

  // Ports.
  uint8_t mouse_x_ = 0, mouse_y_ = 0, mouse_buttons_ = 0, joy1_ = 0;

  // Hooks.
  struct HookEntry {
    std::function<void(Machine&)> fn;
    uint16_t orig = 0;
  };
  std::map<uint32_t, HookEntry> hooks_;
  std::map<uint32_t, int> io_logged_;
};

}  // namespace amiga
