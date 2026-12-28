#!/bin/sh
# build_wasm_prog.sh SRC.c OUT.wasm - compiles a C program (see include/tc_api.h) to a WASM program:
# no libc, imports from "env", exports init/update/draw. SRC.c and OUT.wasm are paths from the current directory.
set -eu
[ $# -eq 2 ] || { echo "usage: build_wasm_prog.sh SRC.c OUT.wasm" >&2; exit 2; }
mkdir -p "$(dirname "$2")"
src="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
out="$(cd "$(dirname "$2")" && pwd)/$(basename "$2")"
cd "$(dirname "$0")/.."
export ZIG_GLOBAL_CACHE_DIR="$PWD/.zig-cache" ZIG_LOCAL_CACHE_DIR="$PWD/.zig-cache"
PY="${PY:-$PWD/../.venv/bin/python}"
"$PY" -W ignore -m ziglang cc -std=c11 -Oz -fno-builtin -Wall -Wextra -Werror --target=wasm32-freestanding -nostdlib -Iinclude \
    -Wl,--no-entry -Wl,--gc-sections -Wl,-z,stack-size=8192 "$src" -o "$out"
