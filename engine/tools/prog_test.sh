# prog_test.sh - the test of a Lua program or game made of parts; sourced at the end of its test.sh:
#
#   D="$(cd "$(dirname "$0")" && pwd)"; ENGINE="$D/../../../engine"      (games/<kind>/<game>; emulators/<name>: ENGINE="$D/../../engine")
#   NAME=rogue                      the work folder build/$NAME and the program build/lua/$NAME.lua
#   LUA_NAME=liero-lit              (optional) another file name for the program: the pack.sh of the game builds a different variant
#   PARTS="data/*.lua parts/*.lua"  what is joined into the program, in this order (default parts/*.lua)
#   PARTS_SKIP='_sheet\.lua$'       (optional) files of PARTS that are left out (an egrep pattern)
#   RUNNER=x_test.c                 the headless runner built with the engine (default ${NAME}_test.c)
#   prepare() { ... }               (optional) before the program is assembled: generated data
#   run() { ... }                   the checks: $LUA the assembled program, $RUNNER_BIN, $OUT (the work folder: *.bin frames), "$@" the arguments of
#                                   test.sh; every command that can fail ends with || fail=1
#   SHOT_PREFIX=shot_               (optional) prefix of the PNG names
#   NO_RUNNER=1                     (optional) a program in C, wasm or Python (emulators/gameboy, zxspectrum, chip8, playdate, arduboy): no Lua assembly and no runner;
#                                   run() builds and runs everything with cc_strict, strict_objs, CORE_SRC and CORE_CART below, NAME is the work folder build/$NAME
#   SKIPPED                         run() appends to it what it could not run (no network, a tool missing): the last line names it
#
# It assembles the program, builds the runner, calls run(), turns every $OUT/*.bin frame into build/verify/$NAME/<name>.png and prints OK or FAILED.
ENGINE=$(cd "$ENGINE" && pwd)
cd "$ENGINE"
. tools/env.sh
OUT=build/$NAME; LUA=build/lua/${LUA_NAME:-$NAME}.lua; RUNNER_BIN=$OUT/${NAME}_test; SHOTS=build/verify/$NAME
mkdir -p build/lua "$OUT" "$SHOTS"
rm -f "$OUT"/*.bin
if command -v prepare > /dev/null; then prepare "$@"; fi
if [ -z "${NO_RUNNER:-}" ]; then
    export PARTS PARTS_SKIP
    sh tools/assemble.sh "$D" $LUA
    $CC -std=c11 -O2 -Wall -Wextra -Icore $CORE_SRC $(native_objs) "$D/${RUNNER:-${NAME}_test.c}" -lm -o $RUNNER_BIN
fi
CORE_CART="$CORE_SRC core/cart.c core/crc32.c core/inflate.c"
strict_objs() { echo "$(third_party_objs build/obj-native -O2) $(run_objs build/obj-native '-O2 -Wall -Wextra -Werror')"; }
cc_strict() { out=$1; shift; $CC -std=c11 -O2 -Wall -Wextra -Werror -Icore "$@" -lm -o "$out"; }
SKIPPED=""
fail=0
run "$@"
for f in "$OUT"/*.bin; do
    [ -e "$f" ] || continue
    "$PY" tools/png.py "$f" "$SHOTS/${SHOT_PREFIX:-}$(basename "$f" .bin).png" 2 > /dev/null
done
[ $fail = 0 ] && echo "$NAME/test.sh: OK${SKIPPED:+ (not run:$SKIPPED)}" || { echo "$NAME/test.sh: FAILED"; exit 1; }
