#!/bin/sh
# gfx_show.sh - draws tests/gfx_show.lua headless (tests/p8_run.c) and writes build/verify/graphics.png (400x240 at 2x): the contact sheet of the graphics primitives.
set -eu
cd "$(dirname "$0")/.."
export ZIG_GLOBAL_CACHE_DIR="$PWD/.zig-cache" ZIG_LOCAL_CACHE_DIR="$PWD/.zig-cache"
PY="${PY:-$PWD/../.venv/bin/python}"
CC="$PY -W ignore -m ziglang cc"
. tools/sources.sh
SRC="core/gfx.c core/shapes.c core/sprite.c core/text.c core/rand.c core/input.c core/sys.c core/audio.c"
OBJS="$(third_party_objs build/obj-native -O2) $(run_objs build/obj-native '-O2 -Wall -Wextra' -O2)"
mkdir -p build/verify
$CC -std=c11 -O2 -Wall -Wextra -Werror -Icore $SRC $OBJS tests/p8_run.c -lm -o build/p8_run
./build/p8_run tests/gfx_show.lua 2 build/graphics-show.bin
"$PY" tools/png.py build/graphics-show.bin build/verify/graphics.png 2
