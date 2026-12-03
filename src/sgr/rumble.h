// Rumble (owner 2026-11-07, Llamasoft on the Atari): losing a life - a long, heavy pulse. Super Gridrunner only.
// From the game's state every frame. Pad 1. Setting rumble (1).
#pragma once

#include <SDL3/SDL.h>

#include <string>

namespace rumble {

void Start(const std::string& game_id);  // a game starts (its id; others: nothing)
void Frame(int game_state, SDL_Gamepad* pad);  // after each frame the real machine ran: grid::GameState

}  // namespace rumble
