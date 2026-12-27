#!/bin/sh
# Builds the native test tools into build/gameboy: runner (the program layer headless, with the engine's sound). Needs the fetched machine (not fetched: one line, nothing built).
set -eu
cd "$(dirname "$0")/../../engine"
P=../emulators/gameboy; B=build/gameboy
"${PY:-python3}" $P/tools/fetch_core.py --build $B
[ -f $B/notices.c ] || { echo "build_native.sh: Peanut-GB not fetched" >&2; exit 0; }
SRC="core/gfx.c core/shapes.c core/sprite.c core/text.c core/rand.c core/input.c core/sys.c core/audio.c"
sh $P/cc.sh -std=gnu11 -O2 -Wall -Wextra -Werror -DGB_TEST -Icore -I$P -isystem $B/src/peanut $P/gb_core.c $P/gb_apu.c $P/gb_sound.c $P/gb_screen.c $P/gb_save.c $P/gb_notes.c $P/gb_prog.c $B/notices.c $P/host_stubs.c $P/runner.c $SRC -o $B/runner
