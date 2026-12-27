#!/bin/sh
# Builds the Sega program as a WASM module <out> (default build/sega/sega.wasm): no libc, imports from "env". Exports: init update draw cart_buffer cart_start cart_file (README.md).
# The Z80 is ../common/z80_*.c (included by sega_cpu.c), the notices pages and the memory functions are ../common/notes.c and ../common/shim/libc.c.
set -eu
cd "$(dirname "$0")/../../engine"
. tools/env.sh
P=../emulators/sega
OUT="${1:-build/sega/sega.wasm}"
mkdir -p "$(dirname "$OUT")" build/sega/obj
# -mcpu=mvp: wasm3 has no saturating conversions
W="$CC -std=gnu11 -fno-builtin -fno-stack-protector --target=wasm32-freestanding -mcpu=mvp -nostdlib -Wall -Wextra -Werror"
OBJS=
$W -O2 -c ../emulators/common/sn76489.c -o build/sega/obj/sn76489.o; OBJS="$OBJS build/sega/obj/sn76489.o"
for f in sega_cpu sega_vdp; do $W -O2 -c $P/$f.c -o build/sega/obj/$f.o; OBJS="$OBJS build/sega/obj/$f.o"; done
for f in sega_tms sega_screen sega_sound sega_save sega_prog sega_wasm; do $W -Os -c $P/$f.c -o build/sega/obj/$f.o; OBJS="$OBJS build/sega/obj/$f.o"; done
$W -Os -c ../emulators/common/notes.c -o build/sega/obj/notes.o
$W -Os -I../emulators/common/shim -c ../emulators/common/shim/libc.c -o build/sega/obj/libc.o
$W -Wl,--strip-all -Wl,--no-entry -Wl,--gc-sections -Wl,-z,stack-size=8192 $OBJS build/sega/obj/notes.o build/sega/obj/libc.o -o "$OUT"
ls -l "$OUT" | awk '{print "build.sh: " $5 " bytes " $9}'
