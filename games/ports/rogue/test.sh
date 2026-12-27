#!/bin/sh
# Rogue: the tests of tests/ (t_*.lua) and the random-input runs through the headless runner (tools/prog_test.sh does the rest).
# usage: sh games/ports/rogue/test.sh [test-name ...]   (no names: all tests/t_*.lua and the random-input runs)
set -eu
D="$(cd "$(dirname "$0")" && pwd)"; ENGINE="$D/../../../engine"
NAME=rogue
# ROGUE_SRC: path to the Rogue 5.4.4 sources. If unset, the existing generated files in parts/ are used.
prepare() { if [ -n "${ROGUE_SRC:-}" ]; then python3 $D/tools/gen_data.py "$ROGUE_SRC" $D/parts 2>/dev/null || true; fi; }
run() {
    if [ $# -gt 0 ]; then TESTS="$*"; else TESTS=$(cd $D/tests && ls t_*.lua | sed 's/\.lua$//'); fi
    for t in $TESTS; do
        # Each test gets only the golden tables that the test reads. All tables plus the game exceed the 2424 KB Lua heap of an ESP32-S3.
        G=""; for g in $D/tests/golden_*.lua; do v=$(grep -o -m1 '^[A-Z_]* *=' $g | tr -d ' ='); grep -q "\b$v\b" $D/tests/$t.lua && G="$G $g"; done
        cat $D/tests/lib*.lua $G $D/tests/$t.lua > $OUT/$t.lua
        F=$(sed -n 's/^-- frames: //p' $D/tests/$t.lua | head -1)
        ./$RUNNER_BIN $LUA $OUT logic $OUT/$t.lua ${F:-20000} || fail=1
    done
    if [ $# -eq 0 ]; then
        for s in 11 12 13 14 15 16; do ./$RUNNER_BIN $LUA $OUT random $s 20000 || fail=1; done
        python3 $D/tools/kbd_real.py $LUA "${TINY9:-../cli/dist/tiny9-linux-x86_64}" $OUT/kbd || fail=1
        sh $D/pack.sh && sh $D/tools/screens.sh || fail=1
    fi
}
. "$ENGINE/tools/prog_test.sh"
