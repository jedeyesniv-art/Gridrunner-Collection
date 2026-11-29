// gr20_view.h - the enhanced picture for the native Gridrunner VIC-20 (vic20lite running the HES cartridge): the
// ship, bullet, the two zappers, the horizontal laser's head, the droid segments and the falling bombs glide from cell
// to cell instead of jumping (glide.h), drawn at the moment the display shows, at the game's own speed.
//
// The cells come from the game's variables (mwenge's tape disassembly, reference/gridrunner/src/vic20 - the cartridge
// keeps the same RAM layout): oldXPos / oldYPos $08 / $07, the bullet's screen pointer $0C/$0D while $0B != 0,
// yZapperYPos $11 (column 0), xZapperXPos $12 (row 20), the laser head currentYLaserXPos $18 on row
// currentYLaserYPos $13 (while != 0), droids as 3-byte records (screen pointer, direction) at $1000 + 3k for
// k = 1..droidsLeftToKill ($28), bombs as 8 screen pointers at $30 + 2k (hi byte 0: none). Screen $1E00, 22 columns.
#pragma once

#include <cstdint>
#include <vector>

#include "lr_host.h"   // lr::Frame

namespace gr20view {

void Install();                                  // become vic20lite's observer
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
// The picture at `clock` (vic20lite::Clock() frames; the last frame run spans Clock() - 1 .. Clock()).
void Render(lr::Frame& out, double clock);

}  // namespace gr20view
