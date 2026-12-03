// vr16_view.h - the enhanced picture (and direct control) for the native Voidrunner C16 (c16lite running the 1987
// original = mwenge's disassembly, reference/voidrunner): vr64_view's port - the C64 version is a conversion of this
// one, the same structure and variables at other addresses. Read at the top of the main loop ($3310):
// ships - 4 cells of the formation - column $3558 + k, row $355C + k, state $3560 + k (negative: gone; character
// $E0 + state, colour $382E + k: the lead $75 green, the rest $42 red), stepped every 96 passes ($373B / $373C) by
// the joystick read at $3751 (LDA $2F81), turned per ship by $372F + k; shots column $388A + k ($FF: none), row
// $388E + k, stepped every 32 passes; enemies column $13A2 + k (negative: none), row $13C2 + k, k = 0..31, every 48
// passes. Under a moving thing the game's background: character $3411[row & 3] + (column & 3), colour $08. The laser
// ($2096, every $C0 passes): entry $2086 (0..47) of the raster table $2C65 (4 lines an entry) in colour
// $2088[entry & 7], the entry's own value kept in $2094 ($FF: none); its zap at $2087 flashes ($2093 7..1, colour
// count x 16 + $2088[count & 7]; the entry's own value in $2095) and kills a ship on row entry / 2. Screen: codes
// $0C00, colours $0800, 40 x 24 (status row 24).
#pragma once

#include <cstdint>
#include <vector>

#include "lr_host.h"   // lr::Frame

namespace vr16view {

void Install();                                  // become c16lite's observer (at the main loop)
void Reset();
void Snapshot(std::vector<uint8_t>& out);
void Restore(const std::vector<uint8_t>& in);
void Reconcile(const std::vector<uint8_t>& old_tracks);
void SetShipFrom(const std::vector<uint8_t>* tracks, double frames_back);
void Render(lr::Frame& out, double clock);
// Direct ship control (as vr64view::SetPilot; the mover's step every 96 passes here).
void SetPilot(bool on, float vx, float vy);
// The stick read for the picture about to be drawn (shares as SetPilot) and how far past the moment drawn to show
// the lead ship (frames: 1 - frame rate / refresh rate - the refreshes between two frames): past the last pass of
// the game the ship is predicted as that stick steers it - every picture answers the stick, not only those a frame
// ran for. on = false: as before (velocity at the last pass).
void SetLive(bool on, float vx, float vy, double lead);
// The picture `scale` times finer (as vr64view::SetFine) - 1: the machine's.
void SetFine(int scale);

}  // namespace vr16view
