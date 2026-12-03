// Gridrunner: the remaster (remaster.h; REMASTER.md). Runtime addresses (the program unpacks itself in place).
// The same engine family as Andes Attack (the draw core is the same code).
//
// Play's frame ($144D4, from the main loop $4BA12): $144DA sets the draw mode $4D046 = 0 and draws into the screen
// $54DC2 (clips: groups $58044..$58046, lines $5804A..$5804C, set per part of the frame); $145E2 hands it over to be
// shown ($4D2E8); after the VBL wait, the restore pass (mode 2, $4BC18: last time's list redrawn from the
// background) and the three screens and lists rotate.
//   $4BCE4 the draw core: a0 = the sprite (word type 0..4 -> the table $4BCD0; 0 and 2 draw at even x; +2 width in
//     16-px groups, +4 height), d0 / d1 = top-left, a1 = the screen; $58054 a colour some types draw in. Reached through $4BB82 (writes the restore
//     entry, then calls it: return $4BBA8, the drawing code's return at sp + 12; with $4CF30 set it draws into the
//     background and every screen: the HUD, left alone) and $4BBFE (centres first, one word pushed: the drawing
//     code at sp + 18). Snakes: $1655E walks a chain and draws each segment through $4BBFE (a3 = the segment;
//     gridrunner.cpp's entry-lane hook may skip it first).
// Restoring something we didn't draw copies background over background: harmless.
// The wave intro (state 3; 2026-11-06) draws the same way: its pass $18B54 (draw table $12616 entry 3) starts with
// the same instruction at $18B5A and ends with the same one at $18B92. So does the frame routine $4CE2A ($4CE30 /
// $4CE4A; the drawing is the callback *$4CE04) that game over's own loop calls (state 8: the rising letters; other
// screens call it too, but they aren't captured: grid::DrawsEveryVbl).
// The ship-lost screen (state 4: "GOT YOU, SCUMBAG!!" on a Mandelbrot set) draws nothing that moves: its timer B
// rasters roll a gradient up a line every VBL. remaster::SetCrossfade fades each frame into the next.
//
// The Amiga's (2026-12-03; addresses: amiga_hooks.md): the same code, reassembled. Differences: a pass ends with
// "jsr $64386" (6 bytes; $643D4: "bsr $64386", 2) - that steps the triple buffer's index and the next interrupt shows
// it - where the ST's copies the screen to $4D2E8; the core's type 5 (the type-3 sprites made blitter sprites at the
// start) draws with the blitter; the list routine writes the restore entry after the core, only when it drew (ours
// skipped: nothing to restore). The stack is the same at the core (the drawing code at sp + 12, centred sp + 18).
#include "remaster_grid.h"

#include <cstring>
#include <vector>

#include "cpu.h"
#include "gridrunner.h"
#include "log.h"
#include "remaster.h"

