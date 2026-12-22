#!/bin/bash
# Builds and runs link_test.cpp with the objects of the screenshot build (tools/screenshots/run.sh Masonry Hollow, once, makes that folder).
set -e
here="$(cd "$(dirname "$0")" && pwd)"; repo="$(cd "$here/../../../.." && pwd)"
build="$repo/build-shots/build"; out="$(mktemp -d)"; trap 'rm -rf "$out"' EXIT
[ -f "$build/build.ninja" ] || { echo "first: tools/screenshots/run.sh Masonry Hollow"; exit 1; }
cd "$build"; ninja Masonry Hollow | tail -1
# both plugins call their factory createPluginFilter_plugin(): give each its own name
for p in Masonry Hollow; do
  i=0
  for f in $(find "CMakeFiles/$p.dir" -name '*.o' | grep -v kitstyle); do
    objcopy --redefine-sym "_Z25createPluginFilter_pluginv=_Z3mk${p:0:1}v" "$f" "$out/$p$i.o"; i=$((i + 1))
  done
done
cc="$(ninja -t commands Hollow | grep HollowProcessor.cpp | sed -E 's# -o [^ ]+##; s# -c [^ ]+##; s#-MF [^ ]+##; s#-MT [^ ]+##; s#-MD##; s#-DcreatePluginFilter=[^ ]+##')"
eval "$cc -I$repo/plugins/standalones/Masonry/Source -I$repo/plugins/standalones/Hollow/Source -c $here/link_test.cpp -o $out/test.o"
ld="$(ninja -t commands shot_Masonry | tail -1 | sed -E "s#CMakeFiles/main_obj.dir/main.cpp.o#$out/test.o $(echo $out/Hollow?.o $out/Masonry?.o)#; s#CMakeFiles/Masonry.dir/plugins[^ ]+\.o##g; s#-o shot_Masonry#-o $out/test#")"
eval "$ld"
HOME="$out" "$out/test"   # (its own home: the user's linked rooms are left alone)
