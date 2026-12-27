#!/bin/sh
# The main screens of Liero on the four boards (out/scr/BOARD/*.png) and their sheet (out/scr/sheet.png), from the packed cart: the title, the weapon
# availability menu, the weapon selection, play (a few shots fired), and the result screen. The program is the one pack.sh assembled
# (build/lua/liero.lua) with one line appended that makes its state table global (LIERO_GM), so the script can end the game (the CPU worm's lives to 0).
# usage: sh games/ports/liero/tools/screens.sh   (after pack.sh)
set -eu
D="$(cd "$(dirname "$0")/.." && pwd)"; E="$D/../../../engine"; T="${TINY9:-$E/../cli/dist/tiny9-linux-x86_64}"
CART="$E/build/carts/liero.t9"
PROG="$D/out/screens.lua"
mkdir -p "$D/out"; { cat "$E/build/lua/liero.lua"; echo "LIERO_GM = Gm"; } > "$PROG"
for b in esp32s3-ls027b7dh01-400x240 esp32s3-st7305-400x300 esp32s3-st7305-384x168; do
    O="$D/out/scr/$b"; mkdir -p "$O"
    "$T" -c "board $b; load $PROG; run 200; shot $O/1-title.png
             press up 1; run 3; press a 1; run 5; press down 1; run 3; shot $O/2-weapons.png; press b 1; run 5; press down 1; run 3
             press start 1; run 5; press down 1; run 3; shot $O/3-select.png; press start 1; run 120
             press right 20; press a 2; run 10; press up 8; press a 2; run 6; shot $O/4-play.png
             poke LIERO_GM.worms[2].lives 0; run 400; peek LIERO_GM.state; shot $O/5-over.png; log" > "$O/run.txt" 2>&1
    grep -q "error" "$O/run.txt" && { echo "liero screens: an error on $b"; grep error "$O/run.txt"; exit 1; } || true
done
python3 "$D/../sheet.py" "$D" "$CART" 1-title 2-weapons 3-select 4-play 5-over
