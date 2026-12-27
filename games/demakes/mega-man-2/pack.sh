#!/bin/sh
set -e
cd "$(dirname "$0")"
mkdir -p ../../../engine/build/carts
python3 tools/build.py --pack > /dev/null
cp mega-man-2.t9 ../../../engine/build/carts/
c=../../../engine/build/carts/mega-man-2.t9
python3 ../../../engine/tools/pack.py --add-cover --cover icon.png --cover-size 16x16 --cover-method thresh $c $c.new > /dev/null
mv $c.new $c
