#!/bin/bash
# Draw every popup, settings drawer and secondary tab of the plugins: clicks each button of the main window (and, one level down, each
# button that appears), draws what changed, and any popup or menu that opened. Needs the shot programs (tools/screenshots/run.sh first).
#   tools/screenshots/run-popups.sh              all plugins -> build-shots/popups/<Name>/<path>_<label>.png
#   tools/screenshots/run-popups.sh Vessel Lich  only these
# Limits: only juce::Buttons are clicked (a picture or tile that takes mouse clicks itself is not); buttons that toggle a switch are
# skipped; a native file dialog cannot be drawn. Each click runs in a fresh editor, with a 25 s timeout.
set -u
REPO="$(cd "$(dirname "$0")/../.." && pwd)"; WORK="$REPO/build-shots"; OUT="$WORK/popups"; mkdir -p "$OUT"
[ -z "${DISPLAY:-}" ] && { (Xvfb :97 -screen 0 1920x1400x24 >/dev/null 2>&1 &); sleep 2; export DISPLAY=:97; }
NAMES=("$@"); [ ${#NAMES[@]} -eq 0 ] && for exe in "$WORK"/build/shot_*; do NAMES+=("$(basename "$exe" | sed 's/^shot_//')"); done
for n in "${NAMES[@]}"; do
  exe="$WORK/build/shot_$n"; [ -x "$exe" ] || continue
  rm -rf "$OUT/$n"; mkdir -p "$OUT/$n"
  JOBS=$(mktemp)
  timeout 25 "$exe" "$OUT" "$n" list 2>/dev/null | cut -f1 | grep -E '^[0-9]+$' > "$JOBS.l1"
  while read -r i; do
    echo "$i" >> "$JOBS"
    timeout 25 "$exe" "$OUT" "$n" "list:$i" 2>/dev/null | cut -f1 | grep -E '^[0-9]+\.[0-9]+$' >> "$JOBS"
  done < "$JOBS.l1"
  xargs -a "$JOBS" -P4 -I{} sh -c "timeout 25 '$exe' '$OUT' '$n' click:{} 2>/dev/null | tail -1" | grep -c SHOT | sed "s/^/$n: popups drawn: /"
  rm -f "$JOBS" "$JOBS.l1"
done
