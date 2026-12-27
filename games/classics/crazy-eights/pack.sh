#!/bin/sh
set -e
cd "$(dirname "$0")"
mkdir -p ../../../engine/build/carts out
# The 128x64 board takes carts of at most 4 KB, so main.lua is packed without comments and indentation.
python3 ../minify.py main.lua > out/main.min.lua
python3 ../../../engine/tools/pack.py '--type' 'lua' --id "$(python3 ../minify.py --field id main.lua)" --name "$(python3 ../minify.py --field name main.lua)" '--shelf' 'Classics' --screen-min '384x168' '--min-heap' '160' '--made-with' 'Tiny9 Lua' --how "$(python3 ../minify.py --field how main.lua)" --controls "$(python3 ../minify.py --field controls main.lua)" --cover icon.png --cover-size 16x16 --cover-method thresh out/main.min.lua ../../../engine/build/carts/crazy-eights.t9 > /dev/null
