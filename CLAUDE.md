# Gridrunner Collection on PC

Owner's project, started 2026-11-28. The latest Llamasoft collection after Llamasoft on the Atari (C:\LlamatronRecomp)
and the Tempest Collection (C:\Tempest2k) - same toolchain, same spirit: the best way to play every game in the
Gridrunner series, Xbox-pad first, Steam Deck friendly, our CRT filter, the shared Back menu. One launcher, one
program per game (separate processes). PLAN.md = the plan and to-do list. NOTES.md (when it exists) = findings.

## The series and where each game comes from
| Game | Source | Status |
|---|---|---|
| Gridrunner (1982) | 8-bit images: C64, VIC-20, Atari 8-bit | NEW WORK - emulated + native C64 port (VIC-20 port later: owner "best") |
| Matrix (1983) | C64 (`[a3]` TOSEC t64), VIC-20, C16 | NEW WORK - emulated + native C64 port |
| Voidrunner (1987) | C16 | NEW WORK - emulated + native C16 port |
| Super Gridrunner (ST) | stripped copy of llamatron.exe (C:\LlamatronRecomp), SGR only | reuse |
| Gridrunner++ | Frogacuda's Gridrunner Enhanced Edition (vendored source, 0BSD code) | reuse, credit + link |
| Gridrunner Revolution | Steam | link |
| Gridrunner iOS | our touchHLE exe (C:\Gridios) + the IPA + its source | reuse |
| Gridrunner 2018 | Steam: Minotaur Arcade Volume 1 (app 906110) | link |

