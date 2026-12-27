#!/bin/sh
# Builds the C Example program as a WASM module <out> (default build/c-example/c-example.wasm): no libc, imports from "env".
# Exports: init update draw cart_file cart_buffer cart_start (see main.c).
set -eu
exec sh "$(dirname "$0")/../../engine/tools/build_wasm_prog.sh" "$(dirname "$0")/main.c" "${1:-build/c-example/c-example.wasm}"
