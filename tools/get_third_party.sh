#!/usr/bin/env bash
# Fetches the third-party sources this repository builds with but does not carry, at the exact commits we use, and
# applies our patches (third_party/patches/<name>/*.patch). Run once after cloning, from Git Bash:
#   bash tools/get_third_party.sh
# Then: build.bat (the programs) and bash tools/build_cores.sh (the libretro cores).
#
# In the repository already: third_party/zlib (inflate only, from libretro-atari800's copy), third_party/patches.
# Fetched here (a folder that already exists is left alone):
#   third_party/SDL            SDL 3.4.16 (zlib licence), unmodified
#   third_party/vice-libretro  libretro/vice-libretro @ 9dba3735 (GPL-2) + our patch (VIC-20 sound overflow: a
#                              loaded state hung xvic), branch llamasoft-vice - C64, VIC-20, C16 / Plus/4
#   third_party/atari800       libretro/libretro-atari800 @ 87ed799f (GPL-2), unmodified - Atari 8-bit
#   third_party/fuse-libretro  libretro/fuse-libretro @ e997e2bc (GPL-3) + our patch (llama_fuse_peek), branch
#                              llamasoft-fuse - ZX Spectrum
#   third_party/grpp           Frogacuda/Gridrunner-Enhanced-Edition @ 5e7a8f98 (release 1.2.0; its code 0BSD, the
#                              Llamasoft material and assets reserved - see its LICENSE.txt) + our patches (--edition,
#                              --default-fullscreen, --quit-on-close, desktop GL on Proton), branch llamasoft-grpp - Gridrunner++ (tools/build_grpp.bat)
#   third_party/libretro-uae  libretro/libretro-uae @ f239f064 (GPL-2), unmodified - PUAE, the Amiga: Super Gridrunner
#                              (Amiga, emulated) as the reference for our own Amiga (its built-in AROS Kickstart)
#   third_party/musashi        kstenerud/Musashi @ 313ebf1b (MIT-style), unmodified - the 68000 for sgr.exe (Super
#                              Gridrunner; our m68kconf.h in src/sgr/musashi, as Llamasoft on the Atari's)
#   third_party/touchhle       jedeyesniv-art/MinotaurProjectRemastered-touchHLE @ 92fe9f2a (MPL-2.0; its vendor/
#                              submodules not fetched) - the source of Gridrunner iOS's exe (tools/get_grios.sh)
#   reference/gridrunner, matrix, voidrunner   mwenge's disassemblies (references only; their orig/ folders hold the
#                              original game files: never in our git)
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
TP="$ROOT/third_party"

fetch_at() {   # <dir> <url> <sha> [<branch> <patch dir>]
  local dir="$1" url="$2" sha="$3" branch="${4:-}" patches="${5:-}"
  if [ -e "$dir" ]; then echo "exists, left alone: $dir"; return; fi
  echo "== $dir <- $url @ ${sha:0:8}"
  git init -q "$dir"
  git -C "$dir" remote add origin "$url"
  git -C "$dir" fetch -q --depth 1 origin "$sha"
  git -C "$dir" checkout -q -b "${branch:-pinned}" FETCH_HEAD
  if [ -n "$patches" ]; then
    git -C "$dir" -c user.name=build -c user.email=build@localhost am -q --committer-date-is-author-date "$patches"/*.patch
    echo "   applied $(ls "$patches"/*.patch | wc -l) patch(es)"
  fi
}

if [ -e "$TP/SDL" ]; then echo "exists, left alone: $TP/SDL"
else git clone -q --depth 1 --branch release-3.4.16 https://github.com/libsdl-org/SDL "$TP/SDL"; fi
fetch_at "$TP/vice-libretro" https://github.com/libretro/vice-libretro 9dba3735d988a857a596cabcc0281ad20bcc90e4 \
  llamasoft-vice "$TP/patches/vice-libretro"
fetch_at "$TP/atari800" https://github.com/libretro/libretro-atari800 87ed799f7c7f4366f4253169a1cddc7efb9ab80d
fetch_at "$TP/fuse-libretro" https://github.com/libretro/fuse-libretro e997e2bc32c888348f862f69f2c53babfedf7791 \
  llamasoft-fuse "$TP/patches/fuse-libretro"
fetch_at "$TP/grpp" https://github.com/Frogacuda/Gridrunner-Enhanced-Edition 5e7a8f985f40e3d7e49d42523eeb9a67818e49b3 \
  llamasoft-grpp "$TP/patches/grpp"
fetch_at "$TP/libretro-uae" https://github.com/libretro/libretro-uae f239f06419b39829881cd3b4d4511ea4a54df4a3
fetch_at "$TP/musashi" https://github.com/kstenerud/Musashi 313ebf1bd9f4d0d93341eb5ce21fd8a119e9dbdd
fetch_at "$TP/touchhle" https://github.com/jedeyesniv-art/MinotaurProjectRemastered-touchHLE 92fe9f2ae193155f996dac00f6d4588b645d7c95
fetch_at "$ROOT/reference/gridrunner" https://github.com/mwenge/gridrunner 4f6cb5db0dae1aebd6b161f0d1db8b96e27f1581
fetch_at "$ROOT/reference/matrix" https://github.com/mwenge/matrix 92812ea21800e45a710c4f6842abc42a5259c57f
fetch_at "$ROOT/reference/voidrunner" https://github.com/mwenge/voidrunner 6c0ba28c34a7f2747bdcd416ecd5ed49205b5baa
echo "done"
