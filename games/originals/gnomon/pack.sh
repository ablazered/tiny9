#!/bin/sh
set -e
cd "$(dirname "$0")"
mkdir -p ../../../engine/build/carts
sh build.sh
python3 ../../../engine/tools/pack.py --type lua --shelf Featured --blob-dir blobs --cover icon.png --cover-size 16x16 --cover-method thresh main.lua ../../../engine/build/carts/gnomon.t9 > /dev/null
