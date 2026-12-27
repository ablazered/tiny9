#!/bin/sh
# Tests for the Game Boy program. Usage: sh emulators/gameboy/test.sh
#  1. test_apu: the sound unit at register level, the sync from the machine's divider and the pitch given to the sound layer, against values worked out from Pan Docs (no download needed)
#  2. test_gb: the program around Peanut-GB (picture, frame skip, battery save once a second, sound registers through the core's hooks) from hand-made cartridges (needs Peanut-GB fetched)
#  3. blargg cpu_instrs, instr_timing, dmg_sound, halt_bug and dmg-acid2 (tools/run_roms.py: fetched, pinned SHA-256; not fetched = SKIP; fetched but different = FAIL; the known fails of roms.json are named)
#  4. the wasm build, its size, a load + run in the engine's wasm3 with a data cart through tc_run_wasm_data, and the battery save of a made-up cartridge in it
#  5. every shipped game: starts, shows a picture, makes sound (tools/check_games.py; SKIP when not fetched; a partial fetch is named in the last line)
set -eu
D="$(cd "$(dirname "$0")" && pwd)"; ENGINE="$D/../../engine"
NAME=gameboy; NO_RUNNER=1
P=../emulators/gameboy
B=build/gameboy
run() {
    mkdir -p $B/shots
    "$PY" $P/tools/fetch_core.py --build $B
    CF="-std=gnu11 -O2 -Wall -Wextra -Werror -DGB_TEST -Icore -I$P -isystem $B/src/peanut"
    sh $P/cc.sh $CF $P/gb_apu.c $P/gb_sound.c $P/host_stubs.c $P/test_apu.c $CORE_SRC -o $B/test_apu
    $B/test_apu > $B/test_apu.log 2>&1 || fail=1
    cat $B/test_apu.log
    if [ ! -f $B/notices.c ]; then echo "SKIP: Peanut-GB not fetched (no network): everything below needs it"; echo "gameboy: test_apu only (not run, no network: peanut)"; return 0; fi
    sh $P/cc.sh $CF $P/gb_core.c $P/gb_apu.c $P/gb_sound.c $P/gb_screen.c $P/gb_save.c $P/gb_notes.c $P/gb_prog.c $B/notices.c $P/host_stubs.c $P/test_gb.c $CORE_SRC -o $B/test_gb
    $B/test_gb > $B/test_gb.log 2>&1 || fail=1
    cat $B/test_gb.log

    sh $P/build_native.sh
    $PY $P/tools/run_roms.py $B/runner > $B/roms.log 2>&1 || fail=1
    cat $B/roms.log
    if grep -q "^SKIP" $B/roms.log; then SKIPPED="$SKIPPED test-roms"; fi

    sh $P/build.sh $B/gameboy.wasm
    echo "wasm32-freestanding -Os: gameboy.wasm $(wc -c < $B/gameboy.wasm) bytes"
    cc_strict $B/wasm_smoke $CORE_SRC $(strict_objs) $P/host_stubs.c $P/wasm_smoke.c
    $B/wasm_smoke $B/gameboy.wasm || fail=1
    "$PY" -c "
import sys
sys.path.insert(0, '$P/tools')
from gb_body import body
rom = bytearray(32768)
rom[0x100:0x103] = bytes([0xC3, 0x50, 0x01])
rom[0x134:0x13A] = b'SAVETE'
rom[0x147], rom[0x148], rom[0x149] = 3, 0, 2
c = 0
for i in range(0x134, 0x14D): c = (c - rom[i] - 1) & 255
rom[0x14D] = c
rom[0x150:0x15C] = bytes([0x3E, 0x0A, 0xEA, 0x00, 0x00, 0x3E, 0x42, 0xEA, 0x00, 0xA0, 0x18, 0xFE])
open('$B/save.body', 'wb').write(body(bytes(rom)))
"
    cc_strict $B/save_smoke $CORE_SRC $(strict_objs) $P/host_stubs.c $P/save_smoke.c
    $B/save_smoke $B/gameboy.wasm $B/save.body || fail=1

    $PY $P/tools/gb_build.py > $B/build.log 2>&1 || fail=1
    cat $B/build.log
    if grep -q "WARNING" $B/build.log; then SKIPPED="$SKIPPED some-games"; fi
    if ls $B/src/games/*.gb > /dev/null 2>&1; then
        $PY $P/tools/check_games.py $B/runner $B $B/wasm_smoke > $B/games.log 2>&1 || fail=1
        cat $B/games.log
        if grep -q "^SKIP" $B/games.log; then SKIPPED="$SKIPPED some-games"; fi
    else echo "SKIP: no game fetched (no network); the game tests are not run"; SKIPPED="$SKIPPED games"; fi
}
. "$ENGINE/tools/prog_test.sh"
