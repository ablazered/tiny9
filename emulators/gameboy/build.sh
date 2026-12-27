#!/bin/sh
# Builds the Game Boy program as a WASM module <out> (default build/gameboy/gameboy.wasm): no libc, imports from "env". Exports: init update draw cart_buffer cart_start (README.md).
# The machine, Peanut-GB, is fetched first (tools/fetch_core.py, pinned); without network and without a cache nothing is built and the exit code is 0 (a skip).
set -eu
cd "$(dirname "$0")/../../engine"
export ZIG_GLOBAL_CACHE_DIR="$PWD/.zig-cache" ZIG_LOCAL_CACHE_DIR="$PWD/.zig-cache"
PY="${PY:-python3}"
P=../emulators/gameboy; B=build/gameboy
OUT="${1:-$B/gameboy.wasm}"
"$PY" $P/tools/fetch_core.py --build $B
[ -f $B/notices.c ] || { echo "build.sh: Peanut-GB not built (not fetched)" >&2; exit 0; }
S=$B/obj; mkdir -p "$S" "$(dirname "$OUT")"
# -mcpu=mvp: wasm3 has no saturating conversions
CC="$PY -W ignore -m ziglang cc -std=gnu11 -Os -fno-builtin -fno-stack-protector --target=wasm32-freestanding -mcpu=mvp -nostdlib"
OBJS=
for f in gb_apu gb_sound gb_screen gb_save gb_notes gb_prog gb_wasm; do $CC -Wall -Wextra -Werror -I$P -c $P/$f.c -o $S/$f.o; OBJS="$OBJS $S/$f.o"; done
$CC -Wall -Wextra -Werror -I$P -I$P/shim -isystem $B/src/peanut -c $P/gb_core.c -o $S/gb_core.o
$CC -w -I$P/shim -c $P/shim/libc.c -o $S/libc.o
$CC -w -c $B/notices.c -o $S/notices.o
$CC -Wl,--no-entry -Wl,--gc-sections -Wl,-z,stack-size=16384 -Wl,--initial-memory=1310720 $OBJS $S/gb_core.o $S/libc.o $S/notices.o -o "$OUT"
ls -l "$OUT" | awk '{print "build.sh: " $5 " bytes " $9}'
