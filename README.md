# Gridrunner Collection

<!-- OWNER: the introduction is yours to write, in your own words, as in the Tempest Collection's README. The text
     below is a factual placeholder. -->

Every game in Jeff Minter's Gridrunner series, from the 1982 original to Gridrunner 2018, in one launcher for Windows
and the Steam Deck. It follows the Tempest Collection and Llamasoft on the Atari, and uses the same approach:
**Emulation++**. The 8-bit games run their own original code, on our own machines built for each game, and that layer
lets us improve the controls and the picture without changing the game. Every addition can be turned off: in each
8-bit game's menu, Enhanced mode off plays the original as it was.

## What you get

| Game | Versions |
|---|---|
| Gridrunner (1982) | VIC-20, Commodore 64, Atari 8-bit |
| Matrix (1983) | VIC-20, Commodore 64, C16 / Plus/4 |
| Voidrunner (1987) | C16, Commodore 64 |
| Super Gridrunner | Atari ST, Amiga |
| Gridrunner++ | Frogacuda's Gridrunner++ Enhanced Edition: Standard and Arse on Fire |
| Gridrunner iOS | Minotaur Project Remastered's touchHLE build, included with permission |
| Gridrunner Revolution | your Steam copy, with our helper (borderless, 60 fps, pad backs out of menus) |
| Gridrunner 2018 | your Steam copy (Minotaur Arcade Volume 1), with display-mode and graphics fixes |

- **8-bit versions:** smooth movement drawn between the game's own steps, an even game pace, the "grid stick" (a
  light push moves one cell, a hard push moves fast in 8 directions), run-ahead for low input lag, save states, our
  CRT filter, and NTSC 60 Hz or PAL.
- **Super Gridrunner:** both the ST and Amiga versions run on our own machine, with smooth sprites, run-ahead, save
  states and CRT++.
- **Everything:** pad first, fullscreen, and one Back menu (settings, save states, quit to the launcher) over every
  game, including the Steam ones.

## You need to bring your own games

Apart from Gridrunner iOS (included with permission), no games are included. Put your copies in `game\`;
`game\PUT YOUR GAMES HERE.txt` lists the file names. The launcher greys out a version until its file is there, and
says what it is looking for.

Gridrunner Revolution and Gridrunner 2018 are bought and installed in Steam; the launcher starts them and sets up
our helpers each time.

## Installing

Unzip anywhere and run `GridrunnerCollection.exe`. LEFT / RIGHT picks a game, UP / DOWN picks its version, A starts
it. Y adds the collection to Steam with its library art.

**Steam Deck:** copy the folder to the Deck, add `GridrunnerCollection.exe` to Steam as a non-Steam game (desktop
mode), and force Proton Experimental in its Compatibility properties. The Steam games need one launch option each,
so that Proton loads our helpers:

- Minotaur Arcade Volume 1 (Gridrunner 2018): `WINEDLLOVERRIDES="d3d11,opengl32=n,b" %command%`
- Gridrunner Revolution: `WINEDLLOVERRIDES="d3d9=n,b" %command%`

## Building from source

Everything needed is in this repository or fetched by its scripts at pinned commits: our programs (`src`), reSID
and zlib (`third_party`), and our changes to others' code as patches (`third_party/patches`). You need Windows,
Visual Studio 2026 (18) with its clang, CMake, Ninja, Git Bash, and Python 3 with Pillow for the art tools.

1. `bash tools/get_third_party.sh` fetches SDL 3.4.16, the VICE / Atari800 libretro cores (and PUAE, a reference for our Amiga - not packaged), Musashi,
   Gridrunner++ Enhanced Edition and touchHLE, and applies our patches. Unzip Strawberry Perl Portable 5.42.3.1
   (64-bit) to `third_party/strawberry` (MinGW for the cores).
2. `build.bat` builds the launcher, `retro8.exe` (the 8-bit versions), `sgr.exe` (Super Gridrunner), the Steam
   helpers and Gridrunner++ into `build\`. Then run `tools\build_grrev_helper.bat` (the 32-bit Revolution helper)
   and `bash tools/build_cores.sh` (the libretro cores).
3. `bash tools/get_grios.sh <Gridrunner.exe>` copies the Gridrunner iOS exe (built from
   [Minotaur Project Remastered](https://github.com/jedeyesniv-art/MinotaurProjectRemastered)) into `build\grios\`.
4. `powershell -ExecutionPolicy Bypass -File tools\package_collection.ps1 -Release -SkipBuild` makes the release
   folder and zip in `dist\`. It refuses to package any game file.

## Credits and licences

- Gridrunner, Matrix, Voidrunner, Super Gridrunner, Gridrunner++, Gridrunner iOS, Gridrunner Revolution and
  Gridrunner 2018: Jeff Minter, Llamasoft (Matrix C16: Aaron Liddiment's conversion). All games belong to their
  respective owners. This project ships none of them except Gridrunner iOS, with permission; the launcher shows
  their cover art and plays two of Gridrunner iOS's sounds.
- Gridrunner++ Enhanced Edition: [Frogacuda](https://github.com/Frogacuda/Gridrunner-Enhanced-Edition), whose code
  is 0BSD; the Llamasoft material and assets keep their rights (see `grpp\LICENSE.txt`). See also Frogacuda's
  [OpenMinotaur](https://github.com/Frogacuda/OpenMinotaur).
- The disassemblies of Gridrunner and Matrix by [mwenge](https://github.com/mwenge), used as references for our
  native versions.
- [VICE](https://vice-emu.sourceforge.io) ([libretro](https://github.com/libretro/vice-libretro), GPL-2.0, with its
  Commodore system ROMs), [reSID](https://github.com/libsidplayfp/resid) (GPL-2.0+),
  [Atari800](https://github.com/libretro/libretro-atari800) (GPL-2.0) and AltirraOS by Avery Lee,
  [Musashi](https://github.com/kstenerud/Musashi) (MIT),
  [touchHLE](https://github.com/jedeyesniv-art/MinotaurProjectRemastered-touchHLE) (MPL-2.0),
  [SDL 3](https://libsdl.org) (zlib) and zlib.
- Our own code is MIT No Attribution (`LICENSE`). `retro8.exe` contains reSID and is distributed under the GPL,
  version 2 or later. The release's `licences` folder has every licence text and says where each part's source is.
- Made with [Claude Code](https://claude.com/claude-code).
