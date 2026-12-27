#!/bin/sh
# Arduboy carts (emulators/arduboy/README.md). Builds ab_run (the engine's wasm3 + core, headless), the carts (emulators/arduboy/tools/arduboy_build.py),
# and runs every game: boots, no error, reacts to its buttons, cost per frame, save area.
set -eu
D="$(cd "$(dirname "$0")" && pwd)"; ENGINE="$D/../../engine"
NAME=arduboy; NO_RUNNER=1
B=build/arduboy
run() {
    mkdir -p $B/test
    cc_strict $B/test/ab_run $CORE_SRC core/cart.c core/crc32.c $(strict_objs) ../emulators/arduboy/test/ab_run.c
    echo built $B/test/ab_run
    python3 ../emulators/arduboy/tools/arduboy_build.py
    if ! ls $B/carts/ab-*.t9 > /dev/null 2>&1; then echo "SKIP: no Arduboy games built (their sources are fetched at build; no network)"; SKIPPED="$SKIPPED games"; return 0; fi
    python3 ../emulators/arduboy/test/check_games.py || fail=1
}
. "$ENGINE/tools/prog_test.sh"
