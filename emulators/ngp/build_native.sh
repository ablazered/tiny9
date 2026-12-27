#!/bin/sh
# Builds the native tools into build/ngp: runner (the machine headless), view (the program on the engine core: the screen of a board), test_ngp (the checks of test.sh). Without the BIOS (not fetched) nothing is built.
set -eu
cd "$(dirname "$0")/../../engine"
. tools/env.sh
P=../emulators/ngp; B=build/ngp; Z=../emulators/zxspectrum
mkdir -p $B
"$PY" $P/tools/mk_bios.py $B/bios.c
[ -f $B/bios.c ] || { echo "build_native.sh: the BIOS is not here (no network)" >&2; exit 0; }
MACHINE="$P/tlcs.c $P/ngp_core.c $P/ngp_flash.c $P/ngp_video.c $P/ngp_psg.c $B/bios.c ../emulators/common/z80_main.c ../emulators/common/z80_cb.c ../emulators/common/z80_ed.c"
PROGRAM="$MACHINE $P/ngp_screen.c $P/ngp_sound.c $P/ngp_save.c $P/ngp_prog.c ../emulators/common/notes.c ../emulators/common/host_stubs.c"
F="-std=gnu11 -O2 -Wall -Wextra -Werror -Icore"
$CC $F -DTLCS_COUNT $MACHINE $P/runner.c -o $B/runner
$CC $F $PROGRAM $P/view.c $CORE_SRC -lm -o $B/view
[ ! -f $P/test_ngp.c ] || $CC $F $PROGRAM $P/test_ngp.c $CORE_SRC -lm -o $B/test_ngp
$CC $F -DTLCS_COUNT -DTLCS_SLOW -DRENAME -include $P/tests/fast_slow.h -c $P/tlcs.c -o $B/tlcs_slow.o
$CC $F -DTLCS_COUNT $P/tests/fast_slow.c $P/tlcs.c $B/tlcs_slow.o -o $B/fast_slow
