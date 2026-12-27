#!/bin/sh
# C compiler from the Python package ziglang (pip install ziglang).
export ZIG_GLOBAL_CACHE_DIR="${ZIG_GLOBAL_CACHE_DIR:-$PWD/.zig-cache}" ZIG_LOCAL_CACHE_DIR="${ZIG_LOCAL_CACHE_DIR:-$PWD/.zig-cache}"
exec "${PY:-python3}" -W ignore -m ziglang cc "$@"
