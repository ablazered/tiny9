#!/bin/sh
# Builds the native tools into build/megadrive: runner (the machine headless), view (the program on the engine core: the screen of a board), test_md, test_m68k. Needs Musashi (tools/fetch_core.py); without it nothing is built.
set -eu
cd "$(dirname "$0")/../../engine"
. tools/env.sh
P=../emulators/megadrive; B=build/megadrive; M=$B/m68k
CC="$CC" "$PY" $P/tools/fetch_core.py --build $B
[ -f $B/notices.c ] || exit 0
mkdir -p $B/nobj
I="-I$P -I$M"
for f in m68kcpu m68kops; do [ $B/nobj/$f.o -nt $M/$f.c ] && [ $B/nobj/$f.o -nt $P/m68kconf.h ] || $CC -std=gnu11 -O2 -w $I -c $M/$f.c -o $B/nobj/$f.o; done
MACHINE="$P/md_cpu.c $P/md_vdp.c $P/md_z80.c $P/md_ym.c ../emulators/common/sn76489.c $B/nobj/m68kcpu.o $B/nobj/m68kops.o"
F="-std=gnu11 -O2 -Wall -Wextra -Werror -Icore $I"
$CC $F $MACHINE $P/runner.c -o $B/runner
$CC $F $MACHINE $P/test_md.c -o $B/test_md
$CC $F $P/test_m68k.c $B/nobj/m68kcpu.o $B/nobj/m68kops.o -o $B/test_m68k
S=../emulators/sega
$CC $F -Dsg_sound=md_sound -Dsg_lines=md_lines -Dpsg_rate=md_sound_rate -c $S/sega_sound.c -o $B/nobj/sound.o
$CC $F -Dsg_sram=md_sram -Dsg_sram_dirty=md_sram_dirty -Dsg_id=md_id -c $S/sega_save.c -o $B/nobj/save.o
$CC $F $MACHINE $P/md_screen.c $P/md_prog.c $B/nobj/sound.o $B/nobj/save.o ../emulators/common/notes.c ../emulators/common/host_stubs.c $B/notices.c $P/view.c $CORE_SRC -lm -o $B/view
