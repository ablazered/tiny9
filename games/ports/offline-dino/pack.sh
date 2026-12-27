#!/bin/sh
# pack.sh: packs Offline Dino into engine/build/carts/offline-dino.t9 (every screen from 240x160) and engine/build/carts-128x64/offline-dino.t9 (one player, half size
# art, at most 4 KB: the cart of the 128x64 boards). OUT: another folder than engine/build. The page build takes every cart of engine/build/carts.
set -eu
cd "$(dirname "$0")"; E=../../../engine; M=../../classics/minify.py; P=${PY:-python3}; O=${OUT:-$E/build}; mkdir -p out "$O/carts" "$O/carts-128x64"
head=$(grep -n '^-- screen:' main.lua | cut -d: -f1)
join() { sed -n "1,${head}p" main.lua; cat "$1"; sed "1,${head}d" main.lua; }
join art.lua > out/offline-dino.lua
# the small cart: without the lines that only the large screens need, with the --SMALL lines in their place and short names of the table fields
join art_small.lua | sed -e '/--BIG$/d' -e 's/^--SMALL //' | "$P" -c '
import re, sys
s = sys.stdin.read()
for i, n in enumerate("jump duck dead landed next home drop high prev pic gap box off".split()): s = re.sub(r"(?<=[\w\]]\.)%s\b|\b%s(?= = [^=\n]*[,}])" % (n, n), "ABCDEFGHIJKLM"[i], s)
sys.stdout.write(s)' > out/small.lua
"$P" $M out/offline-dino.lua > out/offline-dino.min.lua
"$P" $M --short out/small.lua > out/small.min.lua
how=$("$P" $M --field how main.lua); controls=$("$P" $M --field controls main.lua)
pack() { "$P" $E/tools/pack.py --type lua --id offline-dino --name "Offline Dino" --shelf Classics --controls "$controls" "$@" > /dev/null; }
pack --screen-min 240x160 --how "$how" --cover icon.png --cover-size 16x16 --cover-method thresh out/offline-dino.min.lua "$O/carts/offline-dino.t9"
pack --screen-min 128x64 --how "$(echo "$how" | grep -v "2 players")" out/small.min.lua "$O/carts-128x64/offline-dino.t9"
size=$(wc -c < "$O/carts-128x64/offline-dino.t9"); [ "$size" -le 4096 ] || { echo "pack.sh: the 128x64 cart has $size bytes, the boards take at most 4096"; exit 1; }
