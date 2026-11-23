#!/bin/bash
# Records the seven animations of a plugin's real window (Linux, virtual display) and encodes a short clip.
#   tools/screenshots/record.sh Slumber Dwindling Corruption   -> build-shots/rec/<Name>.mp4 (+ .events.txt)
# Frames are drawn in the program (JUCE snapshots, with real time stamps), so the clip plays at the speed the window ran at.
# Needs what run.sh needs, plus ffmpeg. Slider drags cannot be done without a mouse: the program sets values (value tick, glide, rings, runes at the maximum), so detent flashes are not in the clips.
set -e
REPO="$(cd "$(dirname "$0")/../.." && pwd)"; WORK="$REPO/build-shots"; OUT="$WORK/rec"; mkdir -p "$OUT"
bash "$REPO/tools/screenshots/run.sh" "$@" >/dev/null 2>&1 || true
if [ -z "$DISPLAY" ]; then (Xvfb :97 -screen 0 1920x1400x24 >/dev/null 2>&1 &); sleep 2; export DISPLAY=:97; fi
for n in "$@"; do  # (SHOT_GRIMOIRE=1: a standalone in its Grimoire style)
  timeout 120 "$WORK/build/shot_$n" "$OUT" "$n" record | tail -1
  d="$OUT/${n}_rec"; [ -f "$d/times.txt" ] || continue
  # an ffconcat file with the real time of every frame
  { echo "ffconcat version 1.0"; i=0; prev=""; while read -r t; do if [ -n "$prev" ]; then echo "duration $(awk -v a="$prev" -v b="$t" 'BEGIN{printf "%.3f", b-a}')"; fi; echo "file f$(printf %04d $i).jpg"; prev=$t; i=$((i+1)); done < "$d/times.txt"; echo "duration 0.1"; } > "$d/list.txt"
  ffmpeg -y -loglevel error -f concat -safe 0 -i "$d/list.txt" -vf "fps=20,scale=trunc(iw/2)*2:trunc(ih/2)*2" -c:v libx264 -preset slow -crf 30 -pix_fmt yuv420p -movflags +faststart "$OUT/$n.mp4"
  cp "$d/events.txt" "$OUT/$n.events.txt"
  ls -la "$OUT/$n.mp4" | awk '{print $5, $9}'
done
