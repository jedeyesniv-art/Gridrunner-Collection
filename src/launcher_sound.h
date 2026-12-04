// launcher_sound.h - the launcher's sound stings: one when the selection moves, one when a game starts. Files
// <dir>\move.wav and launch.wav for every game (Gridrunner iOS's shot and power-up collect: tools/launcher_sounds.py),
// or a game's own <id>_move.wav / <id>_launch.wav; the play folder's sounds\, else the repo's art\sounds\ (not in
// git: the game's). Missing files are silent.
#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace lsound {

// Returns the number of stings loaded (0: silent).
int Init(const std::filesystem::path& dir, const std::vector<std::string>& ids);
void Shutdown();
void Move(const std::string& id);     // the selection moved to this game
void Launch(const std::string& id);   // this game is starting
void SetVolume(float v);              // 0 (off) .. 1 (as recorded); later stings play at it

}  // namespace lsound
