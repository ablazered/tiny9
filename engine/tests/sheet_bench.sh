#!/bin/sh
# Builds tests/sheet_bench.c with the runtimes and runs it on every scenario of tests/bench_sheets.
set -eu
cd "$(dirname "$0")/.."
export ZIG_GLOBAL_CACHE_DIR="$PWD/.zig-cache" ZIG_LOCAL_CACHE_DIR="$PWD/.zig-cache"
PY="${PY:-$PWD/../.venv/bin/python}"
CC="$PY -m ziglang cc"
. tools/sources.sh
SRC="core/gfx.c core/shapes.c core/sprite.c core/text.c core/rand.c core/input.c core/sys.c core/audio.c"
OPT="-O2 -Wall -Wextra -Werror"
OBJS="$(third_party_objs build/obj-native -O2) $(run_objs build/obj-bench "$OPT")"
mkdir -p build
$CC -std=c11 $OPT -Icore -Itests $SRC $OBJS tests/sheet_bench.c -lm -o build/sheet_bench
./build/sheet_bench --blit
for s in wolf liero; do ./build/sheet_bench tests/bench_sheets/$s.lua 130; done
./build/sheet_bench tests/bench_sheets/liero.lua 130 full
for op in none solid any_rock effect strip; do ./build/sheet_bench tests/bench_sheets/liero.lua 100 $op; done
