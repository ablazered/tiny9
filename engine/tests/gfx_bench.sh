#!/bin/sh
# gfx_bench.sh - builds and runs tests/gfx_bench.c: native ns per call and per pixel of the graphics primitives, against rectfill.
set -eu
cd "$(dirname "$0")/.."
export ZIG_GLOBAL_CACHE_DIR="$PWD/.zig-cache" ZIG_LOCAL_CACHE_DIR="$PWD/.zig-cache"
PY="${PY:-$PWD/../.venv/bin/python}"
CC="$PY -W ignore -m ziglang cc"
mkdir -p build
$CC ${EXTRA_CC:-} -std=c11 -O2 -Wall -Wextra -Werror -Icore -Itests core/gfx.c core/shapes.c core/sprite.c core/text.c core/rand.c core/input.c core/sys.c core/audio.c \
    core/gfx_poly.c core/gfx_rspr.c core/gfx_cols.c core/grid.c core/gfx_grid.c core/gfx_grid_spr.c core/text_box.c core/fx_timer.c core/sheet.c core/sheet_map.c core/sheet_draw.c core/sheet_move.c tests/gfx_bench.c -lm -o build/gfx_bench
./build/gfx_bench
$CC ${EXTRA_CC:-} -std=c11 -O2 -Wall -Wextra -Werror -Icore -Itests core/gfx.c core/shapes.c core/sprite.c core/text.c core/rand.c core/input.c core/sys.c core/audio.c \
    core/gfx_poly.c core/gfx_rspr.c core/gfx_cols.c core/grid.c core/gfx_grid.c core/gfx_grid_spr.c core/text_box.c core/fx_timer.c core/sheet.c core/sheet_map.c core/sheet_draw.c core/sheet_move.c tests/gfx_bench_open.c -lm -o build/gfx_bench_open
./build/gfx_bench_open
$CC ${EXTRA_CC:-} -std=c11 -O2 -Wall -Wextra -Werror -Icore -Itests core/gfx.c core/shapes.c core/sprite.c core/text.c core/rand.c core/input.c core/sys.c core/audio.c \
    core/gfx_poly.c core/gfx_rspr.c core/gfx_cols.c core/grid.c core/gfx_grid.c core/gfx_grid_spr.c core/text_box.c core/fx_timer.c core/sheet.c core/sheet_map.c core/sheet_draw.c core/sheet_move.c tests/gfx_bench_wolf.c -lm -o build/gfx_bench_wolf
./build/gfx_bench_wolf
