#!/bin/bash
# Compile and run a plugin's kit scan:   tools/kit-verify/scan.sh batch1/Beastiary [golden|nan|click|all] [--golden FILE]
# or compare against the committed golden:   tools/kit-verify/scan.sh batch1/Beastiary check
set -e
REPO="$(cd "$(dirname "$0")/../.." && pwd)"; P="$1"; N="$(basename "$P")"; MODE="${2:-all}"; shift 2 2>/dev/null || shift $# ; OUT="${TMPDIR:-/tmp}/kit_scan_$N"
g++ -std=c++17 -O2 -pthread -isystem "$REPO/Common/Source/SummonerKit" -I "$REPO/plugins/$P/Source" -I "$REPO/tools/kit-verify" "$REPO/plugins/$P/tests/kit_scan.cpp" -o "$OUT"
if [ "$MODE" = check ]; then "$OUT" golden --golden "$OUT.golden" > /dev/null; python3 "$REPO/tools/vessel-verify/compare_render.py" "$REPO/plugins/$P/tests/golden/kit_golden.txt" "$OUT.golden"; else "$OUT" "$MODE" "$@"; fi
