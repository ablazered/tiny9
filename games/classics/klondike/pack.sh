#!/bin/sh
set -e
# The page build takes every cart in engine/build/carts/.
cd "$(dirname "$0")"
mkdir -p ../../../engine/build/carts out
# Use --short because the 128x64 boards take carts of at most 4 KB.
python3 ../minify.py --short main.lua > out/main.min.lua
python3 ../../../engine/tools/pack.py '--type' 'lua' --id "$(python3 ../minify.py --field id main.lua)" --name "$(python3 ../minify.py --field name main.lua)" '--shelf' 'Classics' --screen-min '128x64' '--made-with' 'Tiny9 Lua' --how "$(python3 ../minify.py --field how main.lua)" --controls "$(python3 ../minify.py --field controls main.lua)" --cover art/cover.png --cover-size 16x16 --cover-method thresh out/main.min.lua ../../../engine/build/carts/klondike.t9 > /dev/null
