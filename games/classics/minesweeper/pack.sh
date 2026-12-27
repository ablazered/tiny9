#!/bin/sh
set -e
# The page build includes every cart in engine/build/carts/.
cd "$(dirname "$0")"
mkdir -p ../../../engine/build/carts out
# main.lua is packed without comments and indentation: the 128x64 board takes carts of at most 4 KB.
python3 ../minify.py main.lua > out/main.min.lua
python3 ../../../engine/tools/pack.py '--type' 'lua' --id "$(python3 ../minify.py --field id main.lua)" --name "$(python3 ../minify.py --field name main.lua)" '--shelf' 'Classics' --screen-min '128x64' '--made-with' 'Tiny9 Lua' --how "$(python3 ../minify.py --field how main.lua)" --controls "$(python3 ../minify.py --field controls main.lua)" --cover icon.png --cover-size 16x16 --cover-method thresh out/main.min.lua ../../../engine/build/carts/minesweeper.t9 > /dev/null
