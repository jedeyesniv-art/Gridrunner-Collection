// Rumble (rumble.h) - from Llamasoft on the Atari (C:\LlamatronRecomp src/rumble.cpp), Super Gridrunner's part only:
// a long, heavy pulse when a life is lost - the game's state ($4B632) turning from play (1) to the ship-lost screen
// (4), read after every frame. Not for attract demos (nobody at the pad for 15 s). Setting rumble (1).
#include "rumble.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

#include "log.h"
#include "settings.h"

namespace rumble {
namespace {

constexpr uint32_t kState = 0x4B632;

bool g_on = false;
int g_prev = -1;
int g_frames = 0;
int g_touched = -100000;  // the frame the pad was last used

struct Pulse {
  float low, high;
  int frames;
};
std::vector<Pulse> g_pulses;
uint16_t g_sent_low = 0, g_sent_high = 0;
int g_sent_at = -1000;

bool PadUsed(SDL_Gamepad* pad) {
  if (!pad) return false;
  for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT; ++b)
    if (SDL_GetGamepadButton(pad, SDL_GamepadButton(b))) return true;
  for (int a = 0; a < SDL_GAMEPAD_AXIS_COUNT; ++a)
    if (std::abs(SDL_GetGamepadAxis(pad, SDL_GamepadAxis(a))) > 10000) return true;
  return false;
}

}  // namespace

void Start(const std::string& game_id) {
  g_on = game_id == "gridrunner";
  g_prev = -1;
  g_frames = 0;
  g_touched = -100000;
  g_pulses.clear();
}

void Frame(const st::Machine& m, SDL_Gamepad* pad) {
  if (!g_on) return;
  ++g_frames;
  if (PadUsed(pad)) g_touched = g_frames;
  const bool idle = g_frames - g_touched > 750;  // nobody at the pad for 15 s: an attract demo
  const bool settled = g_frames >= 100;  // (the program unpacks itself first: packed data sits there before)
  const uint8_t* p = m.Ram() + kState;
  const int v = p[0] << 8 | p[1], was = g_prev;
  g_prev = v;
  if (was == 1 && v == 4 && settled) {
    LOG("rumble: life lost at frame %d%s", g_frames, idle ? " (idle)" : "");
    if (!idle) g_pulses.push_back({0.82f, 0.45f, 28});
  }
  float low = 0, high = 0;
  for (Pulse& q : g_pulses) low = std::max(low, q.low), high = std::max(high, q.high), --q.frames;
  g_pulses.erase(std::remove_if(g_pulses.begin(), g_pulses.end(), [](const Pulse& q) { return q.frames <= 0; }),
                 g_pulses.end());
  if (!pad || settings::Num("rumble", 1) == 0) return;
  const uint16_t ul = uint16_t(std::clamp(low, 0.0f, 1.0f) * 65535), uh = uint16_t(std::clamp(high, 0.0f, 1.0f) * 65535);
  if (ul != g_sent_low || uh != g_sent_high || ((ul || uh) && g_frames - g_sent_at >= 5)) {
    SDL_RumbleGamepad(pad, ul, uh, ul || uh ? 150 : 0);
    g_sent_low = ul, g_sent_high = uh, g_sent_at = g_frames;
  }
}

}  // namespace rumble
