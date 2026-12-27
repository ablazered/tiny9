#!/bin/sh
# build.sh: the C source as a WASM module, build/kettle-wars.wasm. ROOT: the root of the repository
set -eu
cd "$(dirname "$0")"; mkdir -p build; F=$PWD; cd "${ROOT:-../../..}/engine"; . tools/env.sh
$CC -std=gnu11 "${OPT:--O2}" -fno-builtin -Wall -Wextra -Werror --target=wasm32-freestanding -nostdlib -mbulk-memory -Iinclude \
    -Wl,--no-entry -Wl,--gc-sections -Wl,--strip-all -Wl,-z,stack-size=16384 "$F/src/main.c" -o "$F/build/kettle-wars.wasm"
