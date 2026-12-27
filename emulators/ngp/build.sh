#!/bin/sh
# Builds the Neo Geo Pocket program as a WASM module <out> (default build/ngp/ngp.wasm): no libc, imports from "env". Exports: init update draw cart_buffer cart_start cart_file (README.md).
# The BIOS is fetched first (tools/mk_bios.py, pinned); without network and without a cache nothing is built and the exit code is 0 (a skip).
set -eu
cd "$(dirname "$0")/../../engine"
. tools/env.sh
P=../emulators/ngp; B=build/ngp; Z=../emulators/zxspectrum
OUT="${1:-$B/ngp.wasm}"
"$PY" $P/tools/mk_bios.py $B/bios.c
[ -f $B/bios.c ] || { echo "build.sh: the BIOS is not here (no network)" >&2; exit 0; }
O=$B/obj; mkdir -p "$(dirname "$OUT")" $O
# -mcpu=mvp: wasm3 has no saturating conversions
W="$CC -std=gnu11 -fno-builtin -fno-stack-protector --target=wasm32-freestanding -mcpu=mvp -nostdlib -Wall -Wextra -Werror"
OBJS=
for f in $P/tlcs $P/ngp_core $P/ngp_video $P/ngp_psg ../emulators/common/z80_main ../emulators/common/z80_cb ../emulators/common/z80_ed; do $W -O2 -c $f.c -o $O/$(basename $f).o; OBJS="$OBJS $O/$(basename $f).o"; done
for f in $P/ngp_flash $P/ngp_screen $P/ngp_sound $P/ngp_save $P/ngp_prog $P/ngp_wasm $B/bios ../emulators/common/notes; do $W -Os -c $f.c -o $O/$(basename $f).o; OBJS="$OBJS $O/$(basename $f).o"; done
$W -Os -I../emulators/common/shim -c ../emulators/common/shim/libc.c -o $O/libc.o
$W -Wl,--strip-all -Wl,--no-entry -Wl,--gc-sections -Wl,-z,stack-size=8192 $OBJS $O/libc.o -o "$OUT"
ls -l "$OUT" | awk '{print "build.sh: " $5 " bytes " $9}'
