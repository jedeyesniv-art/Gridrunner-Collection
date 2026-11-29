// gr64_view.h - the enhanced picture for the native Gridrunner C64 (c64lite running the original code): the game's
// moving things - ship, bullet, the two zappers, the laser's head, the droid segments, falling bombs - glide from
// cell to cell instead of jumping 8 pixels, drawn at the moment the display shows (any refresh rate), at the game's
// own speed.
//
// How: c64lite's observer (after every slice of CPU time) reads each thing's cell from the game's variables (the
// disassembly's names: previousX/YPosition $0B/$0C, currentBulletX/Y $10/$11, leftZapperY $15, bottomZapperX $16,
// leftLaserX/Y $1B/$1A, the droid arrays $1100/$1200 (1..$24), the falling-bomb screen pointers $1000/$1020 (1..$18))
// and time-stamps every step. The picture is the text screen with those cells given back their grid (or space, in
// the zapper lanes), and each thing's own character from the screen drawn on top at its place in its glide. A glide
// lasts as long as that thing's last steps took (steady movement = steady speed); anything that jumps more than a
// cell (wrapping, a new life) is placed at once.
#pragma once

#include <cstdint>
#include <vector>

#include "lr_host.h"   // lr::Frame

namespace gr64view {

void Install();                                  // become c64lite's observer
void Reset();                                    // forget the tracks (a restart, a loaded state)
// Run-ahead: the tracks as they are, and back (the frames run ahead add their steps; the real ones mustn't keep them).
void Snapshot(std::vector<uint8_t>& out);
void Restore(const std::vector<uint8_t>& in);
// Run-ahead: a new prediction's tracks are in place - ease from the last one's (glide::Correct).
void Reconcile(const std::vector<uint8_t>& old_tracks);
// The ship in steps (drawn in its cell, as the original - every other thing still glides) or smooth.
void SetShipSteps(bool steps);
// Run-ahead: the ship from other tracks (a shallower prediction's - fewer wrong guesses for the thing the player steers)
// at `frames_back` before the drawn moment; nullptr: from the drawn ones.
void SetShipFrom(const std::vector<uint8_t>* tracks, double frames_back);
// The picture at `clock` (c64lite::Clock() frames; the last frame run spans Clock() - 1 .. Clock()).
void Render(lr::Frame& out, double clock);

}  // namespace gr64view
