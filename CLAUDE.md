# Gridrunner Collection on PC

Owner's project, started 2026-11-28. The latest Llamasoft collection after Llamasoft on the Atari (C:\LlamatronRecomp)
and the Tempest Collection (C:\Tempest2k) - same toolchain, same spirit: the best way to play every game in the
Gridrunner series, Xbox-pad first, Steam Deck friendly, our CRT filter, the shared Back menu. One launcher, one
program per game (separate processes).
- PLAN.md = where we are, what's next, the to-do list. READ ITS TOP FIRST.
- NOTES.md = the detailed findings (measurements, addresses, why things are as they are) - index below.

## The series and where each game comes from
| Game | Source | What we ship |
|---|---|---|
| Gridrunner (1982) | C64, VIC-20 (HES cart), Atari 8-bit images | emulated (VICE / Atari800) + native VIC-20, C64 and Atari "enhanced" |
| Matrix (1983) | C64 (mwenge's original), VIC-20, C16 | emulated + native VIC-20, C64 and C16 |
| Voidrunner (1987) | C16, C64 tape (ZX Spectrum removed - owner: "pretty bad"; MSX removed - "bad") | emulated (VICE) + native C16 and C64 |
| Super Gridrunner (ST) | Llamatron's ST machine (C:\LlamatronRecomp), SGR only | sgr.exe |
| Gridrunner++ | Frogacuda's Enhanced Edition (fetched source + our patches) | grpp\, Standard + Arse on Fire |
| Gridrunner Revolution | Steam 27810 | link + our d3d9 helper + our menu over it |
| Gridrunner iOS | Minotaur Project Remastered's touchHLE exe (C:\Gridios) + its source | grios\ + our menu over it |
| Gridrunner 2018 | Steam: Minotaur Arcade Volume 1 (906110) | link + the owner's d3d11 / opengl32 mods + our menu |

## Owner decisions
- 8-bit games: HYBRID - every version emulated ("original") plus native "enhanced" ports: the game's own 6502 code on
  our CPU in our own machine (emulation++), from mwenge's disassemblies (reference/, no licence stated - kept as
  references only) or our own (Voidrunner C64).
- Principle: "accuracy of feel wherever possible, just better". Hazards and warnings stay as legible as the original
  (never soften a danger cue). Slower game speed is preferred over faster.
- Base requirements: unlocked (interpolated) frame rates, modern pad controls, our CRT filter, save states.
- Picture: fill = zoom, NEVER stretch; PAL pixel shape for every version; video NTSC 60 Hz default (PAL-only
  versions excepted); no widescreen (zoom fill does it).
- Controls: the grid stick on every Gridrunner / Matrix version (light push = one-cell flicks, hard push = fast
  8-way); Voidrunner keeps its own feel - direct ship control on the native ones. Run-ahead 3, ship run-ahead 1.
- Launcher: Up / Down on a panel cycles its versions - VIC-20 / C16, then C64 (then Atari). Only our native ones are
  offered (2026-12-02): an emulated version with a native twin is hidden (retro8 --game=<id> still runs it). Each native
  version's menu has an ENHANCED section, "Enhanced mode" on top (on by default): off = the original as it was - every
  addition off (look, pace, laser slowdown, run-ahead, grid stick -> plain 8-way, low input lag, direct control, intro
  skips, steady text). Version names: plain ("Gridrunner (VIC-20)"); the emulated ones "..., emulated".
  Art: real covers / scans where available.
- iOS: ship the exe with the IPA, include the source - in public releases too: the owner has permission to distribute
  the IPA (as in their earlier collections). Don't question it again. Name: Gridrunner Collection.

