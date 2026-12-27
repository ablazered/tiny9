#!/bin/sh
# build.sh: the C source as a WASM module, build/night-shift.wasm. ROOT: the root of the repository
set -eu
cd "$(dirname "$0")"; . ./name.sh; mkdir -p build; F=$PWD; cd "${ROOT:-../../..}/engine"; . tools/env.sh
$CC -std=gnu11 "${OPT:--O2}" -fno-builtin -Wall -Wextra -Werror --target=wasm32-freestanding -nostdlib -mbulk-memory -Iinclude "-DGAME_NAME=\"$NAME\"" \
    -Wl,--no-entry -Wl,--gc-sections -Wl,--strip-all -Wl,-z,stack-size=16384 "$F/src/main.c" -o "$F/build/$ID.wasm"
