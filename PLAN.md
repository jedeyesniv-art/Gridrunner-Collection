# Gridrunner Collection - plan

## Where we are (2026-12-05): released - 1.0
- Owner, 2026-12-05: "have tested all the games on pc and deck, all seem good". Released the same day:
  https://github.com/jedeyesniv-art/Gridrunner-Collection (public, branch main; local master tracks origin/main),
  release v1.0 "Gridrunner Collection 1.0" = GridrunnerCollection-v1.0.zip (tools/package_collection.ps1 -Release:
  every game but the two Steam ones). README header / YouTube thumbnail: art/github/header_1280x720.png
  (tools/github_art.py: the Steam wide capsule laid out again at 1280x720). Next releases: v1.1 ... as the other
  collections (release notes: what changed, then "Updating: unzip over your old folder").
- 2026-12-06: v1.1 "Gridrunner Collection 1.1" = GridrunnerCollection-v1.1.zip - a player's report ("retro8.exe not
  found" on the first games): a folder with an accent in its path broke every program; fixed with res\utf8.manifest
  (NOTES.md "Play folder"). The Tempest and Atari collections have the same bug (not fixed there yet).
- 2026-12-11: GitHub issues 1-4 (Shockwave508: smooth-look ship glitches on Gridrunner C64 / Atari, Matrix,
  Voidrunner) fixed (NOTES.md "Ship drawing outside the main loop"); owner tested: all fixed. Released the same day:
  v1.2 "Gridrunner Collection 1.2" = GridrunnerCollection-v1.2.zip. Matrix C16 stays steppy (owner: fine as it is).