## Rules (carried over from the other collections)
- Commit / push / release only when the owner asks; public repo later, commits under the GitHub no-reply email.
- All sources the release builds from live in THIS repo (vendored, or patches + tools/get_third_party.sh). No forks.
- Credit Frogacuda by that name only; link https://github.com/Frogacuda/Gridrunner-Enhanced-Edition (and OpenMinotaur).
- Game images are never in git (nor reference/*/orig/) - the release zip ships them (owner 2026-12-05), git does not. Scripted runs use --userdata=logs\... (never the owner's saves).
- Let the owner test controls with a real pad; ask before spawning subagents; ask before starting a Steam game on the
  owner's screen (they take it over).

## Game files here (not in git)
gridrunner-c64.zip (+ gridrunner-c64.prg = mwenge's original, for the native port), gridrunner-vic20-cart.prg (the
HES cartridge), gridrunner-atari8.zip, matrix-c64.prg (mwenge's original; the TOSEC t64 hangs), matrix-vic20.zip,
matrix-c16.zip, voidrunner-c16.zip, Voidrunner_C64_EN.zip (Voidrunner_ZX-Spectrum_EN.zip: no longer used), "Llamatron ST.msa"
(Super Gridrunner's disk). art/gr2018 title.png etc. ARE in git (the owner's art picks).

## Layout and build
- `build.bat` (clang + Ninja, VS 18 env) -> build\: gridrunner.exe (launcher), retro8.exe (8-bit host + native
  machines), sgr.exe, ma\ (GR2018 mods), grrev\d3d9.dll (tools/build_grrev_helper.bat, 32-bit), grpp\
  (tools/build_grpp.bat), roms\c64 / vic20 / c16 (the native machines' ROMs, from VICE's data), system\.
  Cores: `bash tools/build_cores.sh` (MinGW, LDFLAGS=-static) -> build\cores\*.dll. Gridrunner iOS: tools/get_grios.sh.
- Sources: tools/get_third_party.sh fetches every pinned source and applies third_party/patches/<name>/.
- src/launcher*.cpp (launcher: games, versions, Steam helpers, hosted menus), src/retro8_main.cpp + games8.cpp (the
  version table and per-version rules), src/native/ (m6502, c64lite, vic20lite, c16lite, atarilite (AltirraOS from
  third_party/atari800), the views gr64 / gr20 / gra8 / mx / vr64 / vr16, glide.h), src/sgr/, src/ma/, src/grrev/; shared pieces from C:\Tempest2k (menu, crt, controls,
  pads, settings, volume, runlog, lr_host).
- Art: tools/make_covers.py -> art/panels/<id>.png (3:4, 900x1200, crop or fit - never stretched; GR2018 composed);
  tools/more_art.py -> MORE LLAMASOFT pictures.
- Play folder: tools/package_collection.ps1 [-SkipBuild] -> C:\JohnGames\GridrunnerCollection (the owner copies it to
  the Deck). Its userdata\ is its own - kept on every refresh. Never publish it (it holds the games).
  -Release: the public package (dist\release\ + dist\GridrunnerCollection-<date>.zip): EVERY GAME BUT THE TWO STEAM ONES
  (owner 2026-12-05: Llamasoft have blessed the use of their old games - the 8-bit images + both Super Gridrunner
  disks in game\, from the repo folder; the iOS exe with its IPA. NEVER ship a game Llamasoft or Atari sell now: those
  are bring-your-own), empty userdata, licences\ (licences/THIRD-PARTY-NOTICES.txt + texts + SOURCE.txt); refuses owner files and any
  game file not on its list. LICENSE = MIT-0.

## Testing kit
- `build/retro8.exe --game=<id> --headless --frames=N --userdata=logs/x --press=F:b:30 --shot=F:x.bmp`; --list;
  --pcprof=F0:F1:<csv> (native C16: CPU cycles by address).
  Native extras: --trace=F0:F1:<hex,...>:<csv> (bytes every frame), --passlog=<pc>:<csv>, --picdump=F0:F1:N:<raw>,
  --stick=F:x,y[:len], --dpad=, --fn=F:fire|start (the real pad path), --poke=F:addr:val, --set=key=value,
  --savestate=F / --loadstate=F (saved AFTER frame F, loaded BEFORE it: load at F + 1).
- tools: busy_input.py (random presses), contact_sheet.py, ship_track.py, strip.py, content_box.py, pacing.py,
  dis6502.py. Compare against VICE by running the emulated version the same way (same .prg, same presses).
- Launcher: --select=N --version=K --shot=f.bmp, --autostart=<id>[/<edition>], --game-menu-at=S
  (+ LAUNCHER_GAME_MENU_ACTION), LAUNCHER_FAKE_WINE=1 (the Deck's paths), LAUNCHER_DRY_URL=1.
- Python edit scripts go in the scratchpad (heredocs mangle backslashes). Test exes from PowerShell too.

## NOTES.md index
- "8-bit findings": joystick ports, zips, versions' quirks, NTSC / PAL speeds, Voidrunner ZX keys.
- "Native ports": m6502, c64lite (a real C64 since Matrix), vic20lite, the views and glide (trail / lead / steps),
  run-ahead (+ ship run-ahead, eased corrections), grid stick, pass clock (even pace) and free routines, laser
  slowdown, skip intros, direct ship control (Voidrunner), per-game addresses (Gridrunner, Matrix, Voidrunner C64).
- "Gridrunner++", "Super Gridrunner", "Gridrunner iOS", "Gridrunner 2018", "Gridrunner Revolution": how each is built,
  started, and hosted (our menu over a frozen process; the GR2018 / Revolution helpers; the Revolution audit).
- "Play folder": packaging, and the Steam Deck tests (gamescope shows the newest mapped window; GR++ desktop GL).
- "Native Voidrunner C16": c16lite (TED timing, DMA lines, palette, sound) and the C16 addresses.
- "Native Matrix C16": c16lite as a Plus/4, the packed start, our disassembly (C64 label -> C16 address).
- "Native Gridrunner Atari 8-bit": atarilite (800XL + AltirraOS, SIO from the .atr, ANTIC / GTIA / POKEY), gra8_view.
