#!/bin/sh
# Packs the Game Boy program as the WASM cart <out> (default build/web-carts/gameboy.t9) from build/gameboy/gameboy.wasm (built when missing). Without the machine (not fetched) nothing is packed, exit 0.
# The cart opens .gb and .gbc files (a file of the user's becomes a data cart of this program); its notices carry Peanut-GB's license and source.
set -eu
cd "$(dirname "$0")/../../engine"
PY="${PY:-python3}"   # a Python with the ziglang module (pip install ziglang)
OUT="${1:-build/web-carts/gameboy.t9}"
[ -f build/gameboy/gameboy.wasm ] || sh ../emulators/gameboy/build.sh build/gameboy/gameboy.wasm
[ -f build/gameboy/gameboy.wasm ] || exit 0
mkdir -p "$(dirname "$OUT")"
"$PY" tools/pack.py --type wasm --id gameboy --shelf "Game Boy" --name "Game Boy" --screen-min 384x144 --hints --opens "gb gbc" --made-with "Game Boy, Peanut-GB machine" --how "Pick a game from the list
Your own .gb or .gbc file works too
Notices come first: A starts
MENU + LEFT or RIGHT changes the picture" --controls "dpad=move A=A B=B start=start select=select" build/gameboy/gameboy.wasm "$OUT" > /dev/null
