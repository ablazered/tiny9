#!/bin/sh
# Needs the Python module ziglang (pip install ziglang). PY selects a Python that has the module.
export ZIG_GLOBAL_CACHE_DIR="${ZIG_GLOBAL_CACHE_DIR:-$PWD/.zig-cache}" ZIG_LOCAL_CACHE_DIR="${ZIG_LOCAL_CACHE_DIR:-$PWD/.zig-cache}"
exec "${PY:-python3}" -W ignore -m ziglang cc "$@"
