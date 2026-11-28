// gr64_view.cpp - see gr64_view.h.
#include "gr64_view.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <initializer_list>

#include "c64lite.h"

namespace gr64view {
namespace {

// The game's characters and colours (reference/gridrunner/src/c64/gridrunner.asm).
constexpr uint8_t kGrid = 0x00, kSpace = 0x20, kOrange = 0x08;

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

// A glide: from (sx, sy) at t0 to (ex, ey) over dur frames (pixels from the screen's top left).
struct Seg {
  double t0 = 0, dur = 0;
  float sx = 0, sy = 0, ex = 0, ey = 0;
};
struct Track {
  bool live = false;
  int cx = 0, cy = 0;
  double last_step = -1, step = 1;
  Seg seg[4];   // the latest glides, newest last (the display runs up to a frame behind the CPU)
  int n = 0;
};
Track g_tracks[kObjects];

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

void PosAt(const Track& t, double clock, float* x, float* y) {
  if (t.n == 0) { *x = float(t.cx * 8); *y = float(t.cy * 8); return; }
  int k = t.n - 1;
  while (k > 0 && t.seg[k].t0 > clock) --k;   // the glide the display is in (the oldest if it's earlier still)
  const Seg& s = t.seg[k];
  if (clock <= s.t0 || s.dur <= 0) {
    const bool before = clock < s.t0 && s.dur > 0;
    *x = before ? s.sx : s.ex;
    *y = before ? s.sy : s.ey;
    return;
  }
  const float f = float(std::min(1.0, (clock - s.t0) / s.dur));
  *x = s.sx + (s.ex - s.sx) * f;
  *y = s.sy + (s.ey - s.sy) * f;
}

void AddSeg(Track& t, const Seg& s) {
  if (t.n == 4) {
    for (int k = 0; k < 3; ++k) t.seg[k] = t.seg[k + 1];
    t.n = 3;
  }
  t.seg[t.n++] = s;
}

void Observe(double clock) {
  for (int i = 0; i < kObjects; ++i) {
    Track& t = g_tracks[i];
    int x = 0, y = 0;
    if (!CellOf(i, &x, &y)) { t.live = false; continue; }
    if (!t.live) {   // new in play: placed where it is
      t = Track{};
      t.live = true;
      t.cx = x;
      t.cy = y;
      t.step = kKinds[KindOf(i)].step;
      continue;
    }
    if (x == t.cx && y == t.cy) continue;
    Seg s;
    s.t0 = clock;
    s.ex = float(x * 8);
    s.ey = float(y * 8);
    if (std::abs(x - t.cx) > 1 || std::abs(y - t.cy) > 1) {   // a jump (wrap, new life): no glide
      s.sx = s.ex;
      s.sy = s.ey;
      s.dur = 0;
    } else {
      // steady stepping: the glide takes as long as the steps do (a long pause doesn't count)
      const double gap = clock - t.last_step;
      if (t.last_step >= 0 && gap > 0.05 && gap < t.step * 2.5) t.step = t.step * 0.6 + gap * 0.4;
      PosAt(t, clock, &s.sx, &s.sy);   // from wherever it shows now
      s.dur = t.step;
    }
    AddSeg(t, s);
    t.cx = x;
    t.cy = y;
    t.last_step = clock;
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
  c64lite::SetObserver(Observe);
}

void Reset() {
  for (Track& t : g_tracks) t = Track{};
}

void Render(lr::Frame& out, double clock) {
  const uint8_t* m = c64lite::Ram();
  struct Draw { int i; uint8_t ch, col; };
  Draw draws[kObjects];
  int nd = 0;
  std::fill(std::begin(g_swap), std::end(g_swap), false);
  for (int i = 0; i < kObjects; ++i) {
    const Track& t = g_tracks[i];
    if (!t.live) continue;
    const int cell = t.cy * 40 + t.cx;
    const uint8_t ch = m[0x0400 + cell];
    bool shown = false;
    for (uint8_t c : kKinds[KindOf(i)].chars) shown |= ch == c;
    if (!shown || g_swap[cell]) continue;   // (not on screen as itself: exploding, materialising ...)
    g_swap[cell] = true;
    draws[nd++] = {i, ch, uint8_t(c64lite::Peek(uint16_t(0xD800 + cell)) & 15)};
  }
  c64lite::RenderScreen(out, SwapCell);
  // bombs and droids first, the ship last (on top)
  for (int k = nd - 1; k >= 0; --k) {
    const Draw& d = draws[k];
    float x = 0, y = 0;
    PosAt(g_tracks[d.i], clock, &x, &y);
    c64lite::DrawGlyph(out, int(std::lround(x)), int(std::lround(y)), d.ch, d.col);
  }
}

}  // namespace gr64view
