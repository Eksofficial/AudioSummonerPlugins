#!/bin/sh
# Every check of Testudo's engine: sh run.sh [part]. Needs g++ (and node for the comparison with the preview: reference.sh).
cd "$(dirname "$0")" && T=$(mktemp) && g++ -std=c++17 -O2 -I ../../../../Common/Source/SummonerKit -I ../Source testudo_test.cpp -o "$T" && "$T" "$@"; R=$?; rm -f "$T"; exit $R
