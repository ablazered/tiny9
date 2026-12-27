#!/bin/sh
# Builds the ZX Spectrum program as a WASM module <out> (default build/zxspectrum/zxspectrum.wasm): no libc, imports from "env".
# Exports: init update draw cart_buffer cart_start (README.md).
set -eu
cd "$(dirname "$0")/../../engine"
export ZIG_GLOBAL_CACHE_DIR="$PWD/.zig-cache" ZIG_LOCAL_CACHE_DIR="$PWD/.zig-cache"
PY="${PY:-python3}"
OUT="${1:-build/zxspectrum/zxspectrum.wasm}"
mkdir -p "$(dirname "$OUT")"
P=../emulators/zxspectrum
# The build fetches the ROM (pinned hash, not in the repo) and compiles the ROM and its notices into the module. Offline: zx_rom_none.c.
ROM_C="$(dirname "$OUT")/zx_rom.c"
rm -f "$ROM_C"
"$PY" $P/tools/zx_build.py --rom-c "$ROM_C" 1>&2
[ -f "$ROM_C" ] || ROM_C=$P/zx_rom_none.c
"$PY" -W ignore -m ziglang cc -std=c11 -Os -fno-builtin -Wall -Wextra -Werror --target=wasm32-freestanding -nostdlib \
    -Wl,--no-entry -Wl,--gc-sections -Wl,-z,stack-size=8192 -Wl,--initial-memory=393216 -I$P \
    ../emulators/common/z80_main.c ../emulators/common/z80_cb.c ../emulators/common/z80_ed.c $P/zx_mem.c $P/zx_tape.c $P/zx_snap.c $P/zx_screen.c $P/zx_sound.c \
    $P/zx_keys.c $P/zx_osk.c $P/zx_prog.c $P/zx_notes.c $P/zx_wasm.c "$ROM_C" -o "$OUT"
