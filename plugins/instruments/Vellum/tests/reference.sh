#!/usr/bin/env bash
# Vellum's reference test: plays reference_script.txt through the prototype (reference/dsp.js, in node) and the
# C++ port on the same random numbers, and compares the two renders sample by sample at three sample rates.
# Run from the repo root: plugins/instruments/Vellum/tests/reference.sh   (needs g++ and node)
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"; root="$(cd "$here/../../../.." && pwd)"; out="$(mktemp -d)"
g++ -std=c++17 -O2 -I "$root/plugins/instruments/Vellum/Source" "$here/reference_render.cpp" -o "$out/render"
status=0
for sr in 44100 48000 96000; do
  node "$here/ref_render.js" "$sr" 12345 "$out/js_$sr.f32"
  "$out/render" "$here/reference_script.txt" "$sr" 12345 "$out/cpp_$sr.f32"
  node "$here/reference_compare.js" "$out/js_$sr.f32" "$out/cpp_$sr.f32" "$sr" || status=1
done
rm -rf "$out"; exit $status
