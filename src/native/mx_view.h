// mx_view.h - the enhanced picture for the native Matrix versions, VIC-20 (vic20lite) and C64 (c64lite) - the same
// program on two screens (22 x 23 / 40 x 25; per-machine Config in mx_view.cpp) and the same variables - and C16
// (c16lite as a Plus/4: Aaron Liddiment's conversion, the same routines with its own variables - Config::a). The ship,
// its bullet, the two zappers, the horizontal laser's head, the droid squads, the cameloids and the falling bombs glide
// instead of jumping (glide.h), drawn at the moment the display shows, at the game's own speed. Same interface as
// gr20_view (retro8 picks the renderer by version; Install is per machine, the rest shared).
//
// Matrix draws some movement in HALF cells itself, with pairs of half characters: the ship's sideways step
// (SHIP_LEFT / SHIP_RIGHT $0B / $0C across two cells), the zappers ($3A / $3B, $3C / $3D) and the cameloids
// ($5F / $60, $62 / $63); its bullet alternates BULLET_UP $09 (high in its cell) and BULLET_DOWN $08 (low in the cell
// above). The bullet and the zappers are tracked in half cells (glide::Track in half-cell units, drawn at 4 px a
// unit); the half characters are hidden and the whole one drawn where the glide is.
//
// The cells come from the game's variables (mwenge's disassembly, reference/matrix/src/vic20/matrix.asm): the ship
// previousShipX/YPosition $0A / $0B; the bullet bulletType $10 (0: none; bit 1: drawn high in its cell; $10-$30:
// deflected - left as drawn), bulletX/YPosition $11 / $12; bottomZapperXPos $14 (row 22) and leftZapperYPos $15
// (column 0) with zapperSwitch $17 (1: halfway to the next cell); the laser's head oldLeftLazerXPos $1A on row
// oldLeftZapperYPos $1C while currentLaserInterval $18 == 0 and it hasn't reached oldBottomZapperXPos $1B; droid
// segments droidSquadsX/YPosArray $1900 / $1980 + k, cameloids cameloidsCurrentX/YPosArray $1A80 / $1B00 + k (direction
// in cameloidsColorArray $1B80 bit 6), k = 1 .. currentDroidsLeft $28 / currentCameloidsLeft $31; bombs as screen
// pointers previousLasersLo/HiPtrArray $1300 / $1320 + k (k = 1..$20, hi 0: none). VIC-20: screen $1000, 22 columns,
// the grid columns 1..20; C64: screen $0400, 40 columns, grid columns 1..38. Rows 3..21 on both, bottom zapper row 22.
#pragma once

#include <cstdint>
#include <vector>

#include "lr_host.h"   // lr::Frame

namespace mx20view {
void Install();                                  // become vic20lite's observer (at the main loop)
}
namespace mx64view {
void Install();                                  // become c64lite's observer (at the main loop)
}
namespace mx16view {
void Install();                                  // become c16lite's observer (the C16 conversion's main loop)
}

namespace mxview {
void Reset();                                    // forget the tracks (a restart, a loaded state)
void Snapshot(std::vector<uint8_t>& out);        // run-ahead: the tracks as they are ...
void Restore(const std::vector<uint8_t>& in);    // ... and back
void Reconcile(const std::vector<uint8_t>& old_tracks);   // a new prediction: ease from the last one's
void SetShipSteps(bool steps);                   // the ship in steps (as the original: sideways in half cells) or smooth
void SetShipFrom(const std::vector<uint8_t>* tracks, double frames_back);   // as gr20view
void Render(lr::Frame& out, double clock);       // the picture at `clock` (vic20lite::Clock() frames)
// The picture's scale: Matrix C16's picture `scale` times finer, its scrolling grid solid at 1/scale pixels (1: the
// grid's steps as the game draws them - headless tests). Other versions ignore it.
void SetFine(int scale);

}  // namespace mxview
