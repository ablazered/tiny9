#!/bin/sh
# pack.sh: packs Vlak into engine/build/carts/vlak.t9 (OUT: another file). The page build takes every cart there.
set -eu
cd "$(dirname "$0")"; E=../../../engine; O=${OUT:-$E/build/carts/vlak.t9}; mkdir -p "$(dirname "$O")"
"${PY:-python3}" $E/tools/pack.py --type lua --blob-dir data --cover icon.png --cover-size 16x16 --cover-method thresh main.lua "$O" > /dev/null
