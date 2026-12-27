#!/bin/sh
# Packs the CHIP-8 program as the WASM cart <out> (default build/web-carts/chip8.t9) from build/chip8/chip8.wasm: the cart the page, the launcher and `tiny9` open CHIP-8 ROM carts with.
set -eu
cd "$(dirname "$0")/../../engine"
PY="${PY:-$PWD/../.venv/bin/python}"
OUT="${1:-build/web-carts/chip8.t9}"
[ -f build/chip8/chip8.wasm ] || sh ../emulators/chip8/build.sh build/chip8/chip8.wasm
mkdir -p "$(dirname "$OUT")"
"$PY" tools/pack.py --type wasm --id chip8 --shelf "CHIP-8" --name "CHIP-8" --screen-min 256x168 --opens "ch8 sc8 xo8" --how "Pick a game from the list
Each game is its own cartridge
Each game has its own help" --controls "dpad=move A=action B=second action start=pause select=start the game again" build/chip8/chip8.wasm "$OUT" > /dev/null
