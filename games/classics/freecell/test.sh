#!/bin/sh
# test.sh: whole games with presses (test.py). The solutions come from the solver of the game in a plain interpreter, out/hostlua: the Lua of the engine (tools/hostlua.c).
set -eu
cd "$(dirname "$0")"; F=$PWD; mkdir -p out; sh build.sh
[ -x ../../../cli/dist/tiny9-linux-x86_64 ] || { echo "SKIP: no tiny9 tool"; exit 0; }
( cd ../../../engine; . tools/env.sh; $CC -O2 -DLUA_32BITS=1 -Ithird_party/lua -o "$F/out/hostlua" "$F/tools/hostlua.c" third_party/lua/*.c -lm )
python3 test.py
