// gra8_view.h - the enhanced picture for the native Gridrunner Atari 8-bit (atarilite running the original code), as
// gr64_view's for the C64: the game's moving things - ship, bullet, the two zappers, the laser's head, the droids,
// falling pods - glide from cell to cell instead of jumping 8 pixels, drawn at the moment the display shows (any
// refresh rate), at the game's own speed.
//
// How: atarilite's observer (at the main loop's top) reads each thing's cell from the game's variables (mwenge's
// names: previousX/YPosition $81/$82, the bullet $87/$88 while $86 = $FF, the left zapper's row $8B, the bottom one's
// column $8A, the laser's head $90/$8F while $91 = $FF, the droids $0801../$0901.. up to $9B, the falling pods' screen
// pointers $0681../$06C1..) and time-stamps every step. The picture is the screen with those cells given back their
// grid (or space, in the zapper lanes), and each thing's own character from the screen drawn on top at its place in
// its glide.
#pragma once

#include <cstdint>
#include <vector>

#include "lr_host.h"   // lr::Frame

namespace gra8view {

void Install();
void Reset();
void Snapshot(std::vector<uint8_t>& out);
void Restore(const std::vector<uint8_t>& in);
void Reconcile(const std::vector<uint8_t>& old_tracks);
void SetShipSteps(bool steps);
void SetShipFrom(const std::vector<uint8_t>* tracks, double frames_back);
void Render(lr::Frame& out, double clock);

}  // namespace gra8view
