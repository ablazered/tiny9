#!/bin/sh
# Tests for the ZX Spectrum program. Usage: sh emulators/zxspectrum/test.sh
#  1. Z80 core: prelim, zexdoc and a differential test against a reference core (test_z80.sh; SKIP without network)
#  2. machine and program layer without a ROM: test_machine, test_prog
#  3. with the fetched ROM and games (SKIP when not available): the fast boot equals the real boot; every game loads through the
#     tape trap, runs deterministically and reacts to the buttons (tools/check_games.py)
#  4. the wasm build, its size, and a load test in the engine's wasm3
set -eu
D="$(cd "$(dirname "$0")" && pwd)"; ENGINE="$D/../../engine"
NAME=zxspectrum; NO_RUNNER=1
P=../emulators/zxspectrum
B=build/zxspectrum
Z80="../emulators/common/z80_main.c ../emulators/common/z80_cb.c ../emulators/common/z80_ed.c"
MACH="$Z80 $P/zx_mem.c $P/zx_tape.c $P/zx_snap.c $P/zx_screen.c $P/zx_sound.c"
PROG="$MACH $P/zx_keys.c $P/zx_notes.c $P/zx_prog.c"
CF="-std=c11 -O2 -Wall -Wextra -Werror -Icore -I$P"
run() {
    sh $P/test_z80.sh > $B/z80.log 2>&1 || fail=1
    cat $B/z80.log
    if grep -q "^SKIP" $B/z80.log; then SKIPPED="$SKIPPED z80-rom-tests"; fi
    $CC $CF $MACH $P/test_machine.c -o $B/test_machine && $B/test_machine || fail=1
    $CC $CF $PROG $P/test_prog.c -o $B/test_prog && $B/test_prog || fail=1

    $PY $P/tools/zx_build.py --build $B > $B/build.log 2>&1 || fail=1
    tail -3 $B/build.log
    $CC $CF $PROG $P/runner.c -o $B/runner
    if [ -f $B/src/48.rom ]; then
        $CC $CF $MACH $P/test_boot.c -o $B/test_boot && $B/test_boot $B/src/48.rom || fail=1
        $PY $P/tools/check_games.py $B/runner $B || fail=1
    else echo "SKIP: ROM not fetched (no network); boot and game tests not run"; SKIPPED="$SKIPPED boot games"; fi

    sh $P/build.sh $B/zxspectrum.wasm
    echo "wasm32-freestanding -Os: zxspectrum.wasm $(wc -c < $B/zxspectrum.wasm) bytes"
    cc_strict $B/wasm_smoke $CORE_SRC $(strict_objs) $P/wasm_smoke.c
    $B/wasm_smoke $B/zxspectrum.wasm || fail=1
    if [ -f $B/src/48.rom ]; then
        grep -q "Amstrad have kindly given" $B/zxspectrum.wasm || { echo "FAIL: the program's notices lack Amstrad's sentence"; fail=1; }
        if [ -f $B/chopper-drop.tap ]; then
            $B/wasm_smoke $B/zxspectrum.wasm $B/chopper-drop.tap 0 || fail=1
            KIT=../cli/dist/tiny9-$(uname -s | tr A-Z a-z)-$(uname -m)
            if [ -x $KIT ]; then
                rm -rf $B/rawpack && $KIT pack $B/chopper-drop.tap --for zxspectrum --out $B/rawpack > /dev/null || fail=1
                "$PY" tools/pack.py --info $B/rawpack/chopper-drop.t9 | grep -q "zxspectrum" || { echo "FAIL: the packed .tap is not a data cart for zxspectrum"; fail=1; }
                [ "$(wc -c < $B/rawpack/chopper-drop.t9)" -lt 30000 ] || { echo "FAIL: a raw data cart carries more than the file"; fail=1; }
            else echo "SKIP: tiny9 CLI not built; pack --for zxspectrum not run"; SKIPPED="$SKIPPED pack-for"; fi
        fi
    fi
}
. "$ENGINE/tools/prog_test.sh"
