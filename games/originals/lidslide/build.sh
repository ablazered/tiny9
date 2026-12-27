#!/bin/sh
# build.sh: main.lua = the parts of src/ in order (one file for tiny9 check and pack), with the name and id of
# game.conf written in
cd "$(dirname "$0")"
. ./game.conf
cat src/head.lua src/ranges.lua src/look.lua src/crow.lua src/terrain.lua src/meta.lua src/ride.lua src/draw.lua src/cover.lua src/title.lua src/states.lua \
  | sed "s/@NAME@/$NAME/g; s/@ID@/$ID/g" > main.lua
