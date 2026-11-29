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

// Grid games (the player's cell is known: games8::PlayerPos): two ways of moving on one stick, by how far it's pushed.
//  - light push (dead zone .. fast): PRECISE - a flick from the centre is exactly one cell: the direction is held until
//    the game has moved the player, then let go. Kept there, steps repeat after a pause, slow (faster the further
//    out: interval by (push share)^curve). Directions: 8, the diagonals narrow (15 deg each side) so an off-axis flick
//    stays straight; the direction chosen sticks (8 deg) while the stick wavers.
//  - hard push (past `fast`): FAST - the 8 directions (equal sectors) held: the game's top speed. Let go and it stops
//    at once; on the way back through the light zone, or bouncing past the centre, no step starts (a step from the
//    light zone needs the stick to have rested a moment, or the repeat pause).
// Any push from rest (light or hard) or d-pad press is at least one cell (held until the game moves, up to `cap`
// frames: a quick flick can't fall between the game's joystick reads); a held d-pad is full speed.
// Plain data: copied whole for run-ahead (the copy steers its ahead frames the same way).
class GridStick {
 public:
  struct Config {
    float deadzone = 0.24f, fast = 0.8f, power = 3.0f;
    int cap = 8;              // frames a step may take before giving up (blocked)
    int repeat_delay = 15;    // frames before a held light push repeats
    int slow = 16, quick = 5; // repeat interval (frames) at the light zone's inner / outer edge
  };
  // Once a frame: the stick, the d-pad (-1 / 0 / 1 each axis), the player's cell; out: the directions to hold.
  void Update(const Config& c, float x, float y, int pad_dx, int pad_dy, int pos_x, int pos_y, int* dx, int* dy);
  void Reset() { *this = GridStick{}; }
 private:
  enum Zone { kRest, kLight, kHard };
  void Step(int dx, int dy, int pos_x, int pos_y);
  Zone zone_ = kRest;
  int rest_frames_ = 99;
  int qx_ = 0, qy_ = 0;         // the stick's direction (quantised)
  int repeat_ = 0;
  // the step under way: held until the player's cell changes
  int sx_ = 0, sy_ = 0, from_x_ = -1, from_y_ = -1, left_ = 0;
  int pad_x_ = 0, pad_y_ = 0;   // last frame's d-pad
};

}  // namespace stick
