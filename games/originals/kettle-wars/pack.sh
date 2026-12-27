#!/bin/sh
# pack.sh: builds the game and packs it into engine/build/carts/kettle-wars.t9 (OUT: another file). The page build takes every cart there.
set -eu
cd "$(dirname "$0")"; R=${ROOT:-../../..}; O=${OUT:-$R/engine/build/carts/kettle-wars.t9}
sh build.sh; mkdir -p "$(dirname "$O")"
python3 "$R/engine/tools/pack.py" --type wasm --id kettle-wars --name "Kettle Wars" --shelf Featured --screen-min 384x168 --how "Ⓐ hold: boil
Ⓐ release: spit
Too long: it boils over
▲▼ aim
Water digs and floods
Dry earth holds a kettle
First to three cups" --controls "a=hold to boil, release to spit up/down=aim b=two players on the title" \
    --cover icon.png --cover-size 16x16 --cover-method thresh build/kettle-wars.wasm "$O" > /dev/null
