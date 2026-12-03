// Gridrunner's remaster capture (remaster.h): hooks on its draw routines, installed once play starts.
#pragma once

#include "amiga.h"
#include "machine.h"

namespace remaster_grid {

void Start();                 // a new run of the game
template <class M>  // st::Machine or amiga::Machine
void Update(M* m);  // every frame, before RunFrame

}  // namespace remaster_grid
