#!/usr/bin/env bash
# Builds the libretro cores retro8.exe loads into build/cores/ (Git Bash):  bash tools/build_cores.sh [x64sc xvic xplus4 atari800]
# MinGW gcc + make from the portable Strawberry Perl (C:\Tempest2k\third_party\strawberry, or STRAWBERRY=<its c\bin>).
# LDFLAGS=-static: the VICE cores would otherwise need libwinpthread-1.dll, which isn't there outside a MinGW shell
# (LoadLibrary error 126 when started from the launcher).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SB="${STRAWBERRY:-/c/Tempest2k/third_party/strawberry/c/bin}"
export PATH="$SB:$PATH"
mkdir -p "$ROOT/build/cores"
targets=("$@")
[ ${#targets[@]} -eq 0 ] && targets=(x64sc xvic xplus4 atari800 bluemsx)   # (fuse: only Voidrunner ZX, removed - still builds by name)
for t in "${targets[@]}"; do
  if [ "$t" = fuse ]; then   # ZX Spectrum (third_party/fuse-libretro; its ROMs are built in)
    (cd "$ROOT/third_party/fuse-libretro" && LDFLAGS=-static mingw32-make -f Makefile.libretro platform=win CC=gcc CXX=g++ \
       -j16 > "$ROOT/logs/core-fuse.log" 2>&1 && mv -f fuse_libretro.dll "$ROOT/build/cores/")
  elif [ "$t" = bluemsx ]; then   # MSX (third_party/bluemsx-libretro): its machine configs + C-BIOS ROMs and
    # media database go to build/system (the core reads Machines\ and Databases\ from the system folder)
    (cd "$ROOT/third_party/bluemsx-libretro" && LDFLAGS=-static mingw32-make -f Makefile.libretro platform=win CC=gcc \
       CXX=g++ -j16 > "$ROOT/logs/core-bluemsx.log" 2>&1 && mv -f bluemsx_libretro.dll "$ROOT/build/cores/" &&
     mkdir -p "$ROOT/build/system" && cp -r system/bluemsx/Machines system/bluemsx/Databases "$ROOT/build/system/")
  elif [ "$t" = atari800 ]; then
    (cd "$ROOT/third_party/atari800" && LDFLAGS=-static mingw32-make -f Makefile platform=win CC=gcc CXX=g++ -j16 \
       > "$ROOT/logs/core-atari800.log" 2>&1 && mv -f atari800_libretro.dll "$ROOT/build/cores/")
  else
    (cd "$ROOT/third_party/vice-libretro" && LDFLAGS=-static mingw32-make -f Makefile platform=win CC=gcc CXX=g++ \
       EMUTYPE="$t" -j16 > "$ROOT/logs/core-$t.log" 2>&1 && mv -f "vice_${t}_libretro.dll" "$ROOT/build/cores/" &&
     mingw32-make -f Makefile platform=win EMUTYPE="$t" clean > /dev/null 2>&1)
  fi
  echo "$t: ok"
done
