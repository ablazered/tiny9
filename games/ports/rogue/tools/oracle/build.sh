#!/bin/sh
# builds the oracle: original Rogue 5.4.4 sources + stub curses
set -e
cd "$(dirname "$0")"
SRC="${ROGUE_SRC:?set ROGUE_SRC to the Rogue 5.4.4 sources (BSD license)}"
OUT="${ORACLE_OUT:-$PWD/../../../../engine/build/rogue-oracle}"
PY="${PY:-python3}"                       # Python with the ziglang package is required.
mkdir -p "$OUT"
export ZIG_GLOBAL_CACHE_DIR="$OUT/.zc" ZIG_LOCAL_CACHE_DIR="$OUT/.zc"
HERE=$PWD
FILES="armor chase command daemon daemons extern fight init io list misc monsters move new_level options pack passages potions rings rooms scrolls sticks things weapons wizard vers"
mkdir -p "$OUT/obj"
for f in $FILES; do $PY -m ziglang cc -std=gnu99 -w -fwrapv -fno-sanitize=undefined -I"$HERE" -I"$SRC" -c "$SRC/$f.c" -o "$OUT/obj/$f.o"; done
$PY -m ziglang cc -std=gnu99 -w -fwrapv -fno-sanitize=undefined -I"$HERE" -I"$SRC" -c stub.c -o "$OUT/obj/stub.o"
$PY -m ziglang cc -std=gnu99 -w -fwrapv -fno-sanitize=undefined -I"$HERE" -I"$SRC" -c oracle.c -o "$OUT/obj/oracle.o"
$PY -m ziglang cc "$OUT"/obj/*.o -o "$OUT/oracle"
echo "oracle: $OUT/oracle"
