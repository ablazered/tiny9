#!/bin/sh
# pack.sh: packs FreeCell into engine/build/carts/freecell.t9 (OUT: another file). The page build takes every cart there.
set -eu
cd "$(dirname "$0")"; E=../../../engine; O=${OUT:-$E/build/carts/freecell.t9}; mkdir -p "$(dirname "$O")" out; sh build.sh
"${PY:-python3}" ../minify.py main.lua > out/main.min.lua
f() { "${PY:-python3}" ../minify.py --field "$1" main.lua; }
"${PY:-python3}" $E/tools/pack.py --type lua --id "$(f id)" --name "$(f name)" --shelf Classics --screen-min 240x168 --how "$(f how)" --controls "$(f controls)" --cover icon.png --cover-size 16x16 --cover-method thresh out/main.min.lua "$O" > /dev/null
