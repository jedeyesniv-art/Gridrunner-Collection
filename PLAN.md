# Gridrunner Collection - plan

## Phase 1: the production line (emulated originals)
1. Repo skeleton: CMake + build.bat as in C:\Tempest2k; copy the shared pieces (menu, pixfont, crt, controls, pads,
   settings, volume, runlog, lr_host, launcher). Fetch script for SDL.
2. DONE 2026-11-28: Cores: vice-libretro (x64sc, xvic, xplus4) and libretro-atari800, built with MinGW (Strawberry), patches in
   third_party/patches. Check what each needs: VIC-20 / C16 / Atari ROMs (Atari800 has its Altirra OS built in;
   VICE carries its own ROMs).
3. DONE 2026-11-28 (boot, play, save/load states, CRT+, Back menu): retro8.exe: one libretro host for the 8-bit games - save states, run-ahead, CRT, pad mapping (stick -> joystick),
   the shared Back menu. Boot all 7 images; screenshot each in play.
4. DONE 2026-11-28 (8-bit games, Steam entries, MORE list; art, sounds, icon, add-to-Steam still to do).
   Launcher: carousel + version sub-menu; external entries (SGR, GR++, iOS, Steam 906110, Gridrunner Revolution).

Phase 1 left: launcher art (real covers), sounds, icon, add-to-Steam; run-ahead; owner pad test (stick -> 8-way joystick, deadzone); audio check; Atari 8-bit START key
(F2) / Commodore F1 on the Start button: not yet checked; launcher.

## Phase 2: native ports ("enhanced")
1. reference/: mwenge's gridrunner, matrix, voidrunner. Build them with 64tass; compare with our images (is Matrix
   `[a3]` the same as the source build?).
2. Port each game's logic to C++ (original addresses in comments), stepped at its original rate, rendered natively:
   interpolated unlocked frame rate, proportional stick, widescreen, CRT. Lockstep-compare against the emulated
   version (RAM diffs) as in the T2K / T3K work.
3. Order: Gridrunner C64 -> Matrix C64 -> Voidrunner C16 -> Gridrunner VIC-20.

## Phase 3: reused games
- Super Gridrunner: stripped llamatron.exe (SGR only, remaster + run-ahead kept), sources vendored here.
- Gridrunner++: vendor Frogacuda's source, build with our SDL; credit + link in README and launcher.
- Gridrunner iOS: the touchHLE exe + IPA; its source in the repo (MPL-2.0).
- Steam: Gridrunner Revolution (app id to confirm), Minotaur Arcade Volume 1 (906110).

## Later
- Hunt more images (other releases / platforms). Real cover scans for the launcher.
- Play-test folder in C:\JohnGames; Steam Deck test; public repo + release when the owner says.

## Open questions
- Gridrunner Revolution's Steam app id (look it up when building the launcher entry).
