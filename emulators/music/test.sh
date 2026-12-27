#!/bin/sh
# Tests for the music player. Usage: sh emulators/music/test.sh
#  1. the modules of games.json (fetched at their pinned SHA-256 by tools/music_build.py; no network: SKIP): every note and every row time of mus_mod.c and mus_time.c
#     equal to the engine's module player (test_time.c against third_party/ibxm)
#  2. every module cart in the wasm module (runner.c, the engine's wasm3): it plays (sound peak above 0), draws its screen, no program error; a shot of each
#  3. a module file as it is (cart_file: "mod xm s3m"), RIGHT and LEFT through the set, the screens 480x320 and 128x64, and the row shown against the sound (a module with single hits on known rows, under one frame: tools/music_sync.py)
#  4. wasm32-freestanding -Oz build and its size
set -eu
D="$(cd "$(dirname "$0")" && pwd)"; ENGINE="$D/../../engine"
NAME=music; NO_RUNNER=1
P=../emulators/music
B=build/music
run() {
    sh $P/build.sh $B/music.wasm
    echo "wasm32-freestanding -Oz: music.wasm $(wc -c < $B/music.wasm) bytes"
    cc_strict $B/test_time -I$P $P/test_time.c $P/mus_time.c $P/mus_mod.c
    cc_strict $B/runner $CORE_SRC $(strict_objs) $P/runner.c
    "$PY" -W ignore $P/tools/music_build.py --build $B || fail=1
    ids=$("$PY" -c "import json; print(*[g['id'] for g in json.load(open('$P/games.json'))['modules']])")
    have=0
    for id in $ids; do [ -f $B/carts/$id.body ] && have=$((have + 1)); done
    if [ "$have" -eq 0 ]; then SKIPPED="$SKIPPED modules (no network)"; return; fi
    $B/test_time $(for id in $ids; do ls $B/src/$id.* 2> /dev/null; done) > $B/test_time.log || { cat $B/test_time.log; fail=1; }
    echo "modules read and timed as the engine plays them: $(grep -c '^ok' $B/test_time.log)"
    n=0
    for id in $ids; do
        [ -f $B/carts/$id.body ] || continue
        out=$($B/runner $B/music.wasm $B/carts/$id.body --frames 150 --shot 150 --out $B/$id) || { echo "FAIL: $id: $out"; fail=1; continue; }
        echo "$out" | grep -q "sound_peak=[1-9]" || { echo "FAIL: $id made no sound: $out"; fail=1; }
        echo "$out" | grep -q "error=none" || { echo "FAIL: $id: $out"; fail=1; }
        ink=$(echo "$out" | sed 's/.*ink=\([0-9]*\).*/\1/'); [ "$ink" -gt 3000 ] || { echo "FAIL: $id drew $ink pixels"; fail=1; }
        n=$((n + 1))
    done
    echo "module carts played: $n"
    first=$(echo $ids | cut -d' ' -f1); second=$(echo $ids | cut -d' ' -f2)
    xm=$(ls $B/src/*.xm | head -1)
    $B/runner $B/music.wasm "$xm" --file 1 --frames 90 | grep -q "sound_peak=[1-9].*error=none" || { echo "FAIL: a .xm file as it is"; fail=1; }
    title() { $B/runner $B/music.wasm "$@" --set $B/carts --box 0,0,240,18 | sed 's/.*box_hash=\([0-9a-f]*\).*/\1/'; }
    t1=$(title $B/carts/$first.body --frames 30); t2=$(title $B/carts/$second.body --frames 30)
    [ "$t1" != "$t2" ] || { echo "FAIL: $first and $second show the same title"; fail=1; }
    [ "$(title $B/carts/$first.body --frames 30 --keys 1:right)" = "$t2" ] || { echo "FAIL: RIGHT from $first does not show $second"; fail=1; }
    [ "$(title $B/carts/$first.body --frames 30 --keys 1:right,10:left)" = "$t1" ] || { echo "FAIL: RIGHT and LEFT do not come back to $first"; fail=1; }
    mkdir -p $B/pause
    $B/runner $B/music.wasm $B/carts/$first.body --frames 130 --wav $B/pause/ref.wav > /dev/null
    $B/runner $B/music.wasm $B/carts/$first.body --frames 130 --keys 45:a,90:a --shot 60,85,130 --wav $B/pause/paused.wav --out $B/pause/s > /dev/null || fail=1
    "$PY" - $B/pause <<'PY' || { echo "FAIL: pause and resume of the player"; fail=1; }
import sys
d = sys.argv[1]
f = 22050 // 30
w = {n: open(f"{d}/{n}.wav", "rb").read()[44:] for n in ("ref", "paused")}
pause, resume, n = 45 * f * 2, 90 * f * 2, 30 * f * 2
assert w["paused"][:pause] == w["ref"][:pause], "sound before the pause differs"
assert max(w["paused"][pause:resume]) == 0 and min(w["paused"][pause:resume]) == 0, "sound while paused"
assert w["paused"][resume:resume + n] == w["ref"][pause:pause + n], "the sound after the pause is not where it stopped"
def rows(name):                                       # the header (time, order, pattern, row) and the pattern view; the level bars and the foot scroller keep moving by themselves
    img = open(f"{d}/{name}.bin", "rb").read()
    return img[:33 * 50] + img[45 * 50:208 * 50]       # 400x240: 50 bytes a row, 32 rows of foot
assert rows("s-60") == rows("s-85"), "the row shown moved while paused"
assert rows("s-85") != rows("s-130"), "the row did not move after the resume"
PY
    echo "player: A pauses (silence, screen still) and goes on from the same place"
    mkdir -p $B/sync
    "$PY" $P/tools/music_sync.py $B/runner $B/music.wasm $B/sync > $B/sync.log || { cat $B/sync.log; echo "FAIL: the row shown is a frame or more from the sound"; fail=1; }
    echo "$(tail -1 $B/sync.log)"
    for size in 480x320 128x64; do
        $B/runner $B/music.wasm $B/carts/$first.body --size $size --frames 150 --shot 150 --out $B/size-$size | grep -q "error=none" || { echo "FAIL: screen $size"; fail=1; }
        "$PY" tools/png.py $B/size-$size-150.bin $SHOTS/size-$size.png 2 $size > /dev/null
        rm -f $B/size-$size-150.bin
    done
}
. "$ENGINE/tools/prog_test.sh"
