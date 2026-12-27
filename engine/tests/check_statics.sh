#!/bin/sh
# The check fails on statics in .data without TC_STATE (core/board.h), because hibernation does not save such statics.
set -eu
CC=$1
D=build/statics
rm -rf "$D"; mkdir -p "$D"
for f in core/*.c third_party/lua/*.c third_party/wasm3/*.c; do
    $CC -target x86-linux-musl -std=gnu11 -w -Icore -Ithird_party/lua -Ithird_party/wasm3 -DLUA_32BITS=1 -Dd_m3MaxLinearMemoryPages=32 "-DTC_STATE=__attribute__((section(\".t9d\")))" -c "$f" -o "$D/$(echo "$f" | tr / _).o" 2>/dev/null || { echo "check_statics: $f does not compile"; exit 1; }
done
bad=$(for o in "$D"/*.o; do objdump -t "$o" | awk -v o="$o" '($4 == ".data" || $4 ~ /^\.data\./) && $4 !~ /rel\.ro/ && $5 != "00000000" && $6 !~ /^(m3Err_|IBXM_VERSION$|ParseModuleSection\.s_parsers$)/ { print o ": " $6 }'; done)
[ -z "$bad" ] || { echo "initialized variables outside the snapshot (mark them TC_STATE):"; echo "$bad"; exit 1; }
echo "statics ok"
