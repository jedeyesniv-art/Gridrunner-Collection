#!/usr/bin/env bash
# Builds the libretro cores retro8.exe loads into build/cores/ (Git Bash):  bash tools/build_cores.sh [x64sc xvic xplus4 atari800 puae]
# MinGW gcc + make from the portable Strawberry Perl 5.42.3.1 (64-bit), unzipped to third_party/strawberry (or
# STRAWBERRY=<its c\bin>; without either, the Tempest Collection's copy: C:\Tempest2k\third_party\strawberry).
# LDFLAGS=-static: the VICE cores would otherwise need libwinpthread-1.dll, which isn't there outside a MinGW shell
# (LoadLibrary error 126 when started from the launcher).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SB="${STRAWBERRY:-$ROOT/third_party/strawberry/c/bin}"
[ -d "$SB" ] || SB=/c/Tempest2k/third_party/strawberry/c/bin
export PATH="$SB:$PATH"
mkdir -p "$ROOT/build/cores"
targets=("$@")
[ ${#targets[@]} -eq 0 ] && targets=(x64sc xvic xplus4 atari800 puae)   # (fuse: only Voidrunner ZX, removed - still builds by name)
for t in "${targets[@]}"; do
  if [ "$t" = puae ]; then   # Amiga (third_party/libretro-uae; AROS Kickstart built in) - Super Gridrunner's reference
    (cd "$ROOT/third_party/libretro-uae" && LDFLAGS=-static mingw32-make -f Makefile platform=win CC=gcc CXX=g++ \
       -j16 > "$ROOT/logs/core-puae.log" 2>&1 && mv -f puae_libretro.dll "$ROOT/build/cores/")
  elif [ "$t" = fuse ]; then   # ZX Spectrum (third_party/fuse-libretro; its ROMs are built in)
    (cd "$ROOT/third_party/fuse-libretro" && LDFLAGS=-static mingw32-make -f Makefile.libretro platform=win CC=gcc CXX=g++ \
       -j16 > "$ROOT/logs/core-fuse.log" 2>&1 && mv -f fuse_libretro.dll "$ROOT/build/cores/")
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
