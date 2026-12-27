#!/bin/sh
# Поле чудес: the logic checks, the probe and the scripted screens through the headless runner (tools/prog_test.sh does the rest).
set -eu
D="$(cd "$(dirname "$0")" && pwd)"; ENGINE="$D/../../../engine"
NAME=pole-chudes; RUNNER=pole_chudes_test.c
run() {
    cat $D/bot.lua $D/logic_core.lua $D/logic_data.lua $D/logic_moves.lua $D/logic_flow.lua $D/logic_sound.lua > $OUT/logic_all.lua
    cat $D/bot.lua $D/shots.lua > $OUT/shots_all.lua
    ./$RUNNER_BIN $LUA $OUT/logic_all.lua $D/logic_tail.lua $D/probe.lua $OUT/shots_all.lua $D/measure.lua $OUT || fail=1
    for b in esp32s3-ls027b7dh01-400x240:400x240 esp32s3-st7305-400x300:400x300 esp32s3-st7305-384x168:384x168; do
        mkdir -p $OUT/${b%%:*} $D/out/scr/${b%%:*}; rm -f $OUT/${b%%:*}/*.bin
        TC_BOARD=${b%%:*} PC_ONLY=shots ./$RUNNER_BIN $LUA $OUT/logic_all.lua $D/logic_tail.lua $D/probe.lua $OUT/shots_all.lua $D/measure.lua $OUT/${b%%:*} > $OUT/${b%%:*}.log || { fail=1; tail -5 $OUT/${b%%:*}.log; }
        for f in $OUT/${b%%:*}/*.bin; do "$PY" tools/png.py $f $D/out/scr/${b%%:*}/$(basename $f .bin).png 2 ${b##*:} > /dev/null; done
    done
    python3 $D/tools/kbd_real.py $LUA "${TINY9:-../cli/dist/tiny9-linux-x86_64}" $OUT/kbd || fail=1
    sh $D/pack.sh && python3 $D/../sheet.py $D build/carts/pole-chudes.t9 02-splash-title 03-title-help 04-intro 07-decision 08-wheel 10-letter-pick 13-word-entry 16-box-pick 18-prize-ask 21-advertisement 23-top8 || fail=1
}
. "$ENGINE/tools/prog_test.sh"
