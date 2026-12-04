// vr_smooth.h - the Voidrunner smooth look's shared parts (vr64_view on the C64, vr16_view on the C16: the same game,
// the same routines at other addresses): the enemies' glide lengths from their cadence, their last-seen look, and
// the background's moving dots (read back from the star tile, glided, drawn in a finer picture).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "glide.h"
#include "lr_host.h"   // lr::Frame

namespace vrsmooth {

constexpr int kEnemies = 32;

// The enemies' glides last as long as their steps really take. Each type steps every so many passes, exactly (its
// behaviour's timer counts the enemy batches, every 48 passes: 144 for most, 96 for the quick ones), but measured in
// time the steps were too uneven to learn from (and a learned 4-frame step was never reached from the first guess:
// the glides took ~1 frame and the enemies then sat ~3 - slide, stop, slide). So: passes a step, by type (learned
// from any enemy of it), times the frames a pass takes now (the mean over the last ~400 passes). In the snapshots.
struct Cadence {
  uint16_t passes[16] = {};
  uint32_t last[kEnemies] = {};
  uint16_t own[kEnemies] = {};   // each enemy's own last step, in passes (0: none yet)
  double frames_per_pass = 1.0 / 38, last_clock = -1;
  uint32_t sync = 0;             // the pass count at last_clock
};

// At each pass (the observer, `sync` = the machine's SyncCount): the frames a pass takes - the passes' mean over ~384
// (the pass clock's window), IRQs and all.
inline void CadencePass(Cadence& c, double clock, uint32_t sync) {
  if (c.last_clock >= 0) {
    const double dt = clock - c.last_clock;
    if (dt >= 0 && dt < 2) c.frames_per_pass += (dt - c.frames_per_pass) / 384;   // (not across a load, a skip)
  }
  c.last_clock = clock;
  c.sync = sync;
}

// Enemy k (of `type`) at the pass `now` (SyncCount), live at x, y, its track as before this pass: the frames its glide
// to there takes (0: not known - the track's own guess).
inline double EnemyStep(Cadence& c, const glide::Track& t, int k, int type, uint32_t now, bool live, int x, int y) {
  type &= 15;
  if (!live) return 0;
  if (!t.live) {   // new in play: counted from here
    c.last[k] = now;
    c.own[k] = 0;
    return 0;
  }
  if (x == t.cx && y == t.cy) return 0;
  const uint32_t passes = now - c.last[k];
  c.last[k] = now;
  c.own[k] = passes >= 24 && passes <= 1000 ? uint16_t(passes) : 0;
  if (passes >= 24 && passes <= 1000) c.passes[type] = uint16_t(passes);   // (longer: a pause, not a pace)
  // (6% longer: a step due a little early - the moments jitter +-0.2 frame - cuts the glide short, a touch slower,
  // instead of one due late stopping it a moment)
  return c.passes[type] * c.frames_per_pass * 1.06;
}

// Enemies drawn at a steady speed, by the game's own phase (2026-12-04, owner: the enemies "sometimes slow down and
// speed up"). The phase of enemy k's step is exact in passes: the passes since its last step (the pass count now -
// at `clock`, between passes, from the frames a pass takes) over the passes its steps take (its own last one, else
// its type's). The place that phase gives - from the cell before to its cell - is where the glide would be if the
// passes were even in time; they aren't (none while the frame's IRQ works, more in a quiet pass), so the place
// jitters a little picture to picture. Drawn: a place moving on at the step's own speed (a cell in passes x frames a
// pass), steered toward the phase's place (35% of the gap a frame) - even motion, on the game's timing. Display
// state only (not in the snapshots: it follows whatever the tracks say). False: not stepping steadily (new, a jump,
// a pace not known): the caller draws the glide.
struct Steady {
  float x = 0, y = 0;
  double clock = -1;
};
inline bool SteadyAt(Steady& s, const Cadence& c, const glide::Track& t, int k, int type, double clock, float* x,
                     float* y) {
  const int passes = c.own[k] ? c.own[k] : c.passes[type & 15];
  const glide::Seg& seg = t.seg[t.n > 0 ? t.n - 1 : 0];
  if (!t.live || t.n == 0 || seg.dur <= 0 || (t.dx == 0 && t.dy == 0) || passes <= 0 || c.last_clock < 0 ||
      c.frames_per_pass <= 0) {
    s.clock = -1;
    return false;
  }
  const float u = float(t.unit);
  const float cx = float(t.cx) * u, cy = float(t.cy) * u, dx = float(t.dx) * u, dy = float(t.dy) * u;
  const double now = double(c.sync) + (clock - c.last_clock) / c.frames_per_pass;   // passes, fractional
  const double phase = (now - double(c.last[k])) / passes;
  // the phase's place: from the cell before (0) to its cell (1); a step due a little late: on a little past it (up to
  // 0.15 of a cell); later still, it has stopped - at its cell
  float px = cx, py = cy, vx = 0, vy = 0;
  const double frames_a_step = passes * c.frames_per_pass;
  if (phase <= 1.15) {
    const float f = float(std::max(phase, -0.1)) - 1.f;
    px = cx + dx * f;
    py = cy + dy * f;
    vx = float(dx / frames_a_step);
    vy = float(dy / frames_a_step);
  }
  const double dt = clock - s.clock;
  if (s.clock < 0 || dt < 0 || dt > 3 || std::fabs(px - s.x) > u * 0.75f || std::fabs(py - s.y) > u * 0.75f) {
    s.x = px, s.y = py;   // (a start, a turn the place can't follow, a jump)
  } else {
    const float k_dt = float(std::min(1.0, 0.35 * dt));
    s.x += vx * float(dt) + (px - s.x) * k_dt;
    s.y += vy * float(dt) + (py - s.y) * k_dt;
  }
  s.clock = clock;
  *x = s.x;
  *y = s.y;
  return true;
}

// Each enemy's glyph as last seen on screen at its cell (display state): drawn from it for up to kLookHold frames
// while the cell doesn't show it - the game erases one a frame or two before its slot goes (a hit, as our gliding
// shot is still on its way), and two in one cell show as one. Never seen on screen (a slot parked, not in play
// yet): not drawn.
struct Look {
  uint8_t ch = 0, col = 0;
  double seen = -1;
};
constexpr double kLookHold = 2.0;

// The background's moving dots. The star pattern is a 32 x 32 pixel tile - characters $0F..$1E, 4 x 4 of them
// (StarChar) - into which the frame's IRQ plots a few dots (one of three effects by level) on a 16 x 16 grid: a
// multicolour pixel of value 1 (background colour 1), two lines tall on the C64, one on the C16 after its first level
// - clearing it first. The game steps them once a frame at most (one effect every other), so they moved at 50 / 25
// Hz in 2-pixel jumps. Smooth look: the dots read back from the tile whenever it changes, each matched to the dot it
// was (the nearest, a step of one grid cell at most - the tile wraps), and glided like everything else; the tile's
// characters drawn empty and the dots drawn at their glide's position in a finer picture. Coordinates unwrapped (a
// dot leaving one side comes in at the other, as itself); kept near 0 by whole tiles. In the snapshots.
constexpr int kDots = 32;
struct Dots {
  uint8_t bits[128] = {};
  bool have = false, ok = false;   // ok: the tile holds only dots (else the game's tile is drawn as it is)
  int height = 2;                  // lines a dot
  bool live[kDots] = {};
  int ux[kDots] = {}, uy[kDots] = {};
  double last_change = -1, step = 1.0;
  glide::Track tracks[kDots];
};

// The tile's dots (grid cells, 0..15 each way) and their height - false: it holds something else.
inline bool TileDots(const uint8_t* b, int* xs, int* ys, int* n, int* height) {
  *n = 0;
  *height = 2;
  bool one = false, two = false;
  for (int j = 0; j < 16; ++j)
    for (int i = 0; i < 16; ++i) {
      const int a = (j / 4) * 32 + (i / 4) * 8 + (j % 4) * 2;
      const int v = (b[a] >> (6 - 2 * (i % 4))) & 3, w = (b[a + 1] >> (6 - 2 * (i % 4))) & 3;
      // (a dot is pixel value 1 on its line, and on the next too or not)
      if (v != 1 && v != 0) return false;
      if (v == 0 ? w != 0 : (w != 0 && w != 1)) return false;
      if (!v) continue;
      (w ? two : one) = true;
      if (*n < 256) xs[*n] = i, ys[*n] = j, ++*n;
    }
  if (one && two) return false;
  *height = one ? 1 : 2;
  return true;
}

inline void ObserveDots(Dots& d, const uint8_t* tile, double clock) {
  if (d.have && std::memcmp(tile, d.bits, sizeof d.bits) == 0) return;
  std::memcpy(d.bits, tile, sizeof d.bits);
  int xs[256], ys[256], n = 0, height = 2;
  d.ok = TileDots(tile, xs, ys, &n, &height);
  if (!d.ok || n > kDots) {   // (not dots: forget them)
    d.ok = false;
    for (int k = 0; k < kDots; ++k) d.live[k] = false, glide::Observe(d.tracks[k], false, 0, 0, clock, 1);
    d.have = true;
    return;
  }
  d.height = height;
  if (d.have && d.last_change >= 0) {
    const double gap = clock - d.last_change;
    if (gap > 0.3 && gap < 12) d.step = d.step * 0.7 + gap * 0.3;   // (slowed dots step every few frames)
  }
  d.have = true;
  d.last_change = clock;
  // match: the nearest first (still, then a cell's step), the tile wrapping
  struct Pair { int dist, k, m, dx, dy; };
  Pair pairs[kDots * kDots];
  int np = 0;
  for (int k = 0; k < kDots; ++k) {
    if (!d.live[k]) continue;
    for (int m = 0; m < n; ++m) {
      const int dx = ((xs[m] - d.ux[k]) % 16 + 24) % 16 - 8, dy = ((ys[m] - d.uy[k]) % 16 + 24) % 16 - 8;
      const int dist = std::max(std::abs(dx), std::abs(dy));
      if (dist <= 1) pairs[np++] = {dist, k, m, dx, dy};
    }
  }
  std::stable_sort(pairs, pairs + np, [](const Pair& a, const Pair& b) { return a.dist < b.dist; });
  bool kept[kDots] = {}, placed[256] = {};
  for (int p = 0; p < np; ++p) {
    const Pair& q = pairs[p];
    if (kept[q.k] || placed[q.m]) continue;
    kept[q.k] = placed[q.m] = true;
    d.ux[q.k] += q.dx;
    d.uy[q.k] += q.dy;
    if (std::abs(d.ux[q.k]) > 1024 || std::abs(d.uy[q.k]) > 1024) {   // (back near 0 by whole tiles: placed)
      d.ux[q.k] = xs[q.m];
      d.uy[q.k] = ys[q.m];
      glide::Observe(d.tracks[q.k], false, 0, 0, clock, d.step);
    }
    glide::Observe(d.tracks[q.k], true, d.ux[q.k], d.uy[q.k], clock, d.step, nullptr, 2, d.step);
  }
  for (int k = 0; k < kDots; ++k)
    if (d.live[k] && !kept[k]) d.live[k] = false, glide::Observe(d.tracks[k], false, 0, 0, clock, 1);
  for (int m = 0; m < n; ++m) {   // new ones: where they are
    if (placed[m]) continue;
    int k = 0;
    while (k < kDots && d.live[k]) ++k;
    if (k == kDots) break;
    d.live[k] = true;
    d.ux[k] = xs[m];
    d.uy[k] = ys[m];
    glide::Observe(d.tracks[k], false, 0, 0, clock, 1);
    glide::Observe(d.tracks[k], true, xs[m], ys[m], clock, d.step, nullptr, 2, d.step);
  }
}

// An empty character in the set (8 zero bytes; not the tile's own) - the tile's cells drawn with it; -1: none.
inline int BlankChar(const uint8_t* set) {
  for (int c = 0; c < 256; ++c) {
    if (c >= 0x0F && c <= 0x1E) continue;
    bool empty = true;
    for (int y = 0; y < 8 && empty; ++y) empty = set[c * 8 + y] == 0;
    if (empty) return c;
  }
  return -1;
}

// The picture made S times finer (each pixel a block) - the CRT takes it as a supersampled picture.
inline void Finer(lr::Frame& out, int S) {
  const int W = int(out.width), H = int(out.height);
  static std::vector<uint32_t> src;
  src.swap(out.pixels);
  out.pixels.resize(size_t(W * S) * size_t(H * S));
  for (int y = 0; y < H; ++y) {
    uint32_t* row = &out.pixels[size_t(y * S) * size_t(W * S)];
    for (int x = 0; x < W; ++x) std::fill(row + x * S, row + x * S + S, src[size_t(y) * W + x]);
    for (int k = 1; k < S; ++k) std::memcpy(row + size_t(k) * W * S, row, size_t(W * S) * 4);
  }
  out.width = unsigned(W * S), out.height = unsigned(H * S), out.scale = unsigned(S);
}

// The dots at `clock`, in every background cell (bg[cell]; 40 x 24 - the tile repeats: cell (x, y) shows its part
// x & 3, y & 3); the screen at screen_x / screen_y in the picture; rgb(py): the dots' colour on picture row py.
template <typename RowRgb>
void DrawDots(lr::Frame& out, const Dots& d, double clock, const bool* bg, int screen_x, int screen_y, RowRgb rgb) {
  constexpr int kCols = 40, kCells = 40 * 24;
  const int S = int(std::max(1u, out.scale)), W = int(out.width), H = int(out.height);
  const float h = float(d.height);
  float dx[kDots], dy[kDots];
  int nd = 0;
  for (int k = 0; k < kDots; ++k) {
    if (!d.live[k] || !d.tracks[k].live) continue;
    float x = 0, y = 0;
    glide::PosAt(d.tracks[k], clock, &x, &y);   // (pixels: 2 a grid cell)
    dx[nd] = x - 32.f * std::floor(x / 32.f);
    dy[nd] = y - 32.f * std::floor(y / 32.f);
    ++nd;
  }
  if (!nd) return;
  for (int cell = 0; cell < kCells; ++cell) {
    if (!bg[cell]) continue;
    const int cx = cell % kCols, cy = cell / kCols, ox = (cx & 3) * 8, oy = (cy & 3) * 8;
    for (int k = 0; k < nd; ++k)
      for (int wy = -32; wy <= 32; wy += 32)
        for (int wx = -32; wx <= 32; wx += 32) {
          const float x0 = std::max(dx[k] + float(wx), float(ox)), x1 = std::min(dx[k] + float(wx) + 2, float(ox + 8));
          const float y0 = std::max(dy[k] + float(wy), float(oy)), y1 = std::min(dy[k] + float(wy) + h, float(oy + 8));
          if (x0 >= x1 || y0 >= y1) continue;
          // (the tile's pixels -> the screen's -> fine ones)
          const float sx = float(screen_x + cx * 8 - ox), sy = float(screen_y + cy * 8 - oy);
          const int fx0 = int(std::lround((sx + x0) * S)), fx1 = int(std::lround((sx + x1) * S));
          const int fy0 = int(std::lround((sy + y0) * S)), fy1 = int(std::lround((sy + y1) * S));
          for (int fy = std::max(fy0, 0); fy < std::min(fy1, H); ++fy) {
            const uint32_t c = rgb(fy / S);
            uint32_t* row = &out.pixels[size_t(fy) * W];
            for (int fx = std::max(fx0, 0); fx < std::min(fx1, W); ++fx) row[fx] = c;
          }
        }
  }
}

}  // namespace vrsmooth
