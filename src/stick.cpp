// stick.cpp - see stick.h.
#include "stick.h"

#include <algorithm>
#include <cmath>

namespace stick {

void Speeds(float x, float y, const Curve& c, float* sx, float* sy) {
  *sx = *sy = 0;
  const float m = std::hypot(x, y);
  if (m <= c.deadzone || m <= 0) return;
  const float t = std::clamp((m - c.deadzone) / std::max(0.01f, c.outer - c.deadzone), 0.f, 1.f);
  const float s = std::pow(t, std::max(0.1f, c.power));
  // the direction, square-mapped: the larger axis is 1, so a full push along an axis or a diagonal is full speed on
  // every axis that moves
  float ux = x / m, uy = y / m;
  const float big = std::max(std::fabs(ux), std::fabs(uy));
  ux /= big;
  uy /= big;
  *sx = s * ux;
  *sy = s * uy;
}

namespace {
constexpr float kPi = 3.14159265f;
float AngleOf(int dx, int dy) { return std::atan2(float(dy), float(dx)); }
float AngleDist(float a, float b) {
  float d = std::fabs(a - b);
  while (d > 2 * kPi) d -= 2 * kPi;
  return std::min(d, 2 * kPi - d);
}
// The 8-way direction of angle a: diagonals `diag` (radians) each side of 45 degrees; `keep` (dx, dy) stays while
// within its sector plus `hyst`.
void Quantise(float a, float diag, float hyst, int* dx, int* dy) {
  const int kx = *dx, ky = *dy;
  auto half = [&](int x, int y) { return (x != 0 && y != 0) ? diag : kPi / 4 - diag; };
  if ((kx || ky) && AngleDist(a, AngleOf(kx, ky)) <= half(kx, ky) + hyst) return;
  static const int dirs[8][2] = {{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}};
  int best = 0;
  float bd = 1e9f;
  for (int k = 0; k < 8; ++k) {
    const float d = AngleDist(a, AngleOf(dirs[k][0], dirs[k][1])) - half(dirs[k][0], dirs[k][1]);
    if (d < bd) bd = d, best = k;
  }
  *dx = dirs[best][0];
  *dy = dirs[best][1];
}
}  // namespace

void GridStick::Step(int dx, int dy, int pos_x, int pos_y) {
  sx_ = dx;
  sy_ = dy;
  from_x_ = pos_x;
  from_y_ = pos_y;
  left_ = 1;   // (set to the cap by Update)
}

void GridStick::Update(const Config& c, float x, float y, int pad_dx, int pad_dy, int pos_x, int pos_y, int* dx,
                       int* dy) {
  // the step under way: done when the player has moved (or it ran out of time - blocked)
  if (left_ > 0 && (pos_x != from_x_ || pos_y != from_y_)) left_ = 0;
  const float m = std::hypot(x, y);
  const Zone zone = m < c.deadzone ? kRest : m < c.fast ? kLight : kHard;
  if (zone != kRest) {
    Quantise(std::atan2(y, x), zone == kHard ? kPi / 8 : 15.f * kPi / 180, 8.f * kPi / 180, &qx_, &qy_);
  }
  bool start = false;
  if (zone != kRest && zone_ == kRest && rest_frames_ >= 2) {   // a push from rest: a step at once
    start = true;
    repeat_ = c.repeat_delay;
  } else if (zone == kLight) {
    if (zone_ != kLight) repeat_ = c.repeat_delay;   // (down from a hard push: wait - letting go passes through here)
    else if (--repeat_ <= 0 && left_ == 0) {
      start = true;
      const float t = std::clamp((m - c.deadzone) / std::max(0.01f, c.fast - c.deadzone), 0.f, 1.f);
      const float s = std::pow(t, std::max(0.1f, c.power));
      repeat_ = int(std::lround(c.slow + (c.quick - c.slow) * s));
    }
  }
  rest_frames_ = zone == kRest ? std::min(rest_frames_ + 1, 99) : 0;
  zone_ = zone;
  // the d-pad: a press is a step (and held, full speed)
  const bool pad = pad_dx || pad_dy;
  if (pad && (pad_dx != pad_x_ || pad_dy != pad_y_)) Step(pad_dx, pad_dy, pos_x, pos_y), left_ = c.cap;
  pad_x_ = pad_dx;
  pad_y_ = pad_dy;
  if (start && !pad) Step(qx_, qy_, pos_x, pos_y), left_ = c.cap;
  *dx = *dy = 0;
  if (pad) {
    *dx = pad_dx;
    *dy = pad_dy;
  } else if (zone == kHard) {
    *dx = qx_;
    *dy = qy_;
  } else if (left_ > 0) {
    *dx = sx_;
    *dy = sy_;
  }
  if (left_ > 0) --left_;
}

int Pulse::Held(float speed, int len, int cap) {
  const float s = std::min(1.f, std::fabs(speed));
  len = std::max(1, len);
  cap = std::max(len, cap);
  if (s <= 0.f) {   // at rest: a pulse under way still runs (a short nudge is a whole step - cut short, it could end
                    // between two of the game's joystick reads), and the next push starts one at once
    budget_ = float(len);
    if (left_ > 0) {
      --left_;
      return dir_;
    }
    return 0;
  }
  const int dir = speed < 0 ? -1 : 1;
  if (dir != dir_ && left_ > 0) left_ = 0;   // reversed: the pulse ends, the new direction starts below
  budget_ = std::min(budget_ + s, float(2 * len));
  if (left_ > 0) {
    --left_;
    budget_ -= 1;
    return dir_;
  }
  if (budget_ >= float(len)) {
    left_ = cap - 1;
    budget_ -= 1;
    dir_ = dir;
    return dir_;
  }
  return 0;
}

}  // namespace stick
