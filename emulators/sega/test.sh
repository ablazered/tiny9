#!/bin/sh
# Tests for the Sega program. Usage: sh emulators/sega/test.sh [zexall]
#  1. test_sega: the machine and the program around it, with ROMs made in the test (nothing downloaded)
#  2. tools/run_roms.py: the VDP test ROM (and with the argument zexall the Z80 exerciser, about 6 minutes); SKIP without network
#     the fast loop of the Z80 (../common/z80_fast.h) against the plain core: the same registers, memory, picture and sound in the test ROM and in every fetched game
#  3. the wasm build and its size, a run in the engine's wasm3
#  4. every shipped game (tools/check_games.py; SKIP when not fetched): the pinned hash of its picture, its cart in the wasm, a ranged cart gives the same screen as a handed one, the ROM as a user's file, a 1 MiB ROM
set -eu
D="$(cd "$(dirname "$0")" && pwd)"; ENGINE="$D/../../engine"
NAME=sega; NO_RUNNER=1
P=../emulators/sega
B=build/sega
run() {
    sh $P/build_native.sh
    $B/test_sega || fail=1
    $PY $P/tools/run_roms.py $B/runner $B "$@" > $B/roms.log 2>&1 || fail=1
    cat $B/roms.log
    if grep -q "^SKIP" $B/roms.log; then SKIPPED="$SKIPPED test-roms"; fi
    sh $P/build.sh $B/sega.wasm
    sh $P/pack.sh $B/sega.t9
    cc_strict $B/wasm_smoke $CORE_SRC $(strict_objs) ../emulators/common/host_stubs.c ../emulators/common/wasm_smoke.c
    $B/wasm_smoke $B/sega.wasm || fail=1
    $PY $P/tools/sega_build.py --program $B/sega.t9 > $B/build.log 2>&1 || fail=1
    cat $B/build.log
    if grep -q "^SKIP" $B/build.log; then SKIPPED="$SKIPPED some-games"; fi
    $PY $P/tools/check_games.py $B/runner $B $B/wasm_smoke > $B/games.log 2>&1 || fail=1
    cat $B/games.log
    for r in $B/testroms/VDPTEST.sms $B/src/games/*.sms $B/src/games/*.gg $B/src/games/*.sg; do
        [ -f "$r" ] || continue
        $B/diff_fast "$r" 3000 > $B/diff_fast.log; $B/diff_slow "$r" 3000 > $B/diff_slow.log
        if [ -s $B/diff_fast.log ] && cmp -s $B/diff_fast.log $B/diff_slow.log; then echo "PASS the two Z80 loops agree: $(basename "$r")"; else echo "FAIL the two Z80 loops differ: $(basename "$r")"; fail=1; fi
    done
    if grep -q "^SKIP" $B/games.log; then SKIPPED="$SKIPPED some-games"; fi
}
. "$ENGINE/tools/prog_test.sh"
