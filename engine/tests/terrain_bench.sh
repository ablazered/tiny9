#!/bin/sh
# terrain_bench.sh - builds and runs tests/terrain_bench.c: the model's cost of terrain() on a low-flight view (tests/terrain_scene.h), one and two parts.
set -eu
cd "$(dirname "$0")/.."
export ZIG_GLOBAL_CACHE_DIR="$PWD/.zig-cache" ZIG_LOCAL_CACHE_DIR="$PWD/.zig-cache"
PY="${PY:-$PWD/../.venv/bin/python}"
CC="$PY -W ignore -m ziglang cc"
mkdir -p build
$CC ${EXTRA_CC:-} -std=c11 -O2 -Wall -Wextra -Werror -Icore -Itests core/gfx.c core/shapes.c core/sprite.c core/text.c core/rand.c core/input.c core/sys.c core/audio.c core/gfx_cols.c \
    core/fx_timer.c core/text_box.c core/sheet.c core/sheet_map.c core/sheet_draw.c core/sheet_move.c core/gfx_poly.c core/gfx_rspr.c tests/terrain_bench.c -lm -o build/terrain_bench
./build/terrain_bench
