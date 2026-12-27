#!/bin/sh
set -e
cd "$(dirname "$0")"
{ cat src/00_head.lua; cat src/10_core.lua; sed "s/\bframe(/mkframe(/g" src/20_art.lua; cat src/25_music.lua data/rooms.lua src/30_world.lua src/40_hero.lua src/50_enemies.lua src/60_play.lua src/70_draw.lua src/80_meta.lua src/90_main.lua; } > game.lua
wc -c game.lua
