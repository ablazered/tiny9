#!/bin/sh
# Packs the Neo Geo Pocket program as the WASM cart <out> (default build/web-carts/ngp.t9) from build/ngp/ngp.wasm (built when missing). The cart opens .ngp, .ngc and .ngpc files: a file of the user's becomes a data cart of it.
set -eu
cd "$(dirname "$0")/../../engine"
. tools/env.sh
OUT="${1:-build/web-carts/ngp.t9}"
[ -f build/ngp/ngp.wasm ] || sh ../emulators/ngp/build.sh build/ngp/ngp.wasm
[ -f build/ngp/ngp.wasm ] || exit 0
mkdir -p "$(dirname "$OUT")"
"$PY" tools/pack.py --type wasm --id ngp --shelf "Neo Geo Pocket" --name "Neo Geo Pocket" --screen-min 240x152 --opens "ngp ngc ngpc" --made-with "Neo Geo Pocket, own machine" --how "Pick a game from the list
Your own .ngp and .ngc files work too
START is the OPTION button of the console
MENU + LEFT or RIGHT changes the picture" --controls "dpad=move A=button A B=button B start=option" build/ngp/ngp.wasm "$OUT" > /dev/null
