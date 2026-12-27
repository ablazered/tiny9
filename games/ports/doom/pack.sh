#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
# Packs Doom: the program cart engine/build/carts/doom.t9 (WASM) and the data cart engine/build/carts/freedoom1.t9
# (freedoom1.wad cut to the maps of core.json by tools/trimwad.py, read in ranges with data_read, deflated in 8 KB blocks by pack.py --ranged: a read inflates the blocks it covers, and a lump has 6 KB on average).
set -eu
D="$(cd "$(dirname "$0")" && pwd)"; E="$D/../../../engine"; B="$E/build/doom"
sh "$D/build.sh" "$B/doom.wasm"
[ -f "$B/doom.wasm" ] || exit 0
cd "$E"
. tools/env.sh
"$PY" "$D/tools/fetch_src.py" --build "$B"
[ -f "$B/freedoom/freedoom1.wad" ] || exit 0
MAPS=$("$PY" -c "import json; print(*json.load(open('$D/core.json'))['data']['maps'])")
"$PY" "$D/tools/trimwad.py" "$B/freedoom/freedoom1.wad" "$B/src/doomgeneric" "$B/freedoom1-cut.wad" $MAPS > /dev/null
mkdir -p build/carts
"$PY" tools/pack.py --type wasm --id doom --name "Doom" --shelf DOS --cover "$D/icon.png" --cover-size 16x16 --cover-method thresh --screen 400x240 --min-heap 2624 \
    --made-with "doomgeneric, Freedoom" \
    --how "Fight through Freedoom's E1M1
Doors and switches: Y
Menu: START, choose with A or START, back with B
License: GPL version 2 or later
Source code: doom-source.tar.gz in Tiny9 releases" \
    --controls "up/down=move left/right=turn X+left/right=strafe A=fire B=run Y=use SELECT=next weapon Y+SELECT=pause Y+START=automap X+SELECT=gamma START=menu" \
    "$B/doom.wasm" "build/carts/doom.t9" > /dev/null
"$PY" tools/pack.py --type data --target doom --name "Freedoom: Phase 1" --ranged --block-kb 8 "$B/freedoom1-cut.wad" "build/carts/freedoom1.t9" > /dev/null
ls -l "build/carts/doom.t9" "build/carts/freedoom1.t9" | awk '{print "pack.sh: " $5 " bytes " $9}'
