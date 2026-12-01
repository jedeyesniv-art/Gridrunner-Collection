// sgr_pad.h - Super Gridrunner's pad through the collection's button bindings (controls.h; the Back menu's
// CONTROLS > Buttons). The game code (gridrunner.cpp) reads "logical" buttons - the pad as Llamasoft on the Atari
// laid it out: A / RT fire, LT / X the nosecone, RB / LB the nosecone shot up / down, Y martyrdom, B quit / delete,
// Start pause. A button bound to its own function reads as itself; one bound elsewhere reads as that function's own
// button (RB put on FIRE reads as A); an unbound one reads as nothing. The d-pad, sticks, Back and Guide are fixed.
// (Llamasoft on the Atari's remap.cpp did the same with its own panel.)
#pragma once

#include <SDL3/SDL.h>

namespace sgrpad {

// The functions and their default buttons (controls::Setup). Call once, before the menu is built.
void Setup();

// The logical state of pad (null: nothing held): a button (SDL_GamepadButton), a trigger 0..1.
bool Button(SDL_Gamepad* pad, SDL_GamepadButton b);
float Axis(SDL_Gamepad* pad, SDL_GamepadAxis a);

// A physical button event's logical button: the button itself (fixed ones and those on their own function), the
// function's own button, or -1 (unbound: drop the event).
int Logical(int sdl_button);

}  // namespace sgrpad
