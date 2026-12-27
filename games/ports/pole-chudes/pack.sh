#!/bin/sh
# packs Поле чудес into engine/build/carts/pole-chudes.t9 (the page build takes every cart there; PACK_GAMES=1 web/build.sh runs this)
set -eu
D="$(cd "$(dirname "$0")" && pwd)"; E="$D/../../../engine"
cd "$E"
sh tools/assemble.sh "$D" build/lua/pole-chudes.lua
mkdir -p build/carts
"${PY:-python3}" tools/pack.py --type lua --min-heap 460 --min-pool 237 --shelf DOS --cover "$D/icon.png" --cover-size 16x16 --cover-method thresh build/lua/pole-chudes.lua build/carts/pole-chudes.t9 > /dev/null
