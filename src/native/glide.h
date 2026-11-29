// glide.h - the smooth look's motion, shared by the native games' enhanced renderers (gr64_view, gr20_view): a
// thing's cell is sampled from the game's variables after every slice of CPU time (time-stamped with the machine's
// fractional frame clock); each step to a neighbouring cell becomes a glide from wherever the thing shows now to the
// new cell, lasting as long as that thing's steps have lately taken (steady movement = steady speed); a jump of more
// than a cell (wrapping, a new life) is placed at once. Positions are in pixels of 8 x 8 cells.
#pragma once
#include <algorithm>
#include <cstdlib>

namespace glide {

// A glide: from (sx, sy) at t0 to (ex, ey) over dur frames.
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

// Where the track shows at `clock`.
inline void PosAt(const Track& t, double clock, float* x, float* y) {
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

inline void AddSeg(Track& t, const Seg& s) {
  if (t.n == 4) {
    for (int k = 0; k < 3; ++k) t.seg[k] = t.seg[k + 1];
    t.n = 3;
  }
  t.seg[t.n++] = s;
}

// The thing's cell at `clock` (live false: not in play); first_step: frames a step takes until measured.
inline void Observe(Track& t, bool live, int x, int y, double clock, double first_step) {
  if (!live) { t.live = false; return; }
  if (!t.live) {   // new in play: placed where it is
    t = Track{};
    t.live = true;
    t.cx = x;
    t.cy = y;
    t.step = first_step;
    return;
  }
  if (x == t.cx && y == t.cy) return;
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

}  // namespace glide
