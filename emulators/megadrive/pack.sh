#!/bin/sh
# Packs the Mega Drive program as the WASM cart <out> (default build/web-carts/megadrive.t9) from build/megadrive/megadrive.wasm (built when missing). The cart opens .md, .gen, .bin and .smd files: a file of the user's becomes a data cart of this program.
set -eu
cd "$(dirname "$0")/../../engine"
. tools/env.sh
OUT="${1:-build/web-carts/megadrive.t9}"
[ -f build/megadrive/megadrive.wasm ] || sh ../emulators/megadrive/build.sh build/megadrive/megadrive.wasm
mkdir -p "$(dirname "$OUT")"
"$PY" tools/pack.py --type wasm --id megadrive --shelf "Mega Drive" --name "Mega Drive" --screen-min 320x156 --opens "md gen bin smd" --made-with "Mega Drive (Genesis), Musashi 68000" --how "Pick a game from the list
Your own .md, .gen, .bin and .smd files work too
The buttons A B C are Y B A here
MENU + LEFT or RIGHT changes the picture" --controls "dpad=move Y=A B=B A=C start=start" build/megadrive/megadrive.wasm "$OUT" > /dev/null
