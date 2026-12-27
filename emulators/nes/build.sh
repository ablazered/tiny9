#!/bin/sh
# Builds the NES program as a WASM module <out> (default build/nes/nes.wasm): no libc, imports from "env". Exports: init update draw cart_buffer cart_start cart_file (README.md).
# The machine, PeakRacing/nes, is fetched first (tools/fetch_core.py, pinned, patched); without network and without a cache nothing is built and the exit code is 0 (a skip).
set -eu
cd "$(dirname "$0")/../../engine"
export ZIG_GLOBAL_CACHE_DIR="$PWD/.zig-cache" ZIG_LOCAL_CACHE_DIR="$PWD/.zig-cache"
PY="${PY:-python3}"   # a Python with the ziglang module (pip install ziglang)
P=../emulators/nes; B=build/nes
OUT="${1:-$B/nes.wasm}"
"$PY" $P/tools/fetch_core.py --build $B
[ -f $B/notices.c ] || { echo "build.sh: the NES machine is not built (not fetched)" >&2; exit 0; }
S=$B/obj; M=$B/src/peak; mkdir -p "$S/m" "$(dirname "$OUT")"
# -mcpu=mvp: wasm3 has no saturating conversions
CC="$PY -W ignore -m ziglang cc -std=gnu11 -Os -fno-builtin -fno-stack-protector --target=wasm32-freestanding -mcpu=mvp -nostdlib"
OBJS=
$CC -Wall -Wextra -Werror -c ../emulators/common/notes.c -o $S/notes_pages.o; OBJS="$OBJS $S/notes_pages.o"
for f in nes_save nes_screen nes_sound nes_prog nes_wasm; do $CC -Wall -Wextra -Werror -I$P -c $P/$f.c -o $S/$f.o; OBJS="$OBJS $S/$f.o"; done
$CC -Wall -Wextra -Werror -I$P -I../emulators/common/shim -I$M/inc -c $P/nes_core.c -o $S/nes_core.o
for f in $M/src/nes $M/src/nes_apu $M/src/nes_cpu $M/src/nes_ppu $M/src/nes_rom $M/src/nes_mapper $M/src/nes_state $(for m in $(cat $B/mappers.txt); do echo $M/src/nes_mapper/nes_mapper$m; done); do
    f=${f%.c}; o=$S/m/$(basename "$f").o
    [ "$o" -nt "$f.c" ] || $CC -w -I$P -I../emulators/common/shim -I$M/inc -c "$f.c" -o "$o"
    OBJS="$OBJS $o"
done
$CC -w -I$P -I../emulators/common/shim -I$M/inc -c $B/stubs.c -o $S/stubs.o
$CC -w -I../emulators/common/shim -c ../emulators/common/shim/libc.c -o $S/libc.o
$CC -w -c $B/notices.c -o $S/notices.o
$CC -Wl,--no-entry -Wl,--gc-sections -Wl,-z,stack-size=16384 -Wl,--initial-memory=1572864 $OBJS $S/nes_core.o $S/stubs.o $S/libc.o $S/notices.o -o "$OUT"
ls -l "$OUT" | awk '{print "build.sh: " $5 " bytes " $9}'
