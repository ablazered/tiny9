#!/bin/sh
set -e
cd "$(dirname "$0")"
mkdir -p ../../../engine/build/carts
sh mk.sh > /dev/null
python3 ../../../engine/tools/pack.py --type lua --shelf Featured --min-pool 160 --min-heap 1400 --blob-dir blobs --cover icon.png --cover-size 16x16 --cover-method thresh game.lua ../../../engine/build/carts/isaac.t9 > /dev/null
