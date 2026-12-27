#!/bin/sh
# Tests for the NES program. Usage: sh emulators/nes/test.sh
#  1. test_nes: the program around the machine, from hand-made ROMs (tools/mk_test_roms.py, nothing downloaded): the boards NROM, MMC1, UxROM, CNROM, MMC3 and AxROM through their bank registers,
#     the picture (backdrop = 0, color + 1), frame skip, PAL, the sound rate, the battery save, the refusals, a ranged cart (needs the machine fetched)
#  2. the wasm build, its size, a load + run in the engine's wasm3 with a data cart through tc_run_wasm_data, and the battery save of a made-up cartridge in it
#  3. every shipped game (tools/check_games.py; SKIP when not fetched; a partial fetch is named in the last line): the machine's picture hash is the pinned one, the cart starts in the wasm and makes sound,
#     a ranged cart leaves the same screen as a handed one, a 1 MiB ROM as a ranged data cart
set -eu
D="$(cd "$(dirname "$0")" && pwd)"; ENGINE="$D/../../engine"
NAME=nes; NO_RUNNER=1
P=../emulators/nes
B=build/nes
run() {
    mkdir -p $B/shots
    "$PY" $P/tools/fetch_core.py --build $B
    if [ ! -f $B/notices.c ]; then echo "SKIP: the NES machine is not fetched (no network): nothing to test"; SKIPPED="$SKIPPED nes-machine"; return 0; fi
    sh $P/build_native.sh
    "$PY" $P/tools/mk_test_roms.py $B/testroms
    $B/test_nes $B/testroms > $B/test_nes.log 2>&1 || fail=1
    cat $B/test_nes.log
    "$PY" $P/tools/diff_cpu.py $B || fail=1

    sh $P/build.sh $B/nes.wasm
    echo "wasm32-freestanding -Os: nes.wasm $(wc -c < $B/nes.wasm) bytes"
    sh $P/pack.sh $B/nes.t9
    cc_strict $B/wasm_smoke $CORE_SRC $(strict_objs) ../emulators/common/host_stubs.c ../emulators/common/wasm_smoke.c
    $B/wasm_smoke $B/nes.wasm || fail=1
    "$PY" -c "
import sys
sys.path.insert(0, '$P/tools')
from nes_body import body
open('$B/save.body', 'wb').write(body(open('$B/testroms/battery.nes', 'rb').read()))
"
    cc_strict $B/save_smoke $CORE_SRC $(strict_objs) ../emulators/common/host_stubs.c $P/save_smoke.c
    $B/save_smoke $B/nes.wasm $B/save.body || fail=1

    $PY $P/tools/nes_build.py --program $B/nes.t9 > $B/build.log 2>&1 || fail=1
    cat $B/build.log
    if grep -q "WARNING" $B/build.log; then SKIPPED="$SKIPPED some-games"; fi
    if ls $B/src/games/*.nes > /dev/null 2>&1; then
        $PY $P/tools/check_games.py $B/runner $B $B/wasm_smoke > $B/games.log 2>&1 || fail=1
        cat $B/games.log
        if grep -q "^SKIP" $B/games.log; then SKIPPED="$SKIPPED some-games"; fi
    else echo "SKIP: no game fetched (no network); the game tests are not run"; SKIPPED="$SKIPPED games"; fi
}
. "$ENGINE/tools/prog_test.sh"
