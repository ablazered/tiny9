#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# pack.sh: builds the game and packs it into engine/build/carts/micropolis.t9 (OUT: another file). The page build takes every cart there.
set -eu
cd "$(dirname "$0")"; R=${ROOT:-../../..}; O=${OUT:-$R/engine/build/carts/micropolis.t9}
sh build.sh; mkdir -p "$(dirname "$O")"
"${PY:-python3}" "$R/engine/tools/pack.py" --type wasm --id micropolis --name "Micropolis" --shelf Featured --screen-min 240x168 --how "Homes, shops, industry
Road beside every building
Power plant and lines
Marks: no power, no road
R C I: what people want
The tax pays each year
License: GPL version 3 or later
Source: Tiny9 repository, games/ports/micropolis
Micropolis is a registered trademark of Micropolis Corporation (Micropolis GmbH) and is licensed here as a courtesy of the owner." \
    --controls "dpad=move a=build, hold to draw b=build menu x=bulldozer y=map start=city menu" --difficulty "easy hard" \
    --cover icon.png --cover-size 16x16 --cover-method thresh build/micropolis.wasm "$O" > /dev/null
