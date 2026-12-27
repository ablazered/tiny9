#!/bin/sh
set -e
# The page build includes every cart in engine/build/carts/.
cd "$(dirname "$0")"
mkdir -p ../../../engine/build/carts
sh build.sh > /dev/null
python3 ../../../engine/tools/pack.py --type lua --min-heap 1060 --min-pool 175 --shelf Featured --blob-dir blobs --cover icon.png --cover-size 16x16 --cover-method thresh main.lua ../../../engine/build/carts/sundial-isles.t9 > /dev/null
