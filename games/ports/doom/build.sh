#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
# Builds the Doom cart's WASM module (default engine/build/doom/doom.wasm) from the fetched doomgeneric (tools/fetch_src.py) and port/:
# zig cc wasm32-freestanding -Os, no libc of the toolchain (port/libc), imports from "env" only.
# usage: sh build.sh [OUT.wasm] [-DDOOM_FRAME_HASH]   (the define: the test build, tests/runner.c reads its frame hashes)
# No network and no cache: one SKIP line from fetch_src.py, nothing built, exit 0.
set -eu
D="$(cd "$(dirname "$0")" && pwd)"; E="$D/../../../engine"; B="$E/build/doom"
OUT="${1:-$B/doom.wasm}"; DEFS="${2:-}"
cd "$E"
. tools/env.sh
"$PY" "$D/tools/fetch_src.py" --build "$B" --no-data
S="$B/src/doomgeneric"
[ -f "$B/src/.pinned" ] || { echo "build.sh: doomgeneric is not fetched" >&2; exit 0; }
O="$B/obj${DEFS:+-test}"
[ "$O/.pinned" -nt "$B/src/.pinned" ] || rm -rf "$O"
mkdir -p "$O" "$(dirname "$OUT")"; touch "$O/.pinned"
RES="$($CC -print-resource-dir)/include"
# -mcpu=mvp: wasm3 has no saturating conversions. -ffile-prefix-map: the module is the same for any build directory.
CF="-std=gnu11 -Os -ffile-prefix-map=$S/= -fno-builtin -fno-stack-protector --target=wasm32-freestanding -mcpu=mvp -mbulk-memory -nostdlib -nostdinc -isystem $D/port/libc -isystem $RES -I$E/include -I$S -DCMAP256 -DDOOMGENERIC_RESX=320 -DDOOMGENERIC_RESY=200 -DDOOMGENERIC_NO_SCREENBUFFER -DFEATURE_SOUND -DDOOMGENERIC_NO_SDL -DDOOMGENERIC_OPL_MUSIC -I$B/opl"
OBJS=
for f in $(cd "$S" && LC_ALL=C ls *.c | grep -v -E '^doomgeneric_|^i_sdl|^i_allegro'); do
    o="$O/${f%.c}.o"; [ "$o" -nt "$S/$f" ] || $CC $CF -w -c "$S/$f" -o "$o"; OBJS="$OBJS $o"
done
for f in doom_loop doom_tiny9 doom_sfx doom_opl doom_save; do $CC $CF $DEFS -I$B -Wall -Wextra -Werror -c "$D/port/$f.c" -o "$O/$f.o"; OBJS="$OBJS $O/$f.o"; done
$CC $CF $DEFS -Wall -Wextra -Werror -Wno-unused-parameter -c "$D/port/libc/libc.c" -o "$O/libc.o"
# The OPL music uses Chocolate Doom 3.1.0's driver and MIDI reader and the DOSBox emulator (tools/fetch_src.py, core.json "opl").
[ -f "$B/opl/dbopl_rates.inc" ] && [ "$B/opl/dbopl_rates.inc" -nt "$B/opl/dbopl.c" ] || {
    $PY -W ignore -m ziglang cc -O2 -w -I"$B/opl" "$D/tools/dbopl_rates.c" "$B/opl/dbopl.c" -lm -o "$B/opl/dbopl_rates" && "$B/opl/dbopl_rates" > "$B/opl/dbopl_rates.inc"; }
for f in i_oplmusic midifile dbopl; do $CC $CF -w -include "$D/port/opl_compat.h" -include "$B/opl/dbopl_rates.inc" -DDBOPL_ATTACK_RATES=DA_ATTACK_RATES_22050 -DMIDIFILE_COMPACT -c "$B/opl/$f.c" -o "$O/opl_$f.o"; OBJS="$OBJS $O/opl_$f.o"; done
# Memory grows to at most 2624 KB (the ESP32-S3 heap_kb). DOOM_MAX_MEMORY sets a different maximum in bytes.
$CC $CF -Wl,--no-entry -Wl,--gc-sections -Wl,-z,stack-size=65536 -Wl,--max-memory=${DOOM_MAX_MEMORY:-2686976} $OBJS "$O/libc.o" -o "$OUT"
ls -l "$OUT" | awk '{print "build.sh: " $5 " bytes " $9}'
