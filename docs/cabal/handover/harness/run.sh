#!/bin/sh
# The Cabal window in a Linux harness (real editor, real audio blocks, synthetic mouse): docs/cabal/handover/harness/run.sh <workdir>
# Same needs as tools/screenshots. Shots land in <workdir>/shots. The first configure builds JUCE (several minutes).
# A cleaned copy of the scratch script: it has not been run from this folder.
set -e
H=$(cd "$(dirname "$0")" && pwd); R=$(cd "$H/../../../.." && pwd); W=$(mkdir -p "${1:?work folder}" && cd "$1" && pwd)
mkdir -p "$W/src" "$W/shots"
for f in CMakeLists.txt main.cpp kitstyle.cpp hand.h cue.h; do cp "$H/$f" "$W/src/"; done
cp "$R/CMakeLists.txt" "$W/src/repo_CMakeLists.txt"
ln -sfn "$R/Common" "$W/src/Common"; ln -sfn "$R/plugins" "$W/src/plugins"
cmake -S "$W/src" -B "$W/build" -G Ninja
ninja -C "$W/build" shot_Cabal
Xvfb :141 -screen 0 1920x1400x24 >/dev/null 2>&1 & X=$!; sleep 1
export DISPLAY=:141; python3 "$H/atoms.py" 400 & A=$!; sleep 1
timeout 300 "$W/build/shot_Cabal" "$W/shots" main || echo "shot failed"
kill $A $X
