#!/bin/sh
# chip_table.sh - estimated chip cost per frame of every built-in program over a scripted 600-frame run (tests/chip_bench.c).
# Needs the carts of `sh ../web/build.sh` and the game carts built into build/carts/. Prints tab-separated rows: program, median, mean, worst frame in us, the median frame's parts and the fps.
set -eu
cd "$(dirname "$0")/.."
export ZIG_GLOBAL_CACHE_DIR="$PWD/.zig-cache" ZIG_LOCAL_CACHE_DIR="$PWD/.zig-cache"
PY="${PY:-$PWD/../.venv/bin/python}"
CC="$PY -W ignore -m ziglang cc"
. tools/sources.sh
K=build/web-carts; G=build/carts
mkdir -p build
SRC="core/gfx.c core/shapes.c core/sprite.c core/text.c core/rand.c core/input.c core/sys.c core/audio.c"
OBJS="$(third_party_objs build/obj-native -O2) $(run_objs build/obj-native '-O2 -Wall -Wextra' -O2) $(launch_objs build/obj-native '-O2 -Wall -Wextra' -O2)"
$CC -std=c11 -O2 -Wall -Wextra -Werror -Icore $SRC $OBJS tests/chip_bench.c -lm -o build/chip_bench
STORE="chip8=$K/chip8.t9 snake=build/chip8/carts/snake.t9 pole-chudes=$G/pole-chudes.t9 liero=$G/liero.t9 lua-example=$K/lua-example.t9 c-example=$K/c-example.t9"
bench() { name=$1; [ "$2" = shell ] || [ -f "$3" ] || { echo "chip_table.sh: $3 is not built, $name is left out" >&2; return 0; }; shift; ./build/chip_bench "$name" "$@"; }
bench "Liero" cart $G/liero.t9 $STORE
bench "Lua Example" cart $K/lua-example.t9 $STORE
bench "C Example" cart $K/c-example.t9 $STORE
bench "CHIP-8 со Snake" cart build/chip8/carts/snake.t9 $STORE
bench "Launcher" shell $K/launcher.t9 $STORE
"$PY" tools/pack.py --type lua --id terrain-demo --name "Low flight" build/demos/terrain/main.lua build/demos/terrain/terrain.t9 > /dev/null
bench "Rogue" cart $G/rogue.t9 $STORE
for g in rogue pole-chudes; do bench "$g" cart $G/$g.t9 $STORE; done
bench "Полёт над луной (terrain)" cart build/demos/terrain/terrain.t9 $STORE
for g in pong tres crate-confusion laying-pipe oh-mummy poop-panic hangman lite-out night-raid; do bench "AB $g" cart build/arduboy/carts/ab-$g.t9 $STORE; done
