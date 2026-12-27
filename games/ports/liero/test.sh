#!/bin/sh
# Liero: OpenLiero's TC config -> parts, the logic checks, the random-input runs and the scripted scenes through the headless runner (tools/prog_test.sh does the rest).
# The tests run the build with the map in Lua tables (parts/*_lit.lua). pack.sh ships parts/*_sheet.lua.
set -eu
D="$(cd "$(dirname "$0")" && pwd)"; ENGINE="$D/../../../engine"
NAME=liero
LUA_NAME=liero-lit; PARTS="parts/*.lua"; PARTS_SKIP='_sheet\.lua$'
prepare() { "$PY" $D/gen_data.py; }
run() {
    cat $D/data/test_cfg.lua $D/logic_test.lua $D/logic_weapons.lua $D/logic_modes.lua > $OUT/logic_all.lua
    ./$RUNNER_BIN $LUA $OUT/logic_all.lua $D/logic_tail.lua $D/probe.lua $D/shots.lua $D/measure.lua $OUT || fail=1
    sh $D/pack.sh && sh $D/tools/screens.sh || fail=1
}
. "$ENGINE/tools/prog_test.sh"
