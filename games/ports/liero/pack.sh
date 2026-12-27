#!/bin/sh
# packs Liero into engine/build/carts/liero.t9 (the page build takes every cart there; PACK_GAMES=1 web/build.sh runs this)
set -eu
D="$(cd "$(dirname "$0")" && pwd)"; E="$D/../../../engine"
cd "$E"
PARTS_SKIP='_lit\.lua$' sh tools/assemble.sh "$D" build/lua/liero.lua
mkdir -p build/carts
"${PY:-python3}" tools/pack.py --type lua --min-heap 510 --min-pool 185 --shelf DOS --cover "$D/icon.png" --cover-size 16x16 --cover-method thresh build/lua/liero.lua build/carts/liero.t9 > /dev/null
