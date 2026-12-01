#!/usr/bin/env bash
# Gridrunner iOS: puts the Minotaur Project Remastered build of it - touchHLE (the MPR fork, MPL-2.0) as one exe with
# the Gridrunner 1.2 IPA, its options and bezel built in (C:\Gridios build-single-exe.ps1) - in build/grios/, where the
# launcher starts it. Owner 2026-11-28: ship the exe with the IPA, and include the source: the fork's source at the
# commit the exe was built from is third_party/touchhle (tools/get_third_party.sh; the public mirror's commit 92fe9f2a
# = the private fork's abd25100, whose describe string the exe carries and this script checks).
# The exe holds the IPA: never in git. It writes its options, log and saves (touchHLE_sandbox) next to itself.
#   bash tools/get_grios.sh [path to Gridrunner.exe]   (default: the MPR play folder)
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SRC="${1:-/c/Gridios/Minotaur Project Remastered/MPR HLE Port/Gridrunner.exe}"
WANT="mpr-1.2-16-gabd25100"
if [ ! -f "$SRC" ]; then echo "not found: $SRC"; exit 1; fi
if ! grep -aq "$WANT" "$SRC"; then
  echo "warning: $SRC is not the $WANT build (third_party/touchhle is that one's source)"
fi
mkdir -p "$ROOT/build/grios"
cp "$SRC" "$ROOT/build/grios/Gridrunner.exe"
echo "build/grios/Gridrunner.exe <- $SRC"
