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
