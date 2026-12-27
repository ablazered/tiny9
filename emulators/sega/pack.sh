#!/bin/sh
# Packs the Sega program as the WASM cart <out> (default build/web-carts/sega.t9) from build/sega/sega.wasm (built when missing). The cart opens .sms, .gg and .sg files: a file of the user's becomes a data cart of this program.
set -eu
cd "$(dirname "$0")/../../engine"
. tools/env.sh
OUT="${1:-build/web-carts/sega.t9}"
[ -f build/sega/sega.wasm ] || sh ../emulators/sega/build.sh build/sega/sega.wasm
mkdir -p "$(dirname "$OUT")"
"$PY" tools/pack.py --type wasm --id sega --shelf "Master System" --name "Master System" --screen-min 256x156 --opens "sms gg sg" --made-with "Master System, Game Gear, SG-1000" --how "Pick a game from the list
Your own .sms, .gg and .sg files work too
START is the PAUSE button of the console
MENU + LEFT or RIGHT changes the picture" --controls "dpad=move A=button 2 B=button 1 start=pause" build/sega/sega.wasm "$OUT" > /dev/null
