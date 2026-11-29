// mx20_view.cpp - see mx20_view.h.
#include "mx20_view.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <initializer_list>
#include <iterator>

#include "glide.h"
#include "vic20lite.h"

namespace mx20view {
namespace {

// The game's characters and colours (reference/matrix/src/vic20/matrix.asm).
constexpr uint8_t kGrid = 0x00, kSpace = 0x20, kGridColor = 0x02, kGreen = 0x05, kCyan = 0x03, kYellow = 0x07;
constexpr uint8_t kShip = 0x07, kShipLeft = 0x0B, kShipRight = 0x0C, kBulletUp = 0x09, kBulletDown = 0x08;
constexpr uint8_t kLeftZapper = 0x01, kBottomZapper = 0x02, kCameloid = 0x5E, kLeftCameloid = 0x61;
constexpr int kCols = 22, kRows = 23, kCells = kCols * kRows;
constexpr uint16_t kScreen = 0x1000;
constexpr int kZapperRow = 22;
// MainGameLoop: the variables are read only there (mid-routine they're half-written).
constexpr uint16_t kMainLoop = 0x2343;
bool InGrid(int x, int y) { return x >= 1 && x <= 20 && y >= 3 && y <= 21; }

enum Kind { kKShip, kKBullet, kKLeftZapper, kKBottomZapper, kKLaserHead, kKDroid, kKCameloid, kKBomb };
struct KindInfo {
  std::initializer_list<uint8_t> chars;   // the screen shows it with one of these (in its cell, or next to it)
  double step;                            // frames a step takes at the start (then: as measured)
  bool half;                              // tracked in half cells
};
const KindInfo kKinds[] = {
    {{kShip, kShipLeft, kShipRight}, 3.8, false},   // ship: a cell every 256 passes
    {{kBulletUp, kBulletDown}, 0.7, true},          // bullet: half a cell every 48 passes
    {{kLeftZapper, 0x3C, 0x3D}, 7.7, true},         // left zapper: half a cell every 512 passes
    {{kBottomZapper, 0x3A, 0x3B}, 7.7, true},       // bottom zapper
    {{0x03, 0x04}, 0.7, false},                     // the horizontal laser's head
    {{0x13, 0x14, 0x15}, 3.8, false},               // a droid segment
    {{0x5E, 0x5F, 0x60, 0x61, 0x62, 0x63}, 2.0, false},   // a cameloid (two half characters between cells)
    {{0x0A}, 3.8, false},                           // a falling bomb
};

constexpr int kDroids = 64, kCameloids = 32, kBombs = 32;
constexpr int kFirstDroid = 5, kFirstCameloid = kFirstDroid + kDroids, kFirstBomb = kFirstCameloid + kCameloids;
constexpr int kObjects = kFirstBomb + kBombs;
glide::Track g_tracks[kObjects];
glide::Shown g_shown[kObjects];
bool g_ship_steps = true;
glide::Track g_ship_from;
bool g_ship_from_on = false;
double g_ship_back = 0;
double g_shown_clock = -1;

Kind KindOf(int i) {
  if (i < kFirstDroid) return Kind(i);
  return i < kFirstCameloid ? kKDroid : i < kFirstBomb ? kKCameloid : kKBomb;
}

// The thing's place now (cells, or half cells for kKinds[].half), from the game's variables (false: not in play).
bool PlaceOf(int i, int* x, int* y) {
  const uint8_t* m = vic20lite::Ram();
  switch (KindOf(i)) {
    case kKShip: *x = m[0x0A]; *y = m[0x0B]; return InGrid(*x, *y);
    case kKBullet: {   // (deflected bullets - bulletType $10 / $20 / $30 - are left as the game draws them)
      const uint8_t type = m[0x10];
      if (type == 0 || (type & 0xF0)) return false;
      *x = 2 * m[0x11];
      *y = 2 * m[0x12] + ((type & 2) ? 0 : 1);   // drawn high in its cell, or low
      return InGrid(m[0x11], m[0x12]);
    }
    case kKLeftZapper: *x = 0; *y = 2 * m[0x15] + (m[0x17] & 1); return m[0x15] >= 3 && m[0x15] <= 21;
    case kKBottomZapper:
      *x = 2 * m[0x14] + (m[0x17] & 1);
      *y = 2 * kZapperRow;
      return m[0x14] >= 1 && m[0x14] <= 20;
    case kKLaserHead: *x = m[0x1A]; *y = m[0x1C]; return m[0x18] == 0 && m[0x1A] < m[0x1B] && InGrid(*x, *y);
    case kKDroid: {
      const int k = i - kFirstDroid + 1;   // the arrays count from 1
      if (k > m[0x28]) return false;
      *x = m[0x1900 + k];
      *y = m[0x1980 + k];
      return InGrid(*x, *y);
    }
    case kKCameloid: {
      const int k = i - kFirstCameloid + 1;
      if (k > m[0x31]) return false;
      *x = m[0x1A80 + k];
      *y = m[0x1B00 + k];
      return InGrid(*x, *y);
    }
    case kKBomb: {
      const int k = i - kFirstBomb + 1;
      const uint8_t hi = m[0x1320 + k];
      const int cell = int(m[0x1300 + k] | hi << 8) - kScreen;
      if (hi == 0 || cell < 0 || cell >= kCells) return false;
      *x = cell % kCols;
      *y = cell / kCols;
      return true;
    }
  }
  return false;
}

void Observe(double clock) {
  // the zappers lead (half a cell every ~8 frames, always the same way): the laser fires where the bottom one is drawn
  static const glide::Lead kLeftLane{0, 0, 6, 43}, kBottomLane{2, 41, 2 * kZapperRow, 2 * kZapperRow};
  for (int i = 0; i < kObjects; ++i) {
    int x = 0, y = 0;
    const bool live = PlaceOf(i, &x, &y);
    const Kind k = KindOf(i);
    const glide::Lead* lead = k == kKLeftZapper ? &kLeftLane : k == kKBottomZapper ? &kBottomLane : nullptr;
    glide::Observe(g_tracks[i], live, x, y, clock, kKinds[k].step, lead);
  }
}

// This picture's hidden cells: they show what's under the things (grid, or space outside it).
bool g_swap[kCells];
bool SwapCell(int cell, uint8_t* ch, uint8_t* col) {
  if (cell >= kCells || !g_swap[cell]) return false;
  const int x = cell % kCols, y = cell / kCols;
  if (InGrid(x, y)) {
    *ch = kGrid;
    *col = kGridColor;
  } else {
    *ch = kSpace;
  }
  return true;
}

bool Shows(int x, int y, Kind k) {
  if (x < 0 || x >= kCols || y < 0 || y >= kRows) return false;
  const uint8_t ch = vic20lite::ScreenChar(y * kCols + x);
  for (uint8_t c : kKinds[k].chars)
    if (ch == c) return true;
  return false;
}
void Hide(int x, int y, Kind k) {
  if (Shows(x, y, k)) g_swap[y * kCols + x] = true;
}

// The ship in steps, as the original moves it: a sideways step (diagonals too) shows the ship half a cell short of its
// new cell first - the game draws it there as SHIP_LEFT / SHIP_RIGHT across the two cells (the ship's own pixels moved
// 4 px) for 128 passes (frameControlCounter 0 -> $80), then the whole ship in the cell. Up / down steps are whole.
constexpr int kHalfPasses = 128, kPassCycles = 254;   // (the pass clock's even pass: games8 NativePassClock)
void ShipStepAt(const glide::Track& t, double clock, float* x, float* y) {
  glide::CellAt(t, clock, x, y);
  int k = t.n - 1;
  while (k >= 0 && t.seg[k].t0 > clock) --k;
  if (k < 0) return;
  const glide::Seg& s = t.seg[k];
  const float from_x = k > 0 ? t.seg[k - 1].ex : std::round(s.sx / 8) * 8;   // the cell it stepped from
  const float dx = s.ex - from_x;
  const double half = double(kHalfPasses) * kPassCycles / vic20lite::Time().frame_cycles;
  if (std::fabs(dx) == 8 && clock - s.t0 < half) *x = s.ex - dx / 2;
}

}  // namespace

void Install() {
  Reset();
  vic20lite::SetObserver(Observe, kMainLoop);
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
  g_ship_from = reinterpret_cast<const glide::Track*>(tracks->data())[kKShip];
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
  struct Draw { int i; uint8_t ch, col; };
  Draw draws[kObjects];
  int nd = 0;
  std::fill(std::begin(g_swap), std::end(g_swap), false);
  for (int i = 0; i < kObjects; ++i) {
    const glide::Track& t = g_tracks[i];
    const Kind k = KindOf(i);
    if (!t.live) continue;
    const int s = kKinds[k].half ? 2 : 1;
    const int cx = t.cx / s, cy = t.cy / s;   // its cell (half tracks: the one it's in, or the first of the two)
    switch (k) {
      case kKShip: {   // whole or halves (its sideways step): in its cell and the one it came from
        if (!Shows(cx, cy, k) && !Shows(cx - 1, cy, k) && !Shows(cx + 1, cy, k)) break;   // (exploding ...)
        // the ship from a shallower run-ahead: every ship character on this (deeper) screen hidden
        if (g_ship_from_on && g_ship_from.live) {
          for (int c = 0; c < kCells; ++c)
            if (Shows(c % kCols, c / kCols, k)) g_swap[c] = true;
        } else {
          for (int dx = -1; dx <= 1; ++dx) Hide(cx + dx, cy, k);
        }
        draws[nd++] = {i, kShip, kGreen};
        break;
      }
      case kKBullet: {
        if (!Shows(cx, cy, k)) break;
        Hide(cx, cy, k);
        draws[nd++] = {i, kBulletUp, vic20lite::ScreenColor(cy * kCols + cx)};
        break;
      }
      case kKLeftZapper:
      case kKBottomZapper: {   // the lane's zapper characters (whole or halves) all hidden; the whole one drawn
        bool any = false;
        for (int n = 0; n < (k == kKLeftZapper ? kRows : kCols); ++n) {
          const int x = k == kKLeftZapper ? 0 : n, y = k == kKLeftZapper ? n : kZapperRow;
          if (Shows(x, y, k)) { g_swap[y * kCols + x] = true; any = true; }
        }
        if (any) draws[nd++] = {i, k == kKLeftZapper ? kLeftZapper : kBottomZapper, kCyan};
        break;
      }
      case kKCameloid: {   // (two half characters while it steps: its cell and the one beside)
        if (!Shows(cx, cy, k) && !Shows(cx - 1, cy, k) && !Shows(cx + 1, cy, k)) break;
        for (int dx = -1; dx <= 1; ++dx) Hide(cx + dx, cy, k);
        const bool left = vic20lite::Ram()[0x1B80 + (i - kFirstCameloid + 1)] & 0x40;
        draws[nd++] = {i, left ? kLeftCameloid : kCameloid, kYellow};
        break;
      }
      default: {   // laser head, droids, bombs: one cell, as itself
        const int cell = cy * kCols + cx;
        if (!Shows(cx, cy, k) || g_swap[cell]) break;
        g_swap[cell] = true;
        draws[nd++] = {i, vic20lite::ScreenChar(cell), vic20lite::ScreenColor(cell)};
        break;
      }
    }
  }
  vic20lite::RenderScreen(out, SwapCell);
  // bombs, cameloids and droids first, the ship last (on top)
  for (int n = nd - 1; n >= 0; --n) {
    const Draw& d = draws[n];
    float x = 0, y = 0;
    if (d.i == kKShip && g_ship_from_on && g_ship_from.live) {   // a shallower run-ahead's ship (no easing)
      if (g_ship_steps) ShipStepAt(g_ship_from, clock - g_ship_back, &x, &y);
      else glide::PosAt(g_ship_from, clock - g_ship_back, &x, &y);
    } else if (d.i == kKShip && g_ship_steps) {
      ShipStepAt(g_tracks[d.i], clock, &x, &y);   // (no easing: it clicks from cell to cell, sideways in halves)
    } else {
      glide::PosAt(g_tracks[d.i], clock, &x, &y);
      x += g_shown[d.i].ox;
      y += g_shown[d.i].oy;
    }
    if (kKinds[KindOf(d.i)].half) { x *= 0.5f; y *= 0.5f; }   // half-cell units: 4 px each
    vic20lite::DrawGlyph(out, int(std::lround(x)), int(std::lround(y)), d.ch, d.col);
  }
}

}  // namespace mx20view
