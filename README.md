![Gridrunner Collection](art/github/header_1280x720.png)

# Gridrunner Collection

I am pleased to present here the latest in a series of collections aimed to bring the historic games of Llamasoft aka Jeff Minter and Ivan Zorzin into the modern age, with remaster features designed to make the games look and play better than ever before.

This collection brings together all of the Gridrunner games for the first time. Inspired by Centipede, Gridrunner is an arcade-style single screen shooter, originally developed for the Vic 20 and Commodore C64 in 1982, with subsequent sequels and remakes released every few years until the most recent edition in 2018.

This collection contains:

- Gridrunner - Vic 20, C64, Atari 8 Bit
- Matrix - Vic 20, C64, C16/4
- Voidrunner - C64, C16/4
- Super Gridrunner - Atari ST, Amiga
- Gridrunner++ - PocketPC, ported by Frogacuda
- Gridrunner Revolution - Steam link with remaster patch
- Gridrunner iOS - custom TouchHLE port
- Gridrunner 2018 - Steam link with performance patch

The 8 and 16 bit games in this collection have been remastered using our Emulation++ approach that we have developed for these Llamasoft projects. The approach here is that the game runs unchanged on a small machine we have written for these ports, which lets us improve how the game looks and plays without changing what it actually does. The main goals we aim for are smooth analog stick control, an even pace of gameplay, slowdown removed and the game presenting a smoother, unlocked framerate. Voidrunner in particular shines with this treatment and becomes a very smooth experience. The player is able to disable these enhancements in play as well to get a purely emulated experience.

Gridrunner++ is a brand new PC edition from Frogacuda that remasters the visuals beautifully and widens the field from the original portrait presentation to a full screen picture.

The iOS edition here is also included in our Minotaur Project collection and appears here unchanged from that version.

Revolution and 2018 (part of the Minotaur Arcade release) are included here as Steam links. If you own the games on Steam (you should!) then you can launch them here with our patches. For Revolution, we have removed some of the bilinear filtered textures to give a sharper look (note, the ship and sheep are actually built ingame from hundreds of tiny dots!), given analog controls for stick players (including twin-stick aiming on the right stick), added DualSense support and enabled borderless fullscreen. For Gridrunner 2018 we have fixed various visual bugs in both D3D and openGL modes, unlocked every display mode up to 4K, made it start straight into fullscreen at a steady 60 fps (even on 120 Hz screens), added launch options for screen mode, fullscreen and VR, and added DualSense support.

This project was created with AI as a tool. Claude's full feature notes follow:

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

## Bring your own: the two Steam games

Every game is included except Gridrunner Revolution and Gridrunner 2018 (Minotaur Arcade Volume 1). Buy and install
them in Steam; the launcher starts them and sets up our helpers each time. A copy from elsewhere (another store, a backup) works too: it is found in the usual Amazon
Games and GOG folders, or choose its program in the launcher's settings (Back): "Games from outside Steam".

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
   folder and zip in `dist\`, with the game files from the repository's folder (they are not in git: the script
   names any that are missing). It refuses saves, settings and any game file not on its list.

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
