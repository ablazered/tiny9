#!/bin/sh
# Builds the Mega Drive program as a WASM module <out> (default build/megadrive/megadrive.wasm): no libc, imports from "env". Musashi is fetched first (tools/fetch_core.py, pinned); without network and without a cache nothing is
# built, exit 0. The battery save and the sound layer are the ones of ../sega, compiled with the names of this machine.
set -eu
cd "$(dirname "$0")/../../engine"
. tools/env.sh
P=../emulators/megadrive; B=build/megadrive; S=../emulators/sega
OUT="${1:-$B/megadrive.wasm}"
CC="$CC" "$PY" $P/tools/fetch_core.py --build $B
[ -f $B/notices.c ] || { echo "build.sh: the Mega Drive program is not built (Musashi is not fetched)" >&2; exit 0; }
mkdir -p "$(dirname "$OUT")" $B/obj
I="-I$P -I$B/m68k"
# -mcpu=mvp: wasm3 has no saturating conversions
W="$CC -std=gnu11 -fno-builtin -fno-stack-protector --target=wasm32-freestanding -mcpu=mvp -nostdlib $I"
OBJS=
add() { OBJS="$OBJS $B/obj/$1.o"; }
for f in m68kcpu m68kops; do $W -Os -w -c $B/m68k/$f.c -o $B/obj/$f.o; add $f; done
for f in md_cpu md_vdp md_z80 md_ym; do $W -O2 -Wall -Wextra -Werror -c $P/$f.c -o $B/obj/$f.o; add $f; done
for f in md_screen md_prog md_wasm; do $W -Os -Wall -Wextra -Werror -c $P/$f.c -o $B/obj/$f.o; add $f; done
$W -O2 -Wall -Wextra -Werror -c ../emulators/common/sn76489.c -o $B/obj/psg.o; add psg
$W -Os -Wall -Wextra -Werror -Dsg_sound=md_sound -Dsg_lines=md_lines -Dpsg_rate=md_sound_rate -c $S/sega_sound.c -o $B/obj/sound.o; add sound
$W -Os -Wall -Wextra -Werror -Dsg_sram=md_sram -Dsg_sram_dirty=md_sram_dirty -Dsg_id=md_id -c $S/sega_save.c -o $B/obj/save.o; add save
$W -Os -c ../emulators/common/notes.c -o $B/obj/notes.o; add notes
$W -Os -I../emulators/common/shim -c ../emulators/common/shim/libc.c -o $B/obj/libc.o; add libc
$W -Os -c $B/notices.c -o $B/obj/notices.o; add notices
$W -Wl,--no-entry -Wl,--gc-sections -Wl,--strip-all -Wl,-z,stack-size=16384 $OBJS -o "$OUT"
ls -l "$OUT" | awk '{print "build.sh: " $5 " bytes " $9}'
