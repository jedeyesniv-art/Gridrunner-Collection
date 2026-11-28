// stick.h - the analog stick for games whose controls are a digital joystick (every 8-bit version here): a response
// curve, then speed as timing. A game only knows "direction held or not", so a slow speed holds the direction in short
// pulses - one pulse is about one of the game's own movement steps - for that share of the time. A light push moves
// slowly, a nudge moves one step, a full push holds the direction (the game's own top speed, unchanged).
//
//   push -> speed: a round dead zone, then (push beyond it)^curve, full at `outer` - small pushes are gentle.
//   two axes, each pulsed on its own: a shallow angle moves mostly along one axis with the odd step along the other
//   (the stick's real direction, not just 8); square-mapped so a full diagonal still holds both.
#pragma once

namespace stick {

struct Curve {
  float deadzone = 0.24f;   // no movement inside this radius (owner's value)
  float outer = 0.92f;      // full speed from here out
  float power = 3.0f;       // response: 1 = linear, higher = gentler near the centre (owner: 3; up to 5)
};

// The push as speeds per axis, -1..1 (sign = direction).
void Speeds(float x, float y, const Curve& c, float* sx, float* sy);

// One axis's pulse train: Held(speed, len, cap) once a frame -> the direction held this frame (-1, 0, +1). The axis is
// held for a |speed| share of the frames: budget comes in at |speed| a frame and goes out at 1 a held frame; a pulse
// starts with `len` frames of budget and runs up to `cap` frames (Moved() ends it early). A push from rest starts one
// at once, and a started pulse finishes even if the stick is let go (a nudge = a step). Full push: held throughout.
class Pulse {
 public:
  int Held(float speed, int len, int cap);
  // The game has moved along this axis (its position in memory changed): the pulse has done its step - let go, so
  // one pulse is exactly one step. (Games without a known position: pulses just run their length.)
  void Moved() { left_ = 0; }
  bool Active() const { return left_ > 0; }
  void Reset() { budget_ = 0; left_ = 0; dir_ = 0; }
 private:
  float budget_ = 0;
  int left_ = 0;
  int dir_ = 0;   // the pulse's direction
};

}  // namespace stick
