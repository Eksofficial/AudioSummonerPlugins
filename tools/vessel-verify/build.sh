#!/bin/bash
# Clean-ish build of Vessel.vst3 (and the host test, build-vessel/build/VesselHostTest_artefacts/Release/VesselHostTest) with warnings on, and a count of warnings in Vessel's own files and in the kit.
#   tools/vessel-verify/build.sh [--clean]            -> build-vessel/build/Vessel_artefacts/Release/VST3/Vessel.vst3
# FETCHCONTENT_SOURCE_DIR_JUCE=/path/to/JUCE uses a JUCE checkout you already have. On request only (it compiles JUCE: ~10-15 minutes).
set -e
REPO="$(cd "$(dirname "$0")/../.." && pwd)"; WORK="$REPO/build-vessel"
[ "$1" = "--clean" ] && rm -rf "$WORK"
mkdir -p "$WORK/src"
ln -sfn "$REPO/plugins" "$WORK/src/plugins"; ln -sfn "$REPO/Common" "$WORK/src/Common"; ln -sfn "$REPO/tools" "$WORK/src/tools"
cp "$REPO/tools/vessel-verify/CMakeLists.txt" "$WORK/src/CMakeLists.txt"
EXTRA=""; [ -n "$FETCHCONTENT_SOURCE_DIR_JUCE" ] && EXTRA="-DFETCHCONTENT_SOURCE_DIR_JUCE=$FETCHCONTENT_SOURCE_DIR_JUCE"
cmake -S "$WORK/src" -B "$WORK/build" -G Ninja -DCMAKE_BUILD_TYPE=Release $EXTRA > "$WORK/configure.log" 2>&1 || { tail -20 "$WORK/configure.log"; exit 1; }
cmake --build "$WORK/build" --target Vessel_VST3 VesselHostTest KitVerifyTest -j"$(nproc)" > "$WORK/build.log" 2>&1; RC=$?
tail -3 "$WORK/build.log"; grep -m5 " error " "$WORK/build.log"
echo "warnings in Vessel's own files: $(grep -c 'warning:' <(grep -A0 'plugins/alternative/Vessel/' "$WORK/build.log") || true)"
echo "warnings elsewhere (kit, JUCE): $(grep 'warning:' "$WORK/build.log" | grep -vc 'plugins/alternative/Vessel/' || true)"
[ $RC -eq 0 ] || { echo "BUILD FAILED"; exit 1; }
