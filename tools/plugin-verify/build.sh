#!/bin/bash
# Build the VST3 and the host test of one or more kit plugins:   tools/plugin-verify/build.sh Beastiary Farcall
# -> build-verify/build/<Name>_artefacts/Release/VST3/<Name>.vst3 and build-verify/build/HostTest_<Name>_artefacts/Release/HostTest_<Name>
# NOHOST=1 builds only the VST3s (half the time). FETCHCONTENT_SOURCE_DIR_JUCE=/path/to/JUCE uses a JUCE checkout you already have. Prints the build time. On request only (JUCE compiles, a few minutes).
set -e
REPO="$(cd "$(dirname "$0")/../.." && pwd)"; WORK="$REPO/build-verify"; PL="$*"; [ -z "$PL" ] && { echo "usage: build.sh Plugin [Plugin ...]"; exit 1; }
mkdir -p "$WORK/src"; ln -sfn "$REPO/plugins" "$WORK/src/plugins"; ln -sfn "$REPO/Common" "$WORK/src/Common"; ln -sfn "$REPO/tools" "$WORK/src/tools"
cp "$REPO/tools/plugin-verify/CMakeLists.txt" "$WORK/src/CMakeLists.txt"
EXTRA=""; [ -n "$FETCHCONTENT_SOURCE_DIR_JUCE" ] && EXTRA="-DFETCHCONTENT_SOURCE_DIR_JUCE=$FETCHCONTENT_SOURCE_DIR_JUCE"
RC=0; T0=$(date +%s)
cmake -S "$WORK/src" -B "$WORK/build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DPLUGINS="${PL// /;}" $EXTRA > "$WORK/configure.log" 2>&1 || { tail -20 "$WORK/configure.log"; exit 1; }
TARGETS=""; for p in $PL; do TARGETS="$TARGETS ${p}_VST3"; [ -z "$NOHOST" ] && TARGETS="$TARGETS HostTest_${p}"; done
cmake --build "$WORK/build" --target $TARGETS -j"$(nproc)" > "$WORK/build.log" 2>&1 || RC=$?
grep -m5 " error " "$WORK/build.log" || true; tail -2 "$WORK/build.log"
for p in $PL; do echo "$p: warnings in its own files: $(grep 'warning:' "$WORK/build.log" | grep -c "plugins/[a-z0-9]*/$p/" || true)"; done
echo "build time: $(( $(date +%s) - T0 )) s"; [ $RC -eq 0 ] || { echo "BUILD FAILED"; exit 1; }
