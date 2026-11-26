#!/bin/bash
# Draw every plugin's real editor to a PNG (Linux, no DAW, no audio), and report layout faults.
#   tools/screenshots/run.sh                    all plugins -> build-shots/png
#   tools/screenshots/run.sh Liturgy Farcall    only these
#   tools/screenshots/run.sh --install          also copy the PNGs to website/screens (then: node website/build.mjs)
#   --out DIR  where the PNGs go;  --page2 Name  also draw the second page of a plugin whose corner button opens one (default: Liturgy)
# Needs: cmake, ninja, g++, xvfb (Xvfb), and JUCE's Linux libraries (freetype, fontconfig, X11, Xrandr, Xinerama, Xcursor, ALSA, GL).
# Debian/Ubuntu: apt-get install ninja-build xvfb libfreetype-dev libfontconfig1-dev libx11-dev libxext-dev libxrandr-dev libxinerama-dev libxcursor-dev libasound2-dev libgl1-mesa-dev
# Only on request (it compiles JUCE once, a few minutes, then each plugin: about 15 minutes the first time, then only what changed).
# Set FETCHCONTENT_SOURCE_DIR_JUCE=/path/to/JUCE to use a JUCE checkout you already have instead of fetching one.
set -e
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="$REPO/build-shots"; OUT="$WORK/png"; INSTALL=0; PAGE2=Liturgy; NAMES=()
while [ $# -gt 0 ]; do
  case "$1" in
    --install) INSTALL=1 ;;
    --out) OUT="$2"; shift ;;
    --page2) PAGE2="$2"; shift ;;
    *) NAMES+=("$1") ;;
  esac
  shift
done
mkdir -p "$WORK/src" "$OUT"
ln -sfn "$REPO/plugins" "$WORK/src/plugins"
ln -sfn "$REPO/Common" "$WORK/src/Common"
ln -sf "$REPO/CMakeLists.txt" "$WORK/src/repo_CMakeLists.txt"
cp "$REPO/tools/screenshots/CMakeLists.txt" "$REPO/tools/screenshots/main.cpp" "$REPO/tools/screenshots/kitstyle.cpp" "$WORK/src/"
EXTRA=""; [ -n "$FETCHCONTENT_SOURCE_DIR_JUCE" ] && EXTRA="-DFETCHCONTENT_SOURCE_DIR_JUCE=$FETCHCONTENT_SOURCE_DIR_JUCE"
cmake -S "$WORK/src" -B "$WORK/build" -G Ninja $EXTRA >"$WORK/configure.log" 2>&1 || { tail -20 "$WORK/configure.log"; exit 1; }
if [ ${#NAMES[@]} -eq 0 ]; then TARGETS=all_shots; else TARGETS=""; for n in "${NAMES[@]}"; do TARGETS="$TARGETS shot_$n"; done; fi
ninja -C "$WORK/build" -j"$(nproc)" -k 0 $TARGETS 2>&1 | tail -3
if [ -z "$DISPLAY" ]; then (Xvfb :97 -screen 0 1920x1400x24 >/dev/null 2>&1 &); sleep 2; export DISPLAY=:97; fi
[ ${#NAMES[@]} -eq 0 ] && for exe in "$WORK"/build/shot_*; do NAMES+=("$(basename "$exe" | sed 's/^shot_//')"); done
FAULTS=0
for n in "${NAMES[@]}"; do
  exe="$WORK/build/shot_$n"; [ -x "$exe" ] || { echo "$n: no program (did it fail to build?)"; continue; }
  if [ "$n" = "$PAGE2" ]; then timeout 90 "$exe" "$OUT" "$n" page2 | tail -1; else timeout 90 "$exe" "$OUT" "$n" | tail -1; fi
  [ -f "$OUT/$n.png" ] || echo "$n: NO IMAGE"
done
echo "layout notes (a child outside its parent, or two siblings partly overlapping) are in $OUT/<Name>.faults.txt:"
cat "$OUT"/*.faults.txt 2>/dev/null | wc -l
if [ $INSTALL -eq 1 ]; then
  for n in "${NAMES[@]}"; do [ -f "$OUT/$n.png" ] && cp "$OUT/$n.png" "$REPO/website/screens/$n.png"; done
  [ -f "$OUT/${PAGE2}_page2.png" ] && cp "$OUT/${PAGE2}_page2.png" "$REPO/website/screens/${PAGE2}_page2.png"
  echo "copied to website/screens; now: NODE_PATH=\$(npm root -g) node website/build.mjs"
fi
