// vr64_view.h - the enhanced picture for the native Voidrunner C64 (c64lite running the 1987 Mastertronic tape): the
// player's ships, their shots and the enemies glide from cell to cell (glide.h) instead of jumping, drawn at the moment
// the display shows - the game is all character cells (no sprites), stepped by its free-running main loop.
//
// From our disassembly of a RAM dump (tools/dis6502.py; no published one), read at the top of the main loop ($6350):
// ships - 4 cells of the formation - column $659C + k, row $65A0 + k, state $65A4 + k (negative: gone), stepped every
// 64 passes; shots column $68CB + k ($FF: none), row $68CF + k, k = 0..3, stepped every 24 passes; enemies column
// $4396 + k (negative: none), row $43B6 + k, k = 0..31, stepped in a batch every 48 passes (each with its own timer).
// A slot is drawn only while its cell shows something (stale slots keep old coordinates). Under a moving thing the
// game's own background shows: the star pattern, character $6450[row & 3] + (column & 3) in colour 8 (its erase
// routine at $640F draws exactly that). The screen: 40 x 24 cells at $0400.
#pragma once

#include <cstdint>
#include <vector>

#include "lr_host.h"   // lr::Frame

namespace vr64view {

void Install();                                  // become c64lite's observer (at the main loop)
void Reset();                                    // forget the tracks (a restart, a loaded state)
void Snapshot(std::vector<uint8_t>& out);        // run-ahead: the tracks as they are ...
void Restore(const std::vector<uint8_t>& in);    // ... and back
void Reconcile(const std::vector<uint8_t>& old_tracks);   // a new prediction: ease from the last one's
void SetShipFrom(const std::vector<uint8_t>* tracks, double frames_back);   // the ships from other tracks
void Render(lr::Frame& out, double clock);       // the picture at `clock` (c64lite::Clock() frames)

// Direct ship control (setting ship_control = direct): we steer the formation and the game follows. The ship mover
// ($677E: every 64 passes the whole formation steps a cell by the joystick latched in $5FBA, lead slot 0 kept on the
// screen, mirrored ships by $6770) gets its joystick from us (LDA $5FBA at $6792 patched to LDA #imm) and runs when we
// say ($677C = 1). We keep the lead's position in fractions of a cell, moved each pass by the stick's speed / 64
// cells (full push = the original's 1 cell / 64 passes, so the game's top speed and its pace are unchanged); when the
// position rounds to another cell the game takes that one step on that pass. Its cell is always the drawn ship's
// nearest (hits are the game's, as ever); the smooth look draws the ships at our position. Idle, the game's own
// count runs (its no-move redraw every 64 passes) with no direction. on = false: the patch taken out, the original.
// vx, vy: -1..1 (the stick's speed on each axis); once a frame, before it runs (held through run-ahead's frames).
void SetPilot(bool on, float vx, float vy);
// The stick read for the picture about to be drawn, and the lead (as vr16view::SetLive).
void SetLive(bool on, float vx, float vy, double lead);
// The picture `scale` times finer (the dots and everything moving at fractions of a pixel; the CRT takes it as a
// supersampled picture) - 1: the machine's.
void SetFine(int scale);
// Tests: each picture's enemies as drawn, "clock,slot,type,x,y,cx,cy,timer" (x, y in pixels; nullptr: off).
void SetEnemyLog(const char* path);

}  // namespace vr64view
