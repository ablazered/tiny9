#!/bin/sh
# Builds the CHIP-8 program as a WASM module <out> (default build/chip8/chip8.wasm): no libc, imports from "env".
# Exports: init update draw cart_buffer cart_start (see README.md).
set -eu
cd "$(dirname "$0")/../../engine"
export ZIG_GLOBAL_CACHE_DIR="$PWD/.zig-cache" ZIG_LOCAL_CACHE_DIR="$PWD/.zig-cache"
PY="${PY:-$PWD/../.venv/bin/python}"
OUT="${1:-build/chip8/chip8.wasm}"
mkdir -p "$(dirname "$OUT")"
P=../emulators/chip8
"$PY" -W ignore -m ziglang cc -std=c11 -Oz -fno-builtin -Wall -Wextra -Werror --target=wasm32-freestanding -nostdlib \
    -Wl,--no-entry -Wl,--gc-sections -Wl,-z,stack-size=8192 -I$P \
    $P/chip8_gfx.c $P/chip8_cpu.c $P/chip8_load.c $P/chip8_rpl.c $P/chip8_prog.c -o "$OUT"
