#!/bin/sh
# pack.sh: packs Ballerburg into engine/build/carts/ballerburg.t9 (OUT: another file). The page build takes every cart there.
set -eu
cd "$(dirname "$0")"; E=../../../engine; O=${OUT:-$E/build/carts/ballerburg.t9}; mkdir -p "$(dirname "$O")"; sh build.sh
"${PY:-python3}" $E/tools/pack.py --type lua --cover icon.png --cover-size 16x16 --cover-method thresh out/ballerburg.lua "$O" > /dev/null
