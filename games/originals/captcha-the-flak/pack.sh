#!/bin/sh
# pack.sh: pack main.lua twice, under the same id. The page build takes every cart of engine/build/carts/, so the launcher
# has one line for the game.
#   engine/build/carts/captcha-the-flak.t9          the whole game with its song (blobs/), for screens of 384x168 and more
#   engine/build/carts-128x64/captcha-the-flak.t9   the lines between "--[big" and "--big]" and the sounds left out: 4096 bytes
#                                                   at most, for the boards with a 128x64 screen
set -e
cd "$(dirname "$0")"; M=../../classics/minify.py; P=../../../engine/tools/pack.py; B=../../../engine/build
export PYTHONDONTWRITEBYTECODE=1
mkdir -p out $B/carts $B/carts-128x64
f() { python3 $M --field "$1" main.lua; }
python3 $M main.lua > out/main.min.lua
python3 - <<'P'
import re
s = open("main.lua").read(); s = re.sub(r"[ \t]*--\[big\n.*?--big\][^\n]*\n", "", s, flags=re.S)
s = re.sub(r"\n[ \t]*(function snd\(n\)[^\n]*|snd\([^\n]*\)|if [^\n]* then snd\([^\n]*\) end)(?=\n)", "", s)
assert "snd(" not in s, re.findall(r"[^\n]*snd\([^\n]*", s)
open("out/tiny.lua", "w").write(s)
P
python3 $M --short out/tiny.lua > out/tiny.min.lua
set -- --type lua --id "$(f id)" --name "$(f name)" --shelf Featured --controls "$(f controls)" --cover icon.png --cover-size 16x16 --cover-method thresh
python3 $P "$@" --screen-min 384x168 --how "$(f how)" --blob-dir blobs out/main.min.lua $B/carts/captcha-the-flak.t9 > /dev/null
python3 $P "$@" --screen 128x64 --how "$(f how | grep -v 'burst\|word')" out/tiny.min.lua $B/carts-128x64/captcha-the-flak.t9 > /dev/null
