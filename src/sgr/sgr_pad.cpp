// sgr_pad.cpp - see sgr_pad.h.
#include "sgr_pad.h"

#include <algorithm>

#include "../controls.h"

namespace sgrpad {
namespace {

// controls:: buttons (a b x y lb rb lt rt start ls rs) as SDL buttons; the triggers are axes (kTrigger).
constexpr int kTrigger = 100;
const int kSdl[controls::kButtonCount] = {
    SDL_GAMEPAD_BUTTON_SOUTH,         SDL_GAMEPAD_BUTTON_EAST,         SDL_GAMEPAD_BUTTON_WEST,
    SDL_GAMEPAD_BUTTON_NORTH,         SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,
    kTrigger + SDL_GAMEPAD_AXIS_LEFT_TRIGGER, kTrigger + SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, SDL_GAMEPAD_BUTTON_START,
    SDL_GAMEPAD_BUTTON_LEFT_STICK,    SDL_GAMEPAD_BUTTON_RIGHT_STICK,
};
enum Fn { kNone, kFire, kNose, kShotUp, kShotDown, kMartyr, kQuit, kPause, kFnCount };
// Each function's own button (what a button bound to it from elsewhere acts as): controls:: index.
const int kOwn[kFnCount] = {-1, 0 /* A */, 6 /* LT */, 5 /* RB */, 4 /* LB */, 3 /* Y */, 1 /* B */, 8 /* Start */};
// The defaults, per controls:: button.
const int kDefaults[controls::kButtonCount] = {kFire, kQuit, kNose, kMartyr, kShotDown, kShotUp, kNose, kFire, kPause,
                                               kNone, kNone};

int IndexOf(int sdl) {
  for (int b = 0; b < controls::kButtonCount; ++b)
    if (kSdl[b] == sdl) return b;
  return -1;
}
// The logical button of controls:: button b (-1: none).
int LogicalIndex(int b) {
  const int f = controls::FnOf(b);
  if (f <= kNone || f >= kFnCount) return -1;
  return kDefaults[b] == f ? b : kOwn[f];
}
// Logical buttons held (bit per controls:: index).
uint32_t LogicalHeld(SDL_Gamepad* pad, bool skip_own_triggers) {
  const uint32_t held = controls::Held(pad);
  uint32_t out = 0;
  for (int b = 0; b < controls::kButtonCount; ++b) {
    if (!(held >> b & 1)) continue;
    const int l = LogicalIndex(b);
    if (l < 0) continue;
    if (skip_own_triggers && l == b && kSdl[b] >= kTrigger) continue;   // (read as the analog trigger)
    out |= 1u << l;
  }
  return out;
}

}  // namespace

void Setup() {
  controls::Setup({{"fire", "Fire / click"},
                   {"nosecone", "Nosecone back (hold)"},
                   {"shot_up", "Nosecone shot up"},
                   {"shot_down", "Nosecone shot down"},
                   {"martyr", "Voluntary martyrdom"},
                   {"quit", "Quit (paused) / delete"},
                   {"pause", "Pause"}},
                  kDefaults);
}

bool Button(SDL_Gamepad* pad, SDL_GamepadButton b) {
  if (!pad) return false;
  const int i = IndexOf(b);
  if (i < 0) return SDL_GetGamepadButton(pad, b);   // d-pad, Back, Guide: fixed
  return (LogicalHeld(pad, false) >> i & 1) != 0;
}

float Axis(SDL_Gamepad* pad, SDL_GamepadAxis a) {
  if (!pad) return 0.f;
  const float raw = std::clamp(SDL_GetGamepadAxis(pad, a) / 32767.f, -1.f, 1.f);
  const int i = IndexOf(kTrigger + a);
  if (i < 0) return raw;   // the sticks
  float v = LogicalIndex(i) == i ? std::max(0.f, raw) : 0.f;   // on its own function: the analog squeeze
  if (LogicalHeld(pad, true) >> i & 1) v = 1.f;                // another button acting as this trigger
  return v;
}

int Logical(int sdl_button) {
  const int i = IndexOf(sdl_button);
  if (i < 0) return sdl_button;
  const int l = LogicalIndex(i);
  return l < 0 || kSdl[l] >= kTrigger ? -1 : kSdl[l];
}

}  // namespace sgrpad
