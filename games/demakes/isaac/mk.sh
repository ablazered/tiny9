#!/bin/sh
set -e
cd "$(dirname "$0")"
python3 art2blob.py >/dev/null
# Strip indentation and comment lines from the code, not the header: on ESP32-S3 a cart file holds at most 1216 KB of code and blobs
cat src/10_core.lua src/20_data.lua src/25_music.lua src/26_musmap.lua src/30_game.lua src/35_ai.lua src/45_play.lua src/40_draw.lua src/50_screens.lua | sed -e 's/^[ \t]*//' -e '/^--/d' -e '/^$/d' > game.body
cat src/00_head.lua game.body > game.lua && rm game.body
wc -c game.lua
python3 mktest.py
