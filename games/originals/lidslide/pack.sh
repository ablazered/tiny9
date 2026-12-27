#!/bin/sh
set -e
cd "$(dirname "$0")"
. ./game.conf
mkdir -p ../../../engine/build/carts out
sh build.sh
python3 ../../../engine/tools/pack.py --type lua --shelf Featured --blob-dir blobs --cover icon.png --cover-size 16x16 --cover-method thresh main.lua ../../../engine/build/carts/$ID.t9 > /dev/null