- Neon (Revolution's light-synth engine alone) was tried here on 2026-12-05 and handed over to the Lightsynth
  Collection (C:\Lightsynth\neonrev); nothing of it is in this repo (NOTES.md "Gridrunner Revolution" has the pointer).
- The sections below are the history, oldest first; "Next" further down is the open list.

## Where we were (end of 2026-12-01)
- Every game in the series starts from the launcher (build\gridrunner.exe; play folder C:\JohnGames\GridrunnerCollection),
  each with a cover, and our Back menu works over every one of them on Windows.
- 8-bit: 15 versions - emulated Gridrunner C64 / VIC-20 cart / Atari, Matrix C64 / VIC-20 / C16, Voidrunner C16 / C64 /
  ZX; native "enhanced" Gridrunner VIC-20 + C64, Matrix VIC-20 + C64, Voidrunner C64 + C16 (C16: done today - c16lite,
  even pace, smooth look, direct control, skip intros; owner: "plays well").
- Super Gridrunner (sgr.exe, pad-tested by the owner), Gridrunner++ (both editions), Gridrunner iOS, Gridrunner
  Revolution (helper: borderless 60 fps, B = Esc, visualiser hears the music) and Gridrunner 2018 (the owner's mods).
- Steam Deck (owner tested 2026-12-01): everything ours works, GR++ too (desktop GL fallback) and the hosted iOS menu;
  the Steam games run but get no menu of ours there (Steam's own Exit game).
- All committed (latest: the native Voidrunner C16, then these notes). Local git only, no remote.

- 2026-12-02: Voidrunner ZX Spectrum removed (owner: "pretty bad"; its System::Spectrum code kept dormant, fuse not
  built or packaged by default). Native Gridrunner Atari 8-bit started (atarilite + gra8_view): matches the
  emulated version (picture, pace, sound), smooth look, grid stick, even pace, run-ahead, save states - owner to test
  with a pad. Committed 2026-12-02.
- 2026-12-02: shots glide in half cells (committed). Housekeeping: the menu's ENHANCED section with one "Enhanced
  mode" switch (on by default; off = every addition off, checked: pictures identical to each extra off by hand on
  GR C64 / VIC-20 / Atari and Voidrunner C64); the launcher offers only the native versions, named plainly.

## Now: Super Gridrunner Amiga (2026-12-03)
- Owner: "match it as much as possible in terms of performance and control to the ST version ... the control tweaks
  we've made are key ... the same CRT++ effects". Done: the disk read, the decruncher run, every ST hook mapped
  (src/sgr/amiga_hooks.md), our own Amiga machine (src/sgr/amiga.*) plays it headless (title, level select, level 1),
  the PUAE reference in retro8 (--game=sgr_amiga). Then (same day): checked against PUAE (pictures, 25 fps, sound:
  the A500's filters added), in sgr.exe --amiga with every ST control, 50 fps, the entry lane, save states, CRT++,
  high scores kept; the launcher's panel: Up / Down = ATARI ST / AMIGA; packaged. Owner to try it with a pad.
  2026-12-03: the remaster (smooth 4x sprites) and run-ahead on the Amiga too (checked: run-ahead 0 composes frames
  byte-identical to the Amiga's own; the ST's unchanged, byte-identical against the build before); the picture
  cropped to the 240 lines drawn; cost in play ~1.45 ms a frame with run-ahead, as the ST's (sgr's log: "frame cost").
  Next: the owner's
  pad test of both; an Amiga box scan for its panel if the owner has one.

## Voidrunner C64 enemies and background (2026-12-03, committed; owner: "much smoother")
- Even pace fixed (enemies ran ~12% fast and stepped early / late by turns), enemy glides last their real step (were
  slide-stop-slide), enemies drawn from their last-seen glyph through a frame or two, the background's dots glide in
  a 4x picture (NOTES "Voidrunner C64 enemies and background").
- C16 the same (2026-12-03, committed; shared code src/native/vr_smooth.h): its enemies ran ~28% fast and
  slid-stopped too. Background dots slowed to 0.3 (menu: Background dots speed). The laser one line
  again (was the glide + the game's band, an entry apart).
- 2026-12-03: owner pad-tested every game - all good, Matrix C16 good now. C16 timing fixed (the DMA line's steal 44,
  was 40): Voidrunner C16 NTSC within ~0.6% of VICE (was ~4% fast in play), PAL within 0.4% (NOTES "C16 timing").

## Gridrunner Revolution: analog right stick, then twin-stick aim (2026-12-04, committed)
- Our d3d9 helper patches the game's rotation in memory: speed follows the push (10% deadzone, curve 2.0, 110% top
  speed), the right direction from the start (NOTES "Gridrunner Revolution"). Owner tested: direction right, "the curve
  feels good"; 110% top speed set. Then twin-stick aim (the default, rotate_mode = aim): the ship turns to face the
  stick at up to 198% of the game's speed (owner: "awesome"); speed mode kept. Play folder refreshed.
- 2026-12-04, also: no mouse / no bee pointer while a pad is in use (the mouse parked in a corner for the level
  select), flicks no longer spin the ship, PlayStation pads (DualSense etc.) work without Steam Input, the high-score
  name fills itself in, and a GRIDRUNNER REVOLUTION section in the launcher's settings / our Back menu over the game
  (applied live). Owner-tested; committed, play folder refreshed. Not yet: the Deck run of all this.
- 2026-12-05: "Sprites: Crisp" (nearest-pixel for its own textures, glow kept smooth); the ship and sheep are
  clusters of a soft dot, so they stay soft (owner: keep it so). Committed, play folder refreshed.
- 2026-12-05: Gridrunner 2018 (committed, play folder refreshed)
  - Start options (owner-tested, works): launcher section GRIDRUNNER 2018 (on every panel, with Revolution's):
    Screen mode (default: the display's current mode, read at each start), Fullscreen, Start in Normal / VR.
    gr2018_launch.txt -> src/ma/launch_choice.h (both DLLs; controls found by kind and label).
  - DualSense (owner-tested with the pad: "works great"): the game reads pads through GLFW 3.3 (its own
    LoadLibrary of xinput1_4 + DirectInput; the first try - the exe's XInputGetState import pointed at a DirectInput
    reader - was never called). GLFW's built-in mapping list has the DualShock 4 but no DualSense, so it was a plain
    joystick the game ignored. src/ma/dualsense_glfw.h (both DLLs, DllMain, before glfwInit): two "Mac OS X" PS4
    entries rewritten in place as Windows ones for the DualSense (054C:0CE6) and Edge (0DF2), PS4 layout. Stand-in
    test: rewritten, the second DLL finds it done. dualsense_xinput.h removed.
- 2026-12-05 (committed): games from outside Steam (Revolution, GR2018) as the Tempest Collection - choose the
  program in the launcher's settings ("GAMES FROM OUTSIDE STEAM") or found in Amazon / GOG folders; the launcher runs
  it with our fixes. Dry-run tested with a fake copy; owner to try the file dialog.

## Next (owner to pick)
0. Native Matrix C16 (started 2026-12-02, owner: Jeff rated it the best version): plays; the game's own steps (only
   the zappers glide), grid stick, even pace, its own run-ahead 1, save states. Owner: "much better but still a little
   odd" - more play to find what; a shot seemed to kill a droid beside it once (check against VICE if it recurs);
   cameloid levels unseen in tests.
1. (Done 2026-12-03: the C16's NTSC timing.) The Deck test of the newest versions.
2. Release prep (2026-12-04, owner: MIT-0 for our code as Llamatron; ship the Commodore ROMs as VICE does):
   LICENSE (MIT-0), licences/THIRD-PARTY-NOTICES.txt, README.md (the owner's intro: done 2026-12-05),
   package_collection.ps1 -Release -> dist\release\GridrunnerCollection + dist\GridrunnerCollection-<date>.zip
   (empty userdata, licences\ + SOURCE.txt, zip_folder.ps1 from Tempest). 2026-12-05, owner: "we will ship all the
   games except the steam ones" - the release's game\ holds the 10 images the launcher's versions read (not
   gridrunner-c64.zip: hidden emulated C64 only); its check refuses owner files and unlisted game files. Checked: the
   release launcher's panels ready, zip 48.5 MB. Gridrunner iOS: shipped, the exe with the IPA (owner has permission).
   Left: GitHub repo + first commit / release (owner asks), the
   owner's pad / Deck run of the release zip, maybe a header picture (Tempest's tools/github_art.py).
3. Launcher sounds (2026-12-04, owner: Gridrunner iOS's shot "swsh" when moving, its power-up "twinkle" when
   starting): tools/launcher_sounds.py -> art\sounds\move.wav (acshoot2.wav) / launch.wav (powerupget.wav), shared
   by every game (lsound: a game's own <id>_*.wav first); packaged in sounds\ (release too). Picked by analysis -
   owner confirmed by ear (other candidates: acshoot, c64_fire / powerup, powerup2-4, pup_4-7). ("Add to Steam" + its library art and the program icon: done 2026-12-03.)
4. Emulated versions' polish: owner pad test (deadzone, 8-way feel); the Start button's key per version; even-loudness
   gain for retro8 (volume.cpp has none yet).
5. Per-game profile clean-up (main loop, pass cost, free routines, player position, renderer as one table) - six
   native versions now share the pattern.
6. Voidrunner C64 ideas left open: enemies' own step rates (each has a timer); shots' 8 directions; legibility on the
   bars.
7. More versions: hunt other releases / platforms "once we have a production line" (we do now).

## Done (in order)
- Phase 1, the production line: retro8 (libretro host: states, CRT, Back menu, pad), cores, launcher, all emulated
  versions, NTSC 60 Hz, zoom fill, display-locked pacing.
- Phase 2, native ports: Gridrunner C64 -> Gridrunner VIC-20 (the template) -> Matrix VIC-20 + C64 -> Voidrunner C64
  -> Voidrunner C16. Each: our machine checked against VICE (speed, picture, sound, states), smooth look, run-ahead,
  pass clock; grid stick (GR / Matrix) or direct control + skip intros (Voidrunner). Details in NOTES.md.
- Phase 3, reused games: Super Gridrunner, Gridrunner++, Gridrunner iOS; the Steam two with helpers; our menu over
  all the outside programs; covers (GR2018's composed from its title screen); the play folder; the Deck fixes.
- Dropped: starting GR2018 straight into Gridrunner (owner); droids gliding ahead (seemed to dodge shots).
  Also (2026-12-02): faster droid glides (slide then rest in the true cell) - owner keeps the full smooth glide.

## Removed
- Voidrunner (MSX) (2026-12-03, owner: "remove the MSX Voidrunner totally. It is bad"): the version, retro8's MSX
  paths, the blueMSX core (build / fetch / package), its machine files and tools/msx_bin_to_rom.py all gone (in git
  history before this if ever wanted: blueMSX on C-BIOS, the disk's VOIDRU.BIN as a loader cartridge).
- Voidrunner (ZX Spectrum) (2026-12-02, owner: "pretty bad"): its System::Spectrum code kept dormant, fuse not built
  or packaged by default.
