// Rumble (owner 2026-11-07, Llamasoft on the Atari): losing a life - a long, heavy pulse. Super Gridrunner only.
// Read from the game's RAM every frame. Pad 1. Setting rumble (1).
#pragma once

#include <SDL3/SDL.h>

#include <string>

#include "machine.h"

namespace rumble {

void Start(const std::string& game_id);  // a game starts (its id; others: nothing)
void Frame(const st::Machine& m, SDL_Gamepad* pad);  // after each frame the real machine ran

}  // namespace rumble
