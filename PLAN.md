# Gridrunner Collection - plan

## Where we are (end of 2026-11-28)
- 11 versions play from the launcher (build\gridrunner.exe): 10 emulated (Gridrunner C64 / VIC-20 / Atari 8-bit,
  Matrix C64 / VIC-20 / C16-Plus/4, Voidrunner C16 / C64 / ZX Spectrum) + the first native one, Gridrunner
  (Commodore 64, enhanced): the original 6502 code on our core (m6502 + c64lite), real-C64 speed (lined up with
  VICE), reSID sound. Owner confirmed the Voidrunner ZX controls.
- Commits: 31c793c first version; then the native Gridrunner C64 checkpoint. Local only (no remote).
- NEXT (owner's order of play): the native Gridrunner C64's enhancements - see Phase 2 "Gridrunner C64: next".

## Phase 1: the production line (emulated originals) - done but for the polish list
1. DONE: repo skeleton (CMake + build.bat as C:\Tempest2k, shared pieces copied from there).
2. DONE: cores - vice-libretro (x64sc, xvic, xplus4), libretro-atari800, fuse-libretro (+ our llama_fuse_peek patch);
   tools/build_cores.sh (MinGW, LDFLAGS=-static), tools/get_third_party.sh (pinned commits + patches).
3. DONE: retro8.exe - libretro host for the 8-bit versions: save states, CRT+ / CRT++, Back menu, pad (stick ->
   8-way joystick), per-version options / ports / pad keys (games8.cpp).
4. DONE: launcher - carousel in release order, version sub-menus, Steam entries (Gridrunner Revolution 27810,
   Minotaur Arcade Volume 1 906110), MORE LLAMASOFT.
Polish left: launcher art (real covers), launcher sounds, program icon, add-to-Steam (needs Steam art); run-ahead;
owner pad test of the emulated versions (deadzone, 8-way feel); check the Start button's key (F1 Commodore, F2
Atari) on each; even-loudness gain for retro8 (volume.cpp has none yet).

## Phase 2: native ports ("enhanced", emulation++ - owner 2026-11-28)
Route: the game's own 6502 code on our core inside a minimal machine (CLAUDE.md "Native ports"), our renderer /
sound / controls around it, hooks where we change behaviour. Verify against VICE with retro8 --trace.
(Gridrunner VIC-20 ships as the HES cartridge since 2026-11-28 - owner; a native port would follow mwenge's tape
disassembly, which is the same program at $1000, then carry the cartridge's differences.)
Order: Gridrunner C64 -> Gridrunner VIC-20 (moved up 2026-11-29) -> Matrix C64 -> Voidrunner C16 -> Voidrunner C64 (no published
disassembly: we disassemble it ourselves, the C16 version's structure as the guide).

### Gridrunner C64: done
- m6502 core (passes Klaus Dormann's functional test), c64lite machine, retro8 backend (emu::), the version in the
  launcher, timing lined up with VICE (KERNAL IRQ time charged), reSID sound at VICE's level.

### Gridrunner C64: next
1. FIRST PASS DONE (2026-11-28, owner to test the feel): smooth motion - src/native/gr64_view (setting look = smooth /
   original). Left: owner's verdict on the glide lag (a glide lasts one step, so things show up to a step
   behind the game: ship ~3-4 frames), lasers / bombs / explosions seen in play.
   Enhanced renderer: read the game's state from RAM (ship $0B/$0C, bullet $10/$11, droids $1100 / $1200 / $1300
   arrays, zappers $15 / $16, lasers, pods = screen chars) and draw objects gliding between cells - an interpolated,
   unlocked frame rate; CRT on top. No widescreen (owner 2026-11-29: Zoom fill already does it). Keep the plain
   character picture as an option ("Original look").
2. Proportional stick: hook UpdateShipPosition ($8471: DEC $0D / BEQ - the ship steps every ~129 main-loop passes)
   so deflection sets the step rate; keep the original timing at full push and on the d-pad.
3. Owner test vs the emulated C64 version (sound, speed, feel). Then Matrix C64 (same machine; source in
   reference/matrix).

### Gridrunner VIC-20 (native) - moved up by the owner 2026-11-29 ("the first version")
1. DONE: vic20lite (real ROMs, VIAs, VIC picture, VICE's VIC sound) running the HES cartridge; speed, sound level and
   save states checked against xvic; in the launcher as "VIC-20, enhanced"; stick curve via $08 / $07.
2. Owner test vs the emulated VIC-20 version.
3. DONE (2026-11-29, owner to judge): smooth look - src/native/gr20_view (glide.h shared with the C64's).
   Run-ahead for the native versions (setting run_ahead, default 3 - owner).
   Grid stick (light push = one cell a flick, hard push = fast 8-way): owner to test; then each other version gets
   its PlayerPos (Matrix, Voidrunner ...) so it can use the grid stick too.
4. Release: ship buildomsic20 with retro8.exe.

## Phase 3: reused games
- Super Gridrunner: stripped llamatron.exe (SGR only, remaster + run-ahead kept), sources vendored here.
- Gridrunner++: vendor Frogacuda's source, build with our SDL; credit + link in README and launcher.
- Gridrunner iOS: the touchHLE exe + IPA; its source in the repo (MPL-2.0).

## Later
- Hunt more images (other releases / platforms). Real cover scans for the launcher.
- Play-test folder in C:\JohnGames; Steam Deck test; public repo + release when the owner says.
- Licence for the repo (reSID / VICE / Fuse are GPL: retro8.exe is GPL; decide the rest with the owner).

## Parked
- Voidrunner (MSX) (2026-11-28, owner parked it: cost, and the MSX version isn't rated): blueMSX core on the free
  C-BIOS; the owner's disk (Voidrunner_MSX_EN.zip, BLOAD "voidru.bin",R) made a loader cartridge with
  tools/msx_bin_to_rom.py -> voidrunner-msx.rom. Boots, plays, game over -> menu; fire = button 1 (RetroPad A);
  menu keys "20" typed when SCRMOD ($FCAF) = 2, 50 frames apart. Open: 50 vs 60 Hz - res/msx/Machines/
  "MSX - C-BIOS PAL" (TMS9929A) didn't take effect (both runs 59.92 fps); the UK release was PAL.
