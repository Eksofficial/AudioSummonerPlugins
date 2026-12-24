#!/bin/sh
# Compares SpringaldMachine.h with the preview's engine (reference/engine.js). Needs node and g++.
cd "$(dirname "$0")" && D=$(mktemp -d) && node reference_render.js "$D" && g++ -std=c++17 -O2 -I ../Source -I ../../../../Common/Source/SummonerKit machine_reference.cpp -o "$D/ref" && "$D/ref" "$D"; R=$?; rm -rf "$D"; exit $R