namespace remaster_grid {
namespace {

struct Addrs {
  uint32_t begins[3], ends[3];  // play, intro, the frame routine ($4CE2A / $643A2)
  uint8_t end_kind[3];          // 0: "move.l screen,show" (10 bytes); 1: "jsr show_routine.l" (6); 2: "bsr.s" (2)
  uint32_t show_routine;        // (Amiga) the routine the end calls: steps the buffer index
  uint32_t screen, show;        // the screen being drawn; (ST) where the one to show goes
  uint32_t core, core_go, core_table;
  uint32_t mode, all_screens;
  uint32_t colour;  // the colour some sprite types draw in (the type-4 handler; < 0: their own)
  uint32_t clip_left, clip_right, clip_top, clip_bottom;
  uint32_t from_list, from_centred;
  uint32_t hud_from, hud_to;  // a HUD icon painted into the background and each screen
  int lines;                  // the screen's height
  std::vector<uint8_t> core_code, begin_code, end_code;
};
const Addrs kStAddrs = {{0x144DA, 0x18B5A, 0x4CE30}, {0x145E2, 0x18B92, 0x4CE4A}, {0, 0, 0}, 0, 0x54DC2, 0x4D2E8,
                        0x4BCE4, 0x4BCEA, 0x4BCD0, 0x4D046, 0x4CF30, 0x58054, 0x58044, 0x58046, 0x5804A, 0x5804C,
                        0x4BBA8, 0x4BC14, 0x4CDBA, 0x4CE04, 200,
                        {0x24, 0x7C, 0x00, 0x04, 0xBC, 0xD0},                          // movea.l #$4BCD0,a2
                        {0x33, 0xFC, 0x00, 0x00, 0x00, 0x04, 0xD0, 0x46},              // move.w #0,$4D046
                        {0x23, 0xF9, 0x00, 0x05, 0x4D, 0xC2, 0x00, 0x04, 0xD2, 0xE8}};  // move.l $54DC2,$4D2E8
const Addrs kAmigaAddrs = {{0x30452, 0x349F8, 0x643A8}, {0x3055A, 0x34A30, 0x643D4}, {1, 1, 2}, 0x64386, 0x62CA4, 0,
                           0x634E4, 0x634EA, 0x634C4, 0x6460C, 0x644D6, 0x75A70, 0x75A5E, 0x75A60, 0x75A66, 0x75A68,
                           0x6331E, 0x633BA, 0x64312, 0x6435C, 256,
                           {0x24, 0x7C, 0x00, 0x06, 0x34, 0xC4},              // movea.l #$634C4,a2
                           {0x33, 0xFC, 0x00, 0x00, 0x00, 0x06, 0x46, 0x0C},  // move.w #0,$6460C
                           {}};
const Addrs* g_a = &kStAddrs;
const Addrs& AddrsOf(const st::Machine&) { return kStAddrs; }
const Addrs& AddrsOf(const amiga::Machine&) { return kAmigaAddrs; }

bool g_installed = false;
bool g_capture = false;  // this frame's drawing goes to remaster
bool g_in_pass = false;  // between play's draw pass start and end (other frame routines draw too: $4CE2A)
uint32_t g_screen = 0;

template <class M>
int Get16(const M& m, uint32_t a) { return int16_t(const_cast<M&>(m).Ram()[a] << 8 | const_cast<M&>(m).Ram()[a + 1]); }
template <class M>
uint32_t Get32(const M& m, uint32_t a) {
  const uint8_t* p = const_cast<M&>(m).Ram() + (a & 0xFFFFFF);
  return uint32_t(p[0]) << 24 | p[1] << 16 | p[2] << 8 | p[3];
}
template <class M>
void Put16(M* m, uint32_t a, int v) { m->Ram()[a] = uint8_t(v >> 8), m->Ram()[a + 1] = uint8_t(v); }
template <class M>
void Put32(M* m, uint32_t a, uint32_t v) { Put16(m, a, int(v >> 16)), Put16(m, a + 2, int(v & 0xFFFF)); }
uint32_t Reg(int r) { return cpu::Get(cpu::Reg(r)); }
int RegW(int r) { return int16_t(Reg(r)); }

// States that keep the last play picture (fading it): 2 between play and the pause screen (and other breaks), 11.
// The pause screen (12) is a picture of its own.
bool Frozen(int state) { return state == 2 || state == grid::kPausing; }

bool Captured(int state) { return grid::DrawsEveryVbl(state); }

// The begins "move.w #0,$4D046" (Amiga $6460C): a draw pass starts.
template <class M>
void OnBegin(M& m, uint32_t at) {
  if (!remaster::Decoding(m)) {
    int state = grid::GameState(m);
    g_capture = remaster::Enabled() && Captured(state);
    g_screen = Get32(m, g_a->screen) & 0xFFFFFF;
    g_in_pass = g_capture;
    if (g_capture) remaster::BeginFrame(g_screen);
    else if (Frozen(state) && remaster::Enabled()) remaster::Hold();
    else remaster::Stop();
  }
  Put16(&m, g_a->mode, 0);
  cpu::Set(cpu::PC, at + 8);
}

// The ends: the screen is to be shown (ST "move.l $54DC2,$4D2E8"; Amiga "jsr / bsr $64386"): the pass is complete.
template <class M>
void OnEnd(M& m, uint32_t at, int kind) {
  if (!remaster::Decoding(m) && g_capture) remaster::EndFrame(g_screen);
  if (!remaster::Decoding(m)) g_in_pass = false;
  if (kind == 0) {
    Put32(&m, g_a->show, Get32(m, g_a->screen));
    cpu::Set(cpu::PC, at + 10);
    return;
  }
  const uint32_t sp = cpu::Get(cpu::A7) - 4;  // the call: its return address pushed
  Put32(&m, sp, at + (kind == 1 ? 6 : 2));
  cpu::Set(cpu::A7, sp);
  cpu::Set(cpu::PC, g_a->show_routine);
}

// The core: "movea.l #$4BCD0,a2" (Amiga $634E4: #$634C4).
template <class M>
void OnCore(M& m) {
  auto original = [] {
    cpu::Set(cpu::Reg(cpu::A0 + 2), g_a->core_table);
    cpu::Set(cpu::PC, g_a->core_go);
  };
  if (remaster::Decoding(m) || !g_in_pass || Get16(m, g_a->mode) != 0 || Get16(m, g_a->all_screens) != 0 ||
      (Reg(cpu::A0 + 1) & 0xFFFFFF) != g_screen)
    return original();
  uint32_t a0 = Reg(cpu::A0) & 0xFFFFFF, sp = Reg(cpu::A7) & 0xFFFFFF, ret = Get32(m, sp) & 0xFFFFFF;
  if (ret >= g_a->hud_from && ret < g_a->hud_to) return original();
  uint32_t caller = ret, object = 0;
  if (ret == g_a->from_list) {
    caller = Get32(m, sp + 12) & 0xFFFFFF;
    if (caller == g_a->from_centred) caller = Get32(m, sp + 18) & 0xFFFFFF, object = Reg(cpu::A0 + 3);
  }
  // The image: the sprite and the colour word (level 4's rising text is drawn in colour 8 through it).
  uint64_t id = a0 | uint64_t(uint16_t(Get16(m, g_a->colour))) << 32;
  int type = Get16(m, a0);
  if (!remaster::HaveImage(id)) {
    remaster::SandboxCall call;
    call.routine = g_a->core;
    for (int r = 0; r < 16; ++r) call.regs[r] = Reg(r);
    int h = Get16(m, a0 + 4);
    call.at_x = 128, call.at_y = h > 0 && h <= g_a->lines - 20 ? (g_a->lines - h) / 2 : 80;
    call.regs[0] = uint32_t(call.at_x), call.regs[1] = uint32_t(call.at_y);
    call.pokes = {{g_a->mode, 0}, {g_a->clip_top, 0}, {g_a->clip_bottom, uint16_t(g_a->lines - 1)}, {g_a->clip_left, 0}, {g_a->clip_right, 19},
                  {g_a->colour, uint16_t(Get16(m, g_a->colour))}};
    remaster::QueueImage(id, call);
    // (Kept at first sight too: main decodes the image right after the frame - remaster::DrawQueued - before it is shown.)
  }
  remaster::Item it;
  it.key = remaster::Key(caller, object);
  it.x = float(RegW(cpu::D0)), it.y = float(RegW(cpu::D0 + 1));
  it.image = id;
  it.snap = type == 0 || type == 2 ? 2 : 1;
  it.clip_top = int16_t(Get16(m, g_a->clip_top)), it.clip_bottom = int16_t(Get16(m, g_a->clip_bottom));
  it.clip_left = int16_t(Get16(m, g_a->clip_left) * 16), it.clip_right = int16_t(Get16(m, g_a->clip_right) * 16 + 15);
  remaster::Add(g_screen, it);
  remaster::Return(m);  // not drawn
}

template <class M>
void Install(M* m) {
  g_installed = true;
  auto differs = [m](uint32_t at, const std::vector<uint8_t>& code) {
    if (std::memcmp(m->Ram() + at, code.data(), code.size()) == 0) return false;
    LOG("gridrunner: remaster hooks not installed ($%06X differs)", at);
    return true;
  };
  // The Amiga's ends are calls of the show routine (jsr $64386.l / bsr.s): checked by their target.
  auto end_differs = [&](int k) {
    const uint32_t at = g_a->ends[k], to = g_a->show_routine;
    switch (g_a->end_kind[k]) {
      case 0: return differs(at, g_a->end_code);
      case 1: return differs(at, {0x4E, 0xB9, uint8_t(to >> 24), uint8_t(to >> 16), uint8_t(to >> 8), uint8_t(to)});
      default: {
        const uint8_t* p = m->Ram() + at;
        const bool bsr = p[0] == 0x61 && p[1] != 0 && p[1] != 0xFF && at + 2 + int8_t(p[1]) == to;
        if (!bsr) LOG("gridrunner: remaster hooks not installed ($%06X differs)", at);
        return !bsr;
      }
    }
  };
  if (differs(g_a->core, g_a->core_code)) return;
  for (uint32_t at : g_a->begins)
    if (differs(at, g_a->begin_code)) return;
  for (int k = 0; k < 3; ++k)
    if (end_differs(k)) return;
  m->Hook(g_a->core, [](M& running) { OnCore(running); });
  for (uint32_t at : g_a->begins) m->Hook(at, [at](M& running) { OnBegin(running, at); });
  for (int k = 0; k < 3; ++k) {
    const uint32_t at = g_a->ends[k];
    const int kind = g_a->end_kind[k];
    m->Hook(at, [at, kind](M& running) { OnEnd(running, at, kind); });
  }
  g_capture = false;
  remaster::Stop();
  struct Saved {
    bool capture, in_pass;
    uint32_t screen;
  };
  static Saved saved;
  remaster::SetAheadState([] { saved = {g_capture, g_in_pass, g_screen}; },
                          [] { g_capture = saved.capture, g_in_pass = saved.in_pass, g_screen = saved.screen; });
  LOG("gridrunner: remaster hooks installed");
}

}  // namespace

void Start() { g_installed = g_capture = g_in_pass = false; }

template <class M>
void Update(M* m) {
  g_a = &AddrsOf(*m);
  int state = grid::GameState(*m);
  // From the title on (game memory holds the packed program until the title has been seen).
  if (!g_installed && (state == grid::kTitle || Captured(state))) Install(m);
  if (!g_installed) return;
  remaster::DrawQueued(m, "gridrunner");
  // The ship-lost screen (2026-11-07, owner: still 50 a second): a still picture under raster bands rolling up a
  // line a frame - crossfaded between frames (remaster::SetCrossfade).
  remaster::SetCrossfade(state == grid::kShipLost && remaster::Enabled());
  if (Frozen(state) && remaster::Enabled()) remaster::Hold();
  // Left play some other way than through the draw pass: the ST picture.
  else if (g_capture && !Captured(state)) g_capture = false, remaster::Stop();
}

template void Update(st::Machine*);
template void Update(amiga::Machine*);

}  // namespace remaster_grid
