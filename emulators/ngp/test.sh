#!/bin/sh
# Tests for the Neo Geo Pocket program. Usage: sh emulators/ngp/test.sh
#  1. test_ngp: the machine and the program around it, with ROMs made in the test (the BIOS is fetched: bios.json)
#     fast_slow: random programs on the processor with and without its fast instructions: all registers, flags, memory and time are equal
#  2. the wasm build and its size, a run in the engine's wasm3
#  3. every shipped game (tools/check_games.py; SKIP when not fetched): the pinned hash of its picture, its cart in the wasm, a ranged cart gives the same screen as a handed one, the ROM as a user's file, a ROM of 1.5 MB
# tests/diff.sh compares the processor and whole games with NgpCraft Emulator; it needs git, network and a few minutes, and is not run from here.
set -eu
D="$(cd "$(dirname "$0")" && pwd)"; ENGINE="$D/../../engine"
NAME=ngp; NO_RUNNER=1
P=../emulators/ngp
B=build/ngp
run() {
    sh $P/build_native.sh
    if [ ! -f $B/runner ]; then SKIPPED="$SKIPPED everything(no-network)"; return 0; fi
    $B/test_ngp || fail=1
    $B/fast_slow 2000 1 || fail=1
    sh $P/build.sh $B/ngp.wasm
    sh $P/pack.sh $B/ngp.t9
    cc_strict $B/wasm_smoke $CORE_SRC $(strict_objs) ../emulators/common/host_stubs.c $P/wasm_smoke.c
    $B/wasm_smoke $B/ngp.wasm || fail=1
    $PY $P/tools/ngp_build.py --program $B/ngp.t9 > $B/build.log 2>&1 || fail=1
    cat $B/build.log
    if grep -q "^SKIP" $B/build.log; then SKIPPED="$SKIPPED some-games"; fi
    $PY $P/tools/check_games.py $B/runner $B $B/wasm_smoke > $B/games.log 2>&1 || fail=1
    cat $B/games.log
    if grep -q "^SKIP" $B/games.log; then SKIPPED="$SKIPPED some-games"; fi
}
. "$ENGINE/tools/prog_test.sh"
