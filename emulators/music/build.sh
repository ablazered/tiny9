#!/bin/sh
# Builds the music player as a WASM module <out> (default build/music/music.wasm): no libc, imports from "env".
# Exports: init update draw cart_file cart_buffer cart_start (mus_prog.c).
set -eu
cd "$(dirname "$0")/../../engine"
export ZIG_GLOBAL_CACHE_DIR="$PWD/.zig-cache" ZIG_LOCAL_CACHE_DIR="$PWD/.zig-cache"
PY="${PY:-$PWD/../.venv/bin/python}"
OUT="${1:-build/music/music.wasm}"
mkdir -p "$(dirname "$OUT")"
P=../emulators/music
# -mcpu=mvp: wasm3 has no saturating conversions
"$PY" -W ignore -m ziglang cc -std=c11 -Oz -fno-builtin -Wall -Wextra -Werror --target=wasm32-freestanding -mcpu=mvp -nostdlib \
    -Wl,--no-entry -Wl,--gc-sections -Wl,-z,stack-size=16384 -I$P \
    $P/mus_mod.c $P/mus_time.c $P/mus_view.c $P/mus_prog.c -o "$OUT"
