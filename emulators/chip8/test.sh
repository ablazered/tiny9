#!/bin/sh
# Tests for the CHIP-8 program (native, then wasm32 size). Usage: sh emulators/chip8/test.sh [--update-golden]
#  1. opcode unit tests (test_ops.c) and the program layer: keymap, pause/reset, screen placement, sound (test_prog.c)
#  2. Timendus chip8-test-suite ROMs (GPL-3, fetched into build/chip8/test-suite, never bundled; no network: SKIP); final screens are
#     compared by SHA-1 with verify/golden.sha1 (the screens match the suite's reference pictures)
#  3. roms/reach.json (tools/key_reach.py) is current; every imported chip8Archive cart runs 600 frames without a fault
#  4. 5 archive games with scripted input: PNG frames in build/verify/chip8/, SHA-1 compared with the golden file
#     (3 and 4 need the ROMs of chip8Archive, fetched at the pinned commit by import_archive.py --fetch; no network: SKIP)
#  5. wasm32-freestanding -Oz build, its size, and a load test in the engine's wasm3
set -eu
D="$(cd "$(dirname "$0")" && pwd)"; ENGINE="$D/../../engine"
NAME=chip8; NO_RUNNER=1
P=../emulators/chip8
B=build/chip8
GOLD=$P/verify/golden.sha1
SUITE="${C8_TEST_SUITE:-$B/test-suite}"
PROG="$P/chip8_gfx.c $P/chip8_cpu.c $P/chip8_load.c $P/chip8_rpl.c $P/chip8_prog.c"
UPDATE=0; [ "${1:-}" = "--update-golden" ] && UPDATE=1
run() {
    : > "$B/golden.new"

    cc_strict $B/test_ops -I$P $CORE_CART $PROG $P/test_ops.c
    $B/test_ops || fail=1
    cc_strict $B/test_edge -I$P $CORE_CART $PROG $P/test_edge.c
    $B/test_edge || fail=1
    cc_strict $B/test_prog -I$P $CORE_CART $PROG $P/test_prog.c
    $B/test_prog || fail=1
    cc_strict $B/runner -I$P $CORE_CART $PROG $P/runner.c
    R=$B/runner

    shot() {
        name=$1; shift
        last=$(echo "$@" | sed 's/.*--frames \([0-9]*\).*/\1/')
        $R "$@" --dump-at "$last" --out "$B/$name" > "$B/$name.log"
        mv "$B/$name-$last.bin" "$B/$name.bin"
        echo "$name $(sha1sum < "$B/$name.bin" | cut -d' ' -f1)" >> "$B/golden.new"
    }

    if [ ! -d "$SUITE/bin" ]; then
        git clone --depth 1 https://github.com/Timendus/chip8-test-suite "$SUITE" > /dev/null 2>&1 || true
    fi
    if [ -d "$SUITE/bin" ]; then
        T=$SUITE/bin
        shot ts-logo --rom $T/1-chip8-logo.ch8 --platform 0 --frames 120
        shot ts-ibm --rom $T/2-ibm-logo.ch8 --platform 0 --frames 120
        shot ts-corax --rom $T/3-corax+.ch8 --platform 0 --frames 120
        shot ts-flags --rom $T/4-flags.ch8 --platform 0 --frames 120
        shot ts-quirks-chip8 --rom $T/5-quirks.ch8 --platform 0 --tps 2000 --poke 1FF:1 --frames 700
        shot ts-quirks-schip --rom $T/5-quirks.ch8 --platform 1 --tps 2000 --poke 1FF:2 --frames 700
        shot ts-quirks-xo --rom $T/5-quirks.ch8 --platform 2 --tps 2000 --poke 1FF:3 --frames 700
        for m in 1 3 4 5; do
            shot ts-scroll-$m --rom $T/8-scrolling.ch8 --platform 1 --tps 1000 --poke 1FF:$m --frames 300
        done
        shot ts-keypad-down --rom $T/6-keypad.ch8 --keymap 12345F --poke 1FF:1 --script "10:21" --frames 40
        shot ts-keypad-up --rom $T/6-keypad.ch8 --keymap 12345F --poke 1FF:2 --script "10:21" --frames 40
        shot ts-keypad-getkey --rom $T/6-keypad.ch8 --keymap 12345F --poke 1FF:3 --script "10:2,20:0" --frames 60
        shot ts-beep --rom $T/7-beep.ch8 --platform 0 --frames 120
        grep -q "peak=[1-9]" "$B/ts-beep.log" || { echo "FAIL: beep ROM made no sound"; fail=1; }
        grep -q "peak=0$" "$B/ts-logo.log" || { echo "FAIL: logo ROM made sound"; fail=1; }
    else
        echo "SKIP: chip8-test-suite not available (no network); ROM tests not run"
    fi

    "$PY" $P/import_archive.py --fetch --carts $B/carts | tail -1
    HAVE=1; [ -f $B/carts/br8kout.t9 ] || HAVE=0
    if [ "$HAVE" -eq 0 ]; then echo "SKIP: chip8Archive ROMs not available (no network); reach table and game tests not run"; else

    cp $P/roms/reach.json "$B/reach.json"
    "$PY" $P/tools/key_reach.py --runner $R > /dev/null
    cmp -s $P/roms/reach.json "$B/reach.json" || { echo "FAIL: roms/reach.json is stale (key_reach.py rewrote it)"; fail=1; }

    n=0; faults=0
    for c in $B/carts/*.t9; do
        out=$($R --cart "$c" --frames 600) || { echo "FAIL: $c did not load"; fail=1; continue; }
        case "$out" in *halted=2*) faults=$((faults + 1)); echo "FAULT: $c: $out";; esac
        n=$((n + 1))
    done
    echo "archive carts run 600 frames: $n, faults: $faults"
    [ "$n" -gt 0 ] && [ "$faults" -eq 0 ] || fail=1

    SCRIPT=$(cat $P/verify/script.txt)
    for g in br8kout snake flightrunner danm8ku expedition; do
        $R --cart $B/carts/$g.t9 --frames 600 --script "$SCRIPT" --dump-at 60,200,400,600 --out "$B/$g" > /dev/null
        for f in 60 200 400 600; do
            echo "$g-$f $(sha1sum < "$B/$g-$f.bin" | cut -d' ' -f1)" >> "$B/golden.new"
        done
    done

    shot pause --cart $B/carts/br8kout.t9 --script "100:40" --frames 110
    fi

    if [ "$UPDATE" -eq 1 ] && { [ "$HAVE" -eq 0 ] || [ ! -d "$SUITE/bin" ]; }; then echo "no golden update: the ROMs or the test suite are missing"; fail=1
    elif [ "$UPDATE" -eq 1 ]; then cp "$B/golden.new" "$GOLD"; echo "golden updated"
    else
        sort "$B/golden.new" > "$B/golden.sorted"; sort "$GOLD" > "$B/golden.ref"
        grep -vxFf "$B/golden.ref" "$B/golden.sorted" > "$B/golden.bad" || true
        [ ! -s "$B/golden.bad" ] || { echo "FAIL: screens differ from verify/golden.sha1:"; cat "$B/golden.bad"; fail=1; }
    fi

    sh $P/build.sh "$B/chip8.wasm"
    echo "wasm32-freestanding -Oz: chip8.wasm $(wc -c < $B/chip8.wasm) bytes"
    cc_strict $B/wasm_smoke $CORE_SRC $(strict_objs) $P/wasm_smoke.c
    $B/wasm_smoke $B/chip8.wasm || fail=1
    for kind in 0 1 2; do $B/wasm_smoke $B/chip8.wasm "$(ls $P/roms/*.ch8 build/chip8/archive/roms/*.ch8 2> /dev/null | head -1)" $kind || fail=1; done
}
. "$ENGINE/tools/prog_test.sh"
