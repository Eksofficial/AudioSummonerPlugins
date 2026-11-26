#!/bin/bash
# Compile and run the kit scan of every plugin that has plugins/<group>/<Name>/tests/kit_scan.cpp (4 compiles at a time, scans one after another),
# write each golden to its tests/golden/kit_golden.txt and the scan text to $OUT/<Name>.scan.txt:   tools/kit-verify/scan_all.sh [OUTDIR] [Name ...]
REPO="$(cd "$(dirname "$0")/../.." && pwd)"; OUT="${1:-/tmp/kit_scan_all}"; shift; mkdir -p "$OUT"; cd "$OUT"
NAMES="$*"; [ -z "$NAMES" ] && NAMES=$(for f in "$REPO"/plugins/*/*/tests/kit_scan.cpp; do basename "$(dirname "$(dirname "$f")")"; done)
for n in $NAMES; do d=$(ls -d "$REPO"/plugins/*/$n); ( s=$(date +%s.%N); g++ -std=c++17 -O2 -pthread -isystem "$REPO/Common/Source/SummonerKit" -I "$d/Source" -I "$REPO/tools/kit-verify" "$d/tests/kit_scan.cpp" -o $n > $n.cc.log 2>&1 && echo "$(echo "$(date +%s.%N)-$s"|bc|cut -c1-5)" > $n.ctime || echo "$n COMPILE FAILED (see $OUT/$n.cc.log)" ) & if (( $(jobs -r | wc -l) >= 4 )); then wait -n; fi; done; wait
for n in $NAMES; do d=$(ls -d "$REPO"/plugins/*/$n); mkdir -p "$d/tests/golden"; s=$(date +%s.%N); ./$n all --golden "$d/tests/golden/kit_golden.txt" > $n.scan.txt 2>&1; echo "$(echo "$(date +%s.%N)-$s"|bc|cut -c1-5)" > $n.stime; done
