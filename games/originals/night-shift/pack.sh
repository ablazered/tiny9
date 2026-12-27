#!/bin/sh
# pack.sh: builds the game and packs its two carts into engine/build/carts (OUT: another folder): night-shift.t9, the program, and night-shift-city.t9, the city that it reads. The page build takes every cart there.
# --compiled: a browser compiles the program, a board needs its machine code (engine/aot/README.md)
set -eu
cd "$(dirname "$0")"; . ./name.sh; R=${ROOT:-../../..}; O=${OUT:-$R/engine/build/carts}
sh build.sh; mkdir -p "$O"
python3 "$R/engine/tools/pack.py" --type wasm --compiled --id $ID --name "$NAME" --shelf Featured --screen-min 240x168 --how "Ⓐ gas
Ⓑ brake, back
Ⓧ nitro  Ⓨ hand brake
START pause
Beat six rivals" --controls "a=gas b=brake x=nitro y=hand brake start=pause up/down=gears left/right=steer" \
    --cover icon.png --cover-size 16x16 --cover-method thresh build/$ID.wasm "$O/$ID.t9" > /dev/null
python3 "$R/engine/tools/pack.py" --type data --target $ID --name "$NAME: City" --ranged --no-compress data/city.dat "$O/$ID-city.t9" > /dev/null
