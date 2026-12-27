#!/bin/sh
# Packs the music player as the WASM cart <out> (default build/web-carts/music.t9) from build/music/music.wasm (built when missing): the cart the page, the launcher
# and `tiny9` open MOD, XM and S3M files with, and the program of the module carts of tools/music_build.py.
set -eu
cd "$(dirname "$0")/../../engine"
PY="${PY:-$PWD/../.venv/bin/python}"
OUT="${1:-build/web-carts/music.t9}"
[ -f build/music/music.wasm ] || sh ../emulators/music/build.sh build/music/music.wasm
mkdir -p "$(dirname "$OUT")"
"$PY" tools/pack.py --type wasm --id music --shelf "Music" --name "Music" --hints --opens "mod xm s3m" --made-with "Tiny9, the engine's module player (ibxm)" --how "Pick a module from the list
Your own .mod, .xm or .s3m file works too
The pattern view shows what is heard now" --controls "A=stop or play left/right=module before or after up/down=channels B=back" build/music/music.wasm "$OUT" > /dev/null
