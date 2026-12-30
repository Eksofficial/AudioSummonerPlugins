#!/bin/bash
# plugins/instruments/tests/preset_pattern_test.sh [Name ...]     after: tools/screenshots/run.sh Deadfall Caltrop Springald Testudo Palisade
# Compiles preset_pattern_test.cpp for each machine against the harness's objects and runs it (own presets go to a folder of its own, not yours).
#   SONGS_FROM=/path/to/another/checkout   also prints what every song leaves with this code and with that one, and compares them
R="$(cd "$(dirname "$0")/../../.." && pwd)"; B="$R/build-shots/build"; O="${TMPDIR:-/tmp}/preset-pattern-test"; mkdir -p "$O"
[ $# -eq 0 ] && set -- Deadfall Caltrop Springald Testudo Palisade
[ -z "$DISPLAY" ] && { (Xvfb :96 -screen 0 1600x1200x24 >/dev/null 2>&1 &); export DISPLAY=:96; sleep 1; }
ns() { case $1 in Deadfall) echo dfl;; Caltrop) echo clt;; Springald) echo spr;; Testudo) echo tst;; Palisade) echo pal;; esac; }
one() {
  local n=$1 c l; cd "$B" || return 1
  c=$(ninja -t commands "$n" | grep "/${n}Processor.cpp$" | head -1 | sed 's/ -MD .*//; s/ -O3//'); l=$(ninja -t commands "shot_$n" | tail -1 | sed 's/^: && //; s/ && :$//; s# CMakeFiles/main_obj.dir/main.cpp.o##')
  $c -DJUCE_MODAL_LOOPS_PERMITTED=1 -DMACHINE="$n" -DNS="$(ns "$n")" -I"$R/plugins/instruments/$n/Source" -c "$R/plugins/instruments/tests/preset_pattern_test.cpp" -o "$O/$n.o" && $(echo "$l" | sed "s# -o shot_$n# $O/$n.o -o $O/$n#") || { echo "$n: did not build"; return 1; }
  mkdir -p "$O/home-$n"; HOME="$O/home-$n" XDG_CONFIG_HOME="$O/home-$n/.config" timeout 170 "$O/$n" || echo "$n: exit $?"
  [ -z "$SONGS_FROM" ] && return
  local s o=$(echo "$l" | tr ' ' '\n' | grep -v "CMakeFiles/$n.dir/" | tr '\n' ' ')
  for s in "$R" "$SONGS_FROM"; do
    local t="$O/$n-songs-$(echo "$s" | md5sum | cut -c1-6)"
    $(echo "$c" | sed "s#$R/build-shots/src/#$s/#g") -DSONGS -DJUCE_MODAL_LOOPS_PERMITTED=1 -DMACHINE="$n" -DNS="$(ns "$n")" -I"$s/plugins/instruments/$n/Source" -c "$R/plugins/instruments/tests/preset_pattern_test.cpp" -o "$t.o" && $(echo "$o" | sed "s# -o shot_$n# $t.o -o $t#") && HOME="$O/home-$n" XDG_CONFIG_HOME="$O/home-$n/.config" "$t" > "$t.txt"; set -- "$@" "$t.txt"
  done
  [ -s "$2" ] && cmp "$2" "$3" && echo "  $n: all songs as in $SONGS_FROM ($(grep -c . "$2") lines)"
}
for n in "$@"; do one "$n" > "$O/$n.log" 2>&1 & done; wait
for n in "$@"; do cat "$O/$n.log"; done
