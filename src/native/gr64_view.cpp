// gr64_view.cpp - see gr64_view.h.
#include "gr64_view.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <initializer_list>

#include "c64lite.h"
#include "glide.h"

namespace gr64view {
namespace {

// The game's characters and colours (reference/gridrunner/src/c64/gridrunner.asm).
constexpr uint8_t kGrid = 0x00, kSpace = 0x20, kOrange = 0x08;
constexpr uint8_t kShipChar = 0x07;
// The main loop's top (MainGameLoop: JSR UpdateShipPosition, JSR CheckForPausePressed, JMP MainLoop - where the game
// runs relocated): the variables are read only there, never half-updated.
constexpr uint16_t kMainGameLoop = 0x8393;

// One kind of moving thing: how to find its cell, which screen characters show it, how long a step usually takes.
enum Kind { kShip, kBullet, kLeftZapper, kBottomZapper, kLaserHead, kDroid, kBomb };
struct KindInfo {
  std::initializer_list<uint8_t> chars;   // the screen shows it with one of these
  double step;                            // frames a step takes at the start (then: as measured)
};
const KindInfo kKinds[] = {
    {{0x07}, 2.6},               // ship: every 129 main-loop passes (~49 a PAL frame)
    {{0x08, 0x09}, 1.0},         // bullet: a cell every 2 x 24 passes (it animates between)
    {{0x01}, 5.3},               // left zapper: every 2 x 129 passes
    {{0x02}, 5.3},               // bottom zapper
    {{0x04, 0x05}, 0.5},         // the left laser's head: every 24 passes
    {{0x13, 0x14, 0x15}, 2.6},   // a droid segment: every 128 passes
    {{0x0A}, 1.3},               // a falling bomb: every 64 passes
};

constexpr int kDroids = 64, kBombs = 24;
constexpr int kObjects = 5 + kDroids + kBombs;

glide::Track g_tracks[kObjects];
glide::Shown g_shown[kObjects];   // run-ahead corrections being eased out
bool g_ship_steps = true;
glide::Track g_ship_from;          // SetShipFrom's ship track
bool g_ship_from_on = false;
double g_ship_back = 0;
double g_shown_clock = -1;         // the clock last drawn

Kind KindOf(int i) {
  if (i < 5) return Kind(i);
  return i < 5 + kDroids ? kDroid : kBomb;
}

// The thing's cell now, from the game's variables (false: not in play).
bool CellOf(int i, int* x, int* y) {
  const uint8_t* m = c64lite::Ram();
  switch (KindOf(i)) {
    case kShip: *x = m[0x0B]; *y = m[0x0C]; return *x >= 1 && *x <= 38 && *y >= 3 && *y <= 21;
    case kBullet: *x = m[0x10]; *y = m[0x11]; return *y != 0xFF && *y < 25 && *x < 40;
    case kLeftZapper: *x = 0; *y = m[0x15]; return *y < 25;
    case kBottomZapper: *x = m[0x16]; *y = 0x16; return *x < 40;
    case kLaserHead: *x = m[0x1B]; *y = m[0x1A]; return m[0x18] == 0xFF && *x < 40 && *y < 25;
    case kDroid: {
      const int k = i - 5 + 1;   // the arrays count from 1
      if (k > m[0x24]) return false;
      *x = m[0x10FF + k];
      *y = m[0x11FF + k];
      return *x < 40 && *y < 25;
    }
    case kBomb: {
      const int k = i - 5 - kDroids + 1;
      if (m[0x101F + k] == 0xFF) return false;
      const int cell = (m[0x0FFF + k] | m[0x101F + k] << 8) - 0x0400;
      if (cell < 0 || cell >= 1000) return false;
      *x = cell % 40;
      *y = cell / 40;
      return true;
    }
  }
  return false;
}

// The shot moves in half cells: its glyph has it in the cell's lower half (8), then the upper (9), then the
// next cell's lower ... - a step a glyph. Tracked so (unit 4: half cells) and drawn with the upper glyph at its place:
// one steady glide, as the original's half steps (by cells, the glide and the glyph's own jump made a sawtooth up to
// 12 px behind the shot the game has).
constexpr uint8_t kShotLow = 0x08, kShotHigh = 0x09;
int TrackCell(int i, const glide::Track& t) { return i == kBullet ? (t.cy >> 1) * 40 + (t.cx >> 1) : t.cy * 40 + t.cx; }

void Observe(double clock) {
  for (int i = 0; i < kObjects; ++i) {
    int x = 0, y = 0;
    const bool live = CellOf(i, &x, &y);
    if (i == kBullet) {
      const bool low = live && c64lite::Ram()[0x0400 + y * 40 + x] == kShotLow;
      glide::Observe(g_tracks[i], live, x * 2, y * 2 + (low ? 1 : 0), clock, kKinds[kBullet].step / 2, nullptr, 4);
      continue;
    }
    // the zappers lead (always the same way, a cell every 2 x 129 passes): the laser fires where they're drawn
    // (lanes: the left one rows 3..21, the bottom one columns 1..38)
    static const glide::Lead kLeftLane{0, 0, 3, 21}, kBottomLane{1, 38, 0x16, 0x16};
    const Kind k = KindOf(i);
    const glide::Lead* lead = k == kLeftZapper ? &kLeftLane : k == kBottomZapper ? &kBottomLane : nullptr;
    glide::Observe(g_tracks[i], live, x, y, clock, kKinds[k].step, lead);
  }
}

// This picture's swapped cells: the things' own cells show what's under them.
bool g_swap[1000];
bool SwapCell(int cell, uint8_t* ch, uint8_t* col) {
  if (!g_swap[cell]) return false;
  const int x = cell % 40, y = cell / 40;
  if (x == 0 || y == 0x16) {   // the zapper lanes are empty
    *ch = kSpace;
  } else {
    *ch = kGrid;
    *col = kOrange;
  }
  return true;
}

}  // namespace

void Install() {
  Reset();
  c64lite::SetObserver(Observe, kMainGameLoop);
}

void Reset() {
  for (glide::Track& t : g_tracks) t = glide::Track{};
  for (glide::Shown& s : g_shown) s = glide::Shown{};
  g_shown_clock = -1;
}

void Snapshot(std::vector<uint8_t>& out) {
  const uint8_t* p = reinterpret_cast<const uint8_t*>(g_tracks);
  out.assign(p, p + sizeof g_tracks);
}
void Restore(const std::vector<uint8_t>& in) {
  if (in.size() == sizeof g_tracks) std::memcpy(g_tracks, in.data(), sizeof g_tracks);
}

void SetShipSteps(bool steps) { g_ship_steps = steps; }

void SetShipFrom(const std::vector<uint8_t>* tracks, double frames_back) {
  g_ship_from_on = tracks && tracks->size() == sizeof g_tracks;
  if (!g_ship_from_on) return;
  g_ship_from = reinterpret_cast<const glide::Track*>(tracks->data())[kShip];
  g_ship_back = frames_back;
}

void Reconcile(const std::vector<uint8_t>& old_tracks) {
  if (old_tracks.size() != sizeof g_tracks || g_shown_clock < 0) return;
  const glide::Track* old_t = reinterpret_cast<const glide::Track*>(old_tracks.data());
  for (int i = 0; i < kObjects; ++i) glide::Correct(g_shown[i], old_t[i], g_tracks[i], g_shown_clock);
}

void Render(lr::Frame& out, double clock) {
  if (g_shown_clock >= 0) {
    const double dt = clock - g_shown_clock;
    for (glide::Shown& s : g_shown) glide::Decay(s, dt);
  }
  g_shown_clock = clock;
  const uint8_t* m = c64lite::Ram();
  struct Draw { int i; uint8_t ch, col; };
  Draw draws[kObjects];
  int nd = 0;
  std::fill(std::begin(g_swap), std::end(g_swap), false);
  // The ship from a shallower run-ahead: every ship character on this (deeper) screen hidden - the game may have drawn
  // it in its next cell before its position was next read - and the one ship drawn from that run-ahead's track.
  // Only where the ship can be - columns 1..38, rows 3..21: the HUD's lives counter is a ship character too, which
  // was hidden as grid - a "+" - and drew the ship on the level screens (GitHub issue 1). And only while both tracks
  // agree with this screen: they're read at the main loop's top, which doesn't run through a death or a new grid's
  // start - they keep the old place while the game draws the new ship (issue 2, the Atari's): then the screen as drawn.
  auto in_play = [](int cell) { return cell % 40 >= 1 && cell % 40 <= 38 && cell / 40 >= 3 && cell / 40 <= 21; };
  const glide::Track& st = g_tracks[kShip];
  bool ship_from = g_ship_from_on && glide::Near(g_ship_from, st, 3);
  int ship_cell = -1;
  if (ship_from) {
    for (int cell = 0; cell < 1000; ++cell)
      if (in_play(cell) && m[0x0400 + cell] == kShipChar && std::abs(cell % 40 - st.cx) <= 1 &&
          std::abs(cell / 40 - st.cy) <= 1)
        ship_cell = cell;
    ship_from = ship_cell >= 0;
  }
  if (ship_from) {
    for (int cell = 0; cell < 1000; ++cell)
      if (in_play(cell) && m[0x0400 + cell] == kShipChar) g_swap[cell] = true;
    draws[nd++] = {kShip, kShipChar, uint8_t(c64lite::Peek(uint16_t(0xD800 + ship_cell)) & 15)};
  }
  for (int i = 0; i < kObjects; ++i) {
    const glide::Track& t = g_tracks[i];
    if (!t.live || (i == kShip && ship_from)) continue;
    const int cell = TrackCell(i, t);
    if (cell < 0 || cell >= 1000) continue;
    const uint8_t ch = m[0x0400 + cell];
    bool shown = false;
    for (uint8_t c : kKinds[KindOf(i)].chars) shown |= ch == c;
    if (!shown || g_swap[cell]) continue;   // (not on screen as itself: exploding, materialising ...)
    g_swap[cell] = true;
    draws[nd++] = {i, i == kBullet ? kShotHigh : ch, uint8_t(c64lite::Peek(uint16_t(0xD800 + cell)) & 15)};
  }
  c64lite::RenderScreen(out, SwapCell);
  // bombs and droids first, the ship last (on top)
  for (int k = nd - 1; k >= 0; --k) {
    const Draw& d = draws[k];
    float x = 0, y = 0;
    if (d.i == kShip && ship_from) {   // a shallower run-ahead's ship (no easing)
      if (g_ship_steps) glide::CellAt(g_ship_from, clock - g_ship_back, &x, &y);
      else glide::PosAt(g_ship_from, clock - g_ship_back, &x, &y);
    } else if (d.i == kShip && g_ship_steps) {
      glide::CellAt(g_tracks[d.i], clock, &x, &y);   // (no easing either: it clicks from cell to cell)
    } else {
      glide::PosAt(g_tracks[d.i], clock, &x, &y);
      x += g_shown[d.i].ox;
      y += g_shown[d.i].oy;
    }
    c64lite::DrawGlyph(out, int(std::lround(x)), int(std::lround(y)), d.ch, d.col);
  }
}

}  // namespace gr64view
