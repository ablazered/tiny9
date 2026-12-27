#!/bin/sh
# The main screens of Rogue on the four boards (out/scr/BOARD/*.png) and their sheet (out/scr/sheet.png), from the packed cart: the start of a game
# (FIXED_SEED is not set, so the dungeon is the one of the tool's fixed seed), the command menu (B), the inventory (X), and the map after a walk with the pad held.
# usage: sh games/ports/rogue/tools/screens.sh   (after pack.sh)
set -eu
D="$(cd "$(dirname "$0")/.." && pwd)"; E="$D/../../../engine"; T="${TINY9:-$E/../cli/dist/tiny9-linux-x86_64}"
CART="$E/build/carts/rogue.t9"
for b in esp32s3-ls027b7dh01-400x240 esp32s3-st7305-400x300 esp32s3-st7305-384x168; do
    O="$D/out/scr/$b"; mkdir -p "$O"
    "$T" -c "board $b; load $CART; run 60; shot $O/1-start.png
             press b 1; run 6; press down 1; run 3; press down 1; run 3; shot $O/3-menu.png; press b 1; run 6
             press x 1; run 6; shot $O/4-inventory.png; press a 1; run 6
             press left 40; press down 40; press left 60; press up 30; press right 90; run 10; shot $O/5-walk.png; log" > "$O/run.txt" 2>&1
    grep -q "error" "$O/run.txt" && { echo "rogue screens: an error on $b"; grep error "$O/run.txt"; exit 1; } || true
done
python3 "$D/../sheet.py" "$D" "$CART" 1-start 3-menu 4-inventory 5-walk
