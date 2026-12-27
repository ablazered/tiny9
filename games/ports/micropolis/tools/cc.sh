#!/bin/sh
# cc.sh IN.cpp OUT.wasm [flags]: a C++ program of Tiny9 (no libc, no exceptions). ROOT: the root of the repository
set -eu
IN=$(realpath "$1"); OUT=$(realpath -m "$2"); shift 2; cd "$(dirname "$0")/.."; cd "${ROOT:-../../..}/engine"; . tools/env.sh
$PY -W ignore -m ziglang c++ -std=c++17 "${OPT:--O2}" -fno-exceptions -fno-rtti -fno-threadsafe-statics -Wall -Wextra -Wno-unused-parameter -Wno-unused-function -Wno-unused-variable -Wno-unused-but-set-variable \
    -Wno-implicit-fallthrough -Wno-deprecated-register -Wno-parentheses -Wno-sign-compare --target=wasm32-freestanding -nostdlib -mbulk-memory -Iinclude "$@" \
    -Wl,--no-entry -Wl,--gc-sections -Wl,--strip-all -Wl,-z,stack-size=16384 "$IN" -o "$OUT"
