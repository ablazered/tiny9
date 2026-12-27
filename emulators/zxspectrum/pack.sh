#!/bin/sh
# Packs the ZX Spectrum program as the WASM cart <out> (default build/web-carts/zxspectrum.t9) from build/zxspectrum/zxspectrum.wasm.
set -eu
cd "$(dirname "$0")/../../engine"
PY="${PY:-python3}"   # Python interpreter with the ziglang module (pip install ziglang)
OUT="${1:-build/web-carts/zxspectrum.t9}"
[ -f build/zxspectrum/zxspectrum.wasm ] || sh ../emulators/zxspectrum/build.sh build/zxspectrum/zxspectrum.wasm
mkdir -p "$(dirname "$OUT")"
"$PY" tools/pack.py --type wasm --id zxspectrum --shelf "ZX Spectrum" --name "ZX Spectrum" --screen 400x228 --hints --opens "tap z80 sna" --made-with "48K ROM (c) Amstrad, redistribution permitted" --how "Pick a game from the list
Each game is its own cartridge
Your own .tap .z80 .sna files open here
Select opens the on-screen keyboard" --controls "dpad=move A=fire B=second key start=enter select=keyboard" build/zxspectrum/zxspectrum.wasm "$OUT" > /dev/null
