#!/bin/sh
# Copies the Arduboy2 library (BSD, MLXXXp/Scott Allen) from ext/Arduboy2 into vendor/arduboy2 and applies the shim patches
# (tools/vendor_patch.py). Run once after cloning ext/ ; the result is committed with the module.
set -eu
cd "$(dirname "$0")/.."
S=ext/Arduboy2/src
D=vendor/arduboy2
mkdir -p $D
for f in Arduboy2.h Arduboy2.cpp Arduboy2Audio.h Arduboy2Audio.cpp Arduboy2Data.cpp Sprites.h SpritesB.h SpritesB.cpp SpritesCommon.h; do cp $S/$f $D/$f; done
cp ext/Arduboy2/LICENSE.txt $D/LICENSE.txt
python3 tools/vendor_patch.py $D
mkdir -p vendor/arduboytones
cp ext/ArduboyTones/src/ArduboyTonesPitches.h ext/ArduboyTones/LICENSE.txt vendor/arduboytones/
