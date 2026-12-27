#!/bin/sh
set -e
# Joins the source parts into main.lua, because tiny9 check and pack take one file.
cd "$(dirname "$0")"
cat src/head.lua src/world.lua src/art.lua src/land.lua src/draw.lua src/game.lua src/states.lua > main.lua
