#!/bin/sh
# Packs the NES program as the WASM cart <out> (default build/web-carts/nes.t9) from build/nes/nes.wasm (built when missing). Without the machine (not fetched) nothing is packed, exit 0.
# The cart opens .nes files (a file of the user's becomes a data cart of this program); its notices carry the machine's license, source and changes.
set -eu
cd "$(dirname "$0")/../../engine"
PY="${PY:-python3}"   # a Python with the ziglang module (pip install ziglang)
OUT="${1:-build/web-carts/nes.t9}"
[ -f build/nes/nes.wasm ] || sh ../emulators/nes/build.sh build/nes/nes.wasm
[ -f build/nes/nes.wasm ] || exit 0
mkdir -p "$(dirname "$OUT")"
"$PY" tools/pack.py --type wasm --id nes --shelf "NES" --name "NES" --screen 400x228 --hints --opens "nes" --made-with "NES, PeakRacing/nes machine" --how "Pick a game from the list
Your own .nes file works too
Notices come first: A starts
MENU + LEFT or RIGHT changes the picture" --controls "dpad=move A=A B=B start=start select=select" build/nes/nes.wasm "$OUT" > /dev/null
