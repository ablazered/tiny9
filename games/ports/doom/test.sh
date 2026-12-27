#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
# Doom: the cart against an x86 build of the same Doom, and the real loop through `tiny9 run`.
#  1. frame hashes: tests/ref.c (x86, the toolchain's C library, the WAD through stdio) and the cart's test build in the engine's wasm3 (tests/runner.c,
#     port/libc, the WAD through data_read) play tests/play.keys (title, menu, E1M1 with the melt, walking and firing); every hashed update must be equal
#     in both, from the first picture of the title to the last update. The x86 side is the Doom code with a C library and a file system not made here.
#  2. the cut WAD against the whole WAD in the x86 build (E1M1 looks the same).
#  3. a save in the cart read back from the save area, and its load.
#  4. sleep() before a hibernation snapshot.
#  5. a late board and random buttons: 24 runs that leave out different pictures and choose different skills, with the memory limit of the boards.
#  6. `tiny9 run` of the packed carts with the same keys: no program error, the pictures change; shots of the title, the start of E1M1 and the fight
#     (build/verify/doom). The verdict on speed is left out: the chip model does not price machine code.
# No network: SKIP. usage: sh games/ports/doom/test.sh
set -eu
D="$(cd "$(dirname "$0")" && pwd)"; ENGINE="$D/../../../engine"
NAME=doom; NO_RUNNER=1
run() {
    B=build/doom; S=$B/src/doomgeneric; K=$D/tests/play.keys; N=440
    sh "$D/pack.sh" > /dev/null || { fail=1; return; }
    if [ ! -f $B/src/.pinned ] || [ ! -f $B/freedoom1-cut.wad ]; then SKIPPED="$SKIPPED doom (no network)"; return; fi
    sh "$D/build.sh" $B/doom-test.wasm -DDOOM_FRAME_HASH > /dev/null
    [ $B/robj/.pinned -nt $B/src/.pinned ] || rm -rf $B/robj
    mkdir -p $B/robj; touch $B/robj/.pinned
    AUDIO="$D/port/doom_loop.c $D/port/doom_sfx.c $D/port/doom_opl.c $D/port/doom_save.c $D/tests/ref_audio.c"
    for f in i_oplmusic midifile dbopl; do o=$B/robj/opl_$f.o; [ "$o" -nt $B/opl/$f.c ] || $CC -target x86-linux-musl -std=gnu11 -O2 -w -DCMAP256 -DDOOMGENERIC_RESX=320 -DDOOMGENERIC_RESY=200 -DFEATURE_SOUND -DDOOMGENERIC_NO_SDL -DDOOMGENERIC_OPL_MUSIC -I$S -I$B/opl -include $D/port/opl_compat.h -include $B/opl/dbopl_rates.inc -DDBOPL_ATTACK_RATES=DA_ATTACK_RATES_22050 -DMIDIFILE_COMPACT -c $B/opl/$f.c -o $o; done
    for f in $(cd $S && ls *.c | grep -v -E '^doomgeneric_|^i_sdl|^i_allegro'); do
        o=$B/robj/${f%.c}.o; [ "$o" -nt "$S/$f" ] || $CC -target x86-linux-musl -std=gnu11 -O2 -w -DCMAP256 -DDOOMGENERIC_RESX=320 -DDOOMGENERIC_RESY=200 -DDOOMGENERIC_NO_SCREENBUFFER -DFEATURE_SOUND -DDOOMGENERIC_NO_SDL -DDOOMGENERIC_OPL_MUSIC -I$S -I$B/opl -c "$S/$f" -o "$o"
    done
    $CC -target x86-linux-musl -std=gnu11 -O2 -Wall -Wextra -Werror -DCMAP256 -DDOOMGENERIC_RESX=320 -DDOOMGENERIC_RESY=200 -DDOOMGENERIC_NO_SCREENBUFFER -DFEATURE_SOUND -DDOOMGENERIC_NO_SDL -DDOOMGENERIC_OPL_MUSIC -Wno-unknown-attributes -I$B/opl -I$S -I$D/port -I$D/tests -I$ENGINE/include \
        $B/robj/*.o $AUDIO "$D/tests/ref.c" -o $B/ref
    cc_strict $B/runner -I$D/port -I$D/tests $CORE_SRC $(strict_objs) "$D/tests/runner.c"
    rm -rf $B/refrun; mkdir -p $B/refrun
    ln -s ../freedoom1-cut.wad $B/refrun/freedoom1.wad     # Doom identifies the IWAD by its file name, so the link has the name that the cart opens.
    (cd $B/refrun && ../ref freedoom1.wad "$K" $N > ../ref.log 2>&1) || { echo "FAIL: the x86 reference: $(tail -c 300 $B/ref.log)"; fail=1; return; }
    grep '^H ' $B/ref.log > $B/ref.txt || true
    $B/runner $B/doom-test.wasm $B/freedoom1-cut.wad "$K" $N --shot 30,150,300,400 --out $OUT/run > $B/cart.txt || { echo "FAIL: the cart: $(tail -1 $B/cart.txt)"; fail=1; }
    grep '^H ' $B/cart.txt > $B/cart-hashes.txt || true
    n=$(wc -l < $B/ref.txt)
    st=$(awk 'NR == FNR { a[$2] = $4; next } a[$2] != $4' $B/ref.txt $B/cart-hashes.txt | wc -l)
    px=$(awk 'NR == FNR { a[$2] = $3; next } a[$2] != $3' $B/ref.txt $B/cart-hashes.txt | wc -l)
    if [ "$n" -lt $((N - 20)) ] || [ "$(wc -l < $B/cart-hashes.txt)" -ne "$n" ] || [ "$st" -ne 0 ] || [ "$px" -gt 3 ]; then
        echo "FAIL: the cart against the x86 build: $n updates, game state differs in $st, pictures in $px: $(diff $B/ref.txt $B/cart-hashes.txt | head -3 | tr '\n' ' ')"; fail=1
    else
        echo "frame hashes: game state of $n updates equal to the x86 build, $px pictures differ in single pixels ($(sort -u -k3,3 $B/ref.txt | wc -l) different pictures)"
    fi
    # Up to 4 E1M1 pictures may differ between the cut WAD and the full WAD in single pixels, where Doom reads beyond a sprite post.
    $CC -target x86-linux-musl -std=gnu11 -O2 -Wall -Wextra -Werror -DDL_ZONE_KB=4096 -DCMAP256 -DDOOMGENERIC_RESX=320 -DDOOMGENERIC_RESY=200 -DDOOMGENERIC_NO_SCREENBUFFER -DFEATURE_SOUND -DDOOMGENERIC_NO_SDL -DDOOMGENERIC_OPL_MUSIC -Wno-unknown-attributes -I$B/opl -I$S -I$D/port -I$D/tests -I$ENGINE/include \
        $B/robj/*.o $AUDIO "$D/tests/ref.c" -o $B/ref-full
    rm -rf $B/fullrun; mkdir -p $B/fullrun; ln -s ../freedoom/freedoom1.wad $B/fullrun/freedoom1.wad
    (cd $B/fullrun && ../ref-full freedoom1.wad "$K" $N > ../full.log 2>&1) || { echo "FAIL: the x86 build with the whole WAD: $(tail -c 300 $B/full.log)"; fail=1; }
    grep '^H ' $B/full.log > $B/full.txt || true
    d=$(awk 'NR == FNR { a[$2] = $3; next } $2 >= 100 && a[$2] != $3' $B/ref.txt $B/full.txt | wc -l)
    if [ "$d" -gt 4 ]; then echo "FAIL: E1M1 with the cut WAD differs from the whole WAD in $d pictures"; fail=1; else echo "cut WAD: E1M1 differs from the whole WAD in $d pictures (single pixels)"; fi
    sh "$D/build.sh" $B/doom-save.wasm "-DDOOM_FRAME_HASH -DDOOM_SAVE_TEST" > /dev/null
    $B/runner $B/doom-save.wasm $B/freedoom1-cut.wad "$K" 520 > $B/save.txt 2>&1 || { echo "FAIL: the save test: $(grep -v '^H ' $B/save.txt | tail -2 | tr '\n' ' ')"; fail=1; }
    if grep -q 'SAVETEST same' $B/save.txt; then echo "save: $(grep -o 'same bytes [0-9]* used [0-9]*' $B/save.txt) of the 65536-byte save area, loaded again"; else echo "FAIL: save: $(grep -o 'SAVETEST.*' $B/save.txt)"; fail=1; fi
    sh "$D/build.sh" $B/doom-sleep.wasm "-DDOOM_FRAME_HASH -DDOOM_SLEEP_TEST" > /dev/null
    sh "$D/build.sh" $B/doom-test.wasm -DDOOM_FRAME_HASH > /dev/null
    $B/runner $B/doom-sleep.wasm $B/freedoom1-cut.wad "$D/tests/bench.keys" 1750 > $B/sleep.txt 2>&1 || { echo "FAIL: sleep: $(tail -1 $B/sleep.txt)"; fail=1; }
    $B/runner $B/doom-test.wasm $B/freedoom1-cut.wad "$D/tests/bench.keys" 1750 > $B/nosleep.txt 2>&1 || { echo "FAIL: the bench walk: $(tail -1 $B/nosleep.txt)"; fail=1; }
    sd=$(awk 'NR == FNR { a[$2] = $4; next } /^H / && a[$2] != $4' $B/nosleep.txt $B/sleep.txt | wc -l)
    zp=$(grep -o 'zero pages [0-9]* before, [0-9]* after, of [0-9]*' $B/sleep.txt)
    if [ "$sd" -eq 0 ] && [ -n "$zp" ] && [ "$(echo $zp | awk '{print ($5 > $3)}')" = 1 ]; then echo "sleep: $zp, the game goes on as without it"; else echo "FAIL: sleep: state differs in $sd updates, $zp"; fail=1; fi
    late=0
    for s in $(seq 1 24); do
        $B/runner $B/doom.wasm $B/freedoom1-cut.wad "$D/tests/bench.keys" 1200 --mash $s --lag $s --heap 2624 > $B/late.txt 2>&1 || { echo "FAIL: late board, run $s: $(grep -v '^H ' $B/late.txt | tail -3 | tr '\n' ' ')"; late=$((late + 1)); fail=1; }
    done
    [ $late = 0 ] && echo "late board: 24 runs with other pictures and other buttons, no program error"
    T="${TINY9:-../cli/dist/tiny9-linux-x86_64}"
    rm -rf $B/run; mkdir -p $B/run
    "$T" run build/carts/freedoom1.t9 --target build/carts/doom.t9 --frames $N --input "$K" --shots 30,150,300,400 --out $B/run > $B/run/report.txt 2>&1 || true
    "$PY" - $B/run/report.txt <<'PY' || fail=1
import json, sys
r = json.loads(open(sys.argv[1]).read())
bad = [p for p in r["problems"] if not p.startswith("too slow")]
s = r["screen"]
if r["run_error"] or bad or s["blank"] or s["distinct_images"] < 20:
    sys.exit(f"FAIL: tiny9 run: error {r['run_error']}, problems {bad}, distinct pictures {s['distinct_images']}")
print(f"tiny9 run: {r['frames_run']} frames, {s['distinct_images']} different pictures, no program error")
PY
    for f in 30 150 300 400; do cp $B/run/f$f.png $SHOTS/run-$f.png 2> /dev/null || true; done
}
. "$ENGINE/tools/prog_test.sh"