## Owner decisions (2026-11-28)
- 8-bit games: HYBRID. Every version runs emulated (libretro cores: VICE x64sc / xvic / xplus4, Atari800) for
  "original"; one native C++ port per game (from mwenge's disassemblies) for "enhanced". Native first for C64
  Gridrunner, C64 Matrix, C16 Voidrunner; the VIC-20 Gridrunner native port after.
- Base requirements: unlocked (interpolated) high frame rates, modern pad controls, our CRT filter, save states.
- Analog stick: PROPORTIONAL (speed follows stick deflection), like modern twin-stick controls.
- Enhanced-mode priorities: CRT looks and WIDESCREEN.
- Versions: get what we have running first; hunt more images later "once we have a production line".
- Launcher: built from the Tempest Collection launcher; a game with several versions opens a SUB-MENU of versions.
- Art: real covers / scans where available.
- iOS: ship the exe with the IPA, and include the source.
- Name: Gridrunner Collection. Play-test folder later in C:\JohnGames.
- mwenge's disassemblies (no licence stated) are kept as references in reference/.

## Rules (carried over from the other collections)
- Commit / push / release only when the owner asks; public repo later, commits under the GitHub no-reply email.
- All sources the release builds from live in THIS repo (vendored, or patches + a fetch script). No fork repos.
- Credit Frogacuda by that name only; link https://github.com/Frogacuda/Gridrunner-Enhanced-Edition (and OpenMinotaur).
- Game images are never in git. Scripted runs use --userdata=logs\... (never the owner's saves).
- Let the owner test controls with a real pad; ask before spawning subagents.

## Game files here (not in git)
gridrunner-c64.zip, gridrunner-vic20.zip, gridrunner-atari8.zip, "Matrix (1983)(Llamasoft)[a3].zip" (C64 .t64),
matrix-vic20.zip, matrix-c16.zip, voidrunner-c16.zip.

## Layout and build (2026-11-28)
- `build.bat` (clang + Ninja, VS 18 env, as Tempest) -> build\gridrunner.exe (the launcher) + build\retro8.exe.
  Cores: `bash tools/build_cores.sh` (MinGW from C:\Tempest2k\third_party\strawberry, LDFLAGS=-static: else VICE needs
  libwinpthread-1.dll, which only a MinGW shell has - LoadLibrary error 126 from the launcher) -> build\cores\*.dll.
  Unpatched so far (a fetch script + patches dir when we patch). Test exes from PowerShell too, not only Git Bash.
- Launcher: src/launcher.cpp (games, version sub-menu, Steam, process hand-over), launcher_view.cpp (the look, from
  Tempest's: grid backgrounds per game, DrawVersions / DrawMore share DrawList), launcher_win.cpp (Tempest's Windows /
  Steam helpers, unchanged). Last version played per game: launcher_settings ver_<game>. Tests: --select=N --versions
  --more=N --menu[=all] --shot=f.bmp, --autostart=<version id>. No art / sounds / icon / "add to Steam" yet.
- src/: shared pieces copied from C:\Tempest2k (menu, pixfont, crt + shaders, crt_menu, controls, pads, settings, volume,
  runlog, lr_host - lr_host here also takes RGB565, a keyboard callback, and plugs a RetroPad into ports 1-2).
  games8.cpp = the version table; retro8_main.cpp = the 8-bit host; unzip.cpp (+ third_party/zlib inflate only).
- Test: `build/retro8.exe --game=<id> --headless --frames=3000 --userdata=logs/ud --press=2400:b:10 --shot=2999:x.bmp`;
  `--list`; tools/contact_sheet.py <out.png> <cols> <bmp...>.

## 8-bit findings (2026-11-28) - all 7 versions boot, play, save and load states
- Joystick: every Commodore game reads PORT 1 (vice_joyport=1; VIC-20 has only that). VICE reads no pad until the host
  calls retro_set_controller_port_device (lr_host does).
- Atari800's zip support fails ("Error opening"): retro8 unpacks every zip itself to userdata\cache\<id>\.
- Matrix C64: the TOSEC `[a3]` t64 hangs after RUN; we use mwenge's original (reference/matrix/orig/matrix.prg ->
  matrix-c64.prg in the root). Our Gridrunner C64 (4037 bytes) is a packed copy of his 8449-byte original; it plays.
  GR VIC-20, Matrix VIC-20 and Voidrunner C16 are byte-identical to mwenge's originals.
- Matrix C16 is Aaron Liddiment's 1986 Llamasoft conversion (our file has a 1988 "CST" crack header). It needs a
  Plus/4 (64K) and a real LOAD: retro8 wraps the .prg in a T64 (games8 `tape`), since the libretro VICE injects .prg.
- Voidrunner C64 (Voidrunner_C64_EN.zip, VOIDRUNN.T64) reads joystick PORT 2 (the only Commodore one that does).
- ZX Spectrum (2026-11-28, new): Fuse core (third_party/fuse-libretro, ROMs built in, `build_cores.sh fuse`).
  Fuse has need_fullpath = false: lr_host now passes the file's data too (else it boots to the Sinclair screen).
  Ports: Kempston joystick on port 1 (setting zx_joystick: kempston / cursor / sinclair1 / sinclair2), keyboard on
  port 3 (lr_host answers keyboard reads on any port); Fuse's fire is RetroPad A (B = up). TOSEC zip of zips: unzip
  takes "<name>.TZX.zip" as a .tzx.
- Voidrunner ZX boots to its own menu (1 keyboard, 2 Kempston, ... 0 start; KEYBOARD chosen again every time), and
  fire doesn't leave GAME OVER (any key does). games8 pad_keys, read from the game's memory through our Fuse patch
  (llama_fuse_peek, third_party/patches/fuse-libretro): on the release of fire / Start, $8278 == 0 (its menu) types
  "20", $9C0F == $B0 (lives digit "0" = GAME OVER; $B1 on the last life) types Space. Found with retro8 --ramdump
  diffs (menu vs play vs game over; dense samples - sparse ones mistook an animation counter, $A506, for a flag).
  Test the pad's path headless with --fn=F:fire|start (--press bypasses it).
- tools/get_third_party.sh pins every fetched source (and the references) and applies our patches.
- reference/*/orig/ hold original game binaries (gridrunner.xex, Llamasoft1.d64, ...): keep them out of git.
