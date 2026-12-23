#!/bin/sh
# Compares DeadfallMachine.h with the browser preview's engine (reference/engine.js). Needs node and g++.
cd "$(dirname "$0")" && D=$(mktemp -d) && node reference_render.js "$D" && g++ -std=c++17 -O2 -I ../Source machine_reference.cpp -o "$D/ref" && "$D/ref" "$D"; R=$?; rm -rf "$D"; exit $R
