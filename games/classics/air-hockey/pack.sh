#!/bin/sh
set -e
cd "$(dirname "$0")"
mkdir -p ../../../engine/build/carts out
# main.lua is minified to fit the 4 KB cart limit of the 128x64 boards.
python3 ../minify.py main.lua > out/main.min.lua
python3 ../../../engine/tools/pack.py '--type' 'lua' --id "$(python3 ../minify.py --field id main.lua)" --name "$(python3 ../minify.py --field name main.lua)" '--shelf' 'Classics' --screen-min "$(python3 ../minify.py --field screen main.lua | sed 's/^min //')" '--made-with' 'Tiny9 Lua' --how "$(python3 ../minify.py --field how main.lua)" --controls "$(python3 ../minify.py --field controls main.lua)" --cover icon.png --cover-size 16x16 --cover-method thresh out/main.min.lua ../../../engine/build/carts/air-hockey.t9 > /dev/null
# The song is a separate data cart to keep the game cart under 4 KB. The 128x64 boards play the game without music.
python3 ../../../engine/tools/pack.py --type data --target air-hockey --name "Air Hockey: Music" --blob-dir blobs ../../../engine/build/carts/air-hockey-music.t9 > /dev/null
