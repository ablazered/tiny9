#!/bin/sh
# Tests for the Mega Drive program. Usage: sh emulators/megadrive/test.sh
#  1. test_m68k: the small 68000 against Musashi's own instruction tests; test_md: the machine with ROMs made in the test
#  2. the wasm build and its size, a run in the engine's wasm3
#  3. test_refuse: a file that is no game and a host that is too slow, in wasm3 with the profile of the board
#  4. every shipped game: fetched, packed, its picture after a script (the pinned hash of games.json) and its cart in wasm3
# The YM2612 against ymfm: tools/ym_diff.sh (needs a checkout of ymfm).
set -eu
D="$(cd "$(dirname "$0")" && pwd)"; ENGINE="$D/../../engine"
NAME=megadrive; NO_RUNNER=1
P=../emulators/megadrive
B=build/megadrive
run() {
    CC="$CC" $PY $P/tools/fetch_core.py --build $B
    if [ ! -f $B/notices.c ]; then echo "SKIP: Musashi is not fetched (no network): nothing to test"; SKIPPED="$SKIPPED megadrive"; return 0; fi
    sh $P/build_native.sh
    $B/test_m68k $B/src/musashi/test/mc68000/*.bin || fail=1
    $B/test_md || fail=1
    sh $P/build.sh $B/megadrive.wasm
    sh $P/pack.sh $B/megadrive.t9
    cc_strict $B/wasm_smoke $CORE_SRC $(strict_objs) ../emulators/common/host_stubs.c ../emulators/common/wasm_smoke.c
    $B/wasm_smoke $B/megadrive.wasm || fail=1
    $PY $P/tools/md_build.py --program $B/megadrive.t9 > $B/build.log 2>&1 || fail=1
    cat $B/build.log
    cc_strict $B/test_refuse $CORE_SRC $(strict_objs) ../emulators/common/host_stubs.c $P/test_refuse.c
    if [ -f $B/src/games/klele-atoms.md ]; then $B/test_refuse $B/megadrive.wasm $B/src/games/klele-atoms.md || fail=1; fi
    if grep -q "^SKIP" $B/build.log; then SKIPPED="$SKIPPED some-games"; fi
    $PY $P/tools/check_games.py $B/runner $B $B/wasm_smoke || fail=1
}
. "$ENGINE/tools/prog_test.sh"
