#!/bin/sh
# Builds the native tools into build/sega: runner (the machine headless), diff_fast and diff_slow (diff_cpu.c with and without the fast loop of ../common/z80_fast.h), view (the program on the engine core: the screen of a board), test_sega (the checks of test.sh).
set -eu
cd "$(dirname "$0")/../../engine"
. tools/env.sh
P=../emulators/sega; B=build/sega
mkdir -p $B
MACHINE="$P/sega_cpu.c $P/sega_vdp.c $P/sega_tms.c ../emulators/common/sn76489.c"
PROGRAM="$MACHINE $P/sega_screen.c $P/sega_sound.c $P/sega_save.c $P/sega_prog.c ../emulators/common/notes.c ../emulators/common/host_stubs.c"
F="-std=gnu11 -O2 -Wall -Wextra -Werror -Icore"
$CC $F -DSEGA_TRACE $MACHINE $P/runner.c -o $B/runner
$CC $F $MACHINE $P/diff_cpu.c -o $B/diff_fast
$CC $F -DSEGA_SLOW $MACHINE $P/diff_cpu.c -o $B/diff_slow
$CC $F $PROGRAM $P/view.c $CORE_SRC -lm -o $B/view
[ ! -f $P/test_sega.c ] || $CC $F $PROGRAM $P/test_sega.c $CORE_SRC -lm -o $B/test_sega
