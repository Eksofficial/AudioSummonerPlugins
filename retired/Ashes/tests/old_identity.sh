#!/bin/bash
# With Afterimage off, Ashes must play exactly what it played before it had one (0.5.3, commit 5991b39): bit for bit.
# Run from the repository's root; needs that commit in the clone. About 40 s.
set -e
W=$(mktemp -d); mkdir "$W/old"; D=plugins/instruments/Ashes; N=retired/Ashes   # D: where it was in the old commit
for f in AshesDsp.h AshesEngine.h AshesAnalysis.h AshesParams.h; do git show 5991b39:$D/Source/$f > "$W/old/$f"; done
g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I "$W/old" $N/tests/ashes_dump.cpp -o "$W/a" &
g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I $N/Source $N/tests/ashes_dump.cpp -o "$W/b"; wait
"$W/a" > "$W/a.txt" & "$W/b" > "$W/b.txt"; wait
if cmp -s "$W/a.txt" "$W/b.txt"; then echo "identical: $(wc -l < "$W/a.txt") renders"; else echo "DIFFERENT"; diff "$W/a.txt" "$W/b.txt" | head; exit 1; fi
rm -r "$W"
