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
   Grid stick (light push = one cell a flick, hard push = fast 8-way): owner approved; on every Gridrunner and
   Matrix version (Voidrunner keeps its own feel - owner).
4. Release: ship build/roms/vic20 and build/roms/c64 (the machines' ROMs) with retro8.exe.
5. DONE 2026-11-29 (owner: "in a very good place now - the template"): emulated version's crop follows the cart's moved
   screen + PAL cart patch; laser slowdown removed (free routine); ship in steps; ship run-ahead 1 (rest 3); pass
   clock (pace even). Droids gliding ahead was tried and dropped (they seemed to dodge shots).

### Voidrunner C64 (native) - first pass 2026-11-29 (owner: smooth + legible): boots, speed = VICE, raster bars,
glide (ships / shots / enemies), even pace. Owner: "good first step"; the bars strobed (FIXED: the raster chain ran
every other frame), the laser jerky with a jarring rainbow (FIXED: glides, colours fade; the zap keeps its hard
flash - owner). Next: enemies' own step rates (each has a timer); shots' 8 directions; legibility (colours on the
bars); Voidrunner keeps its own stick feel (pulse scheme - no PlayerPos yet).
Direct ship control (2026-11-29, owner asked: "take over control of the ship"): built, see CLAUDE.md - owner pad
test next (ship_curve; a short light flick settles back - no step; settle speed).
Skip intros with A (2026-11-29, owner "very important"): built (CLAUDE.md) - owner test. Owner: respawn not skipped, no skip for other versions ("they're fine").
### Matrix VIC-20 + C64 (native) - DONE 2026-11-29 (see CLAUDE.md; half slide added, owner). C64: owner test next.
Then step 5 (per-game profile)
### Matrix VIC-20 (native) (owner 2026-11-29: GR VIC-20 enhanced is the template)
Reusable as is: vic20lite core (CPU, VIAs, keyboard / joystick, VIC sound, real ROMs, states), run-ahead + ship
run-ahead, grid stick (Matrix PlayerPos $0A / $0B already), glide.h (trail / lead / steps / easing), main-loop sampling,
pass clock + free routines, the test kit (--trace, --picdump, --stick, --dpad). New:
1. vic20lite: +8K expansion (Matrix loads $1201-$3FFF, screen $1000); load a BASIC program (boot the real ROMs, put
   the .prg in RAM, type RUN into the keyboard buffer); a raster register ($9004 / $9003 bit 7 from machine time -
   Matrix waits for line $7F in places and takes randomness from it: without it, it hangs).
   Boot and play natively; check speed, sound and states against xvic (as GR VIC-20).
2. Measure: the main loop (MainGameLoop: ProcessJoystickInput ... CheckForCheatKeySequence, JMP back) address and
   average pass cost; any routine that stalls the game; whether a raster wait sits in the gameplay loop (then the
   pass clock must let time run while the game waits for the beam).
3. Pass clock (+ free routines if any).
4. mx20_view: Matrix's objects from its X/Y arrays (droid squads, cameloids, snitch, deflexor, bullet, zappers,
   laser). Decide with the owner: the ship's own half-cell sideways slide (Matrix draws it) vs Gridrunner-style steps.
5. Make the per-game profile explicit (main loop, pass cost, free routines, player position, renderer) - Matrix is
   the second instance of the pattern.

## Phase 3: reused games
- Super Gridrunner: DONE 2026-12-01 - sgr.exe (src/sgr): Llamasoft on the Atari's ST machine + Gridrunner parts only
  (Falcon etc. cut, verified identical), our Back menu / CRT / settings / volume. Owner to test with a pad.
- Gridrunner++: DONE 2026-12-01 - Frogacuda's source fetched + patched, built with our SDL, both editions in the
  launcher (credit line on the panel). Left: the link to his repo in the README; our Back menu / CRT over it?
- Gridrunner iOS: DONE 2026-12-01 - MPR's Gridrunner.exe in build\grios (tools/get_grios.sh), its source
  third_party/touchhle (public mirror @ 92fe9f2a); the launcher starts it.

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
