#!/bin/sh
# Builds the `tiny9` CLI from the real engine core (../engine/core, ../engine/third_party) with zig cc: static, no dependencies.
# usage: sh cli/build.sh [linux-x86_64 linux-aarch64 macos-aarch64 macos-x86_64 windows-x86_64]   (default: all five)
# output: cli/dist/tiny9-<os>-<arch>[.exe]; objects in cli/build/. Needs only `python -m ziglang` (the ziglang package).
set -eu
KIT=$(cd "$(dirname "$0")" && pwd)
cd "$KIT/../engine"
export ZIG_GLOBAL_CACHE_DIR="$KIT/.zig-cache" ZIG_LOCAL_CACHE_DIR="$KIT/.zig-cache"
PY="${PY:-$PWD/../.venv/bin/python}"
# Keep this list of core files the same as in engine/tests/run.sh.
SRC="core/gfx.c core/shapes.c core/sprite.c core/text.c core/rand.c core/input.c core/sys.c core/audio.c core/host_heap.c"
KSRC=$(ls "$KIT"/src/*.c | grep -v docs_data.c)
. tools/sources.sh
"$PY" tools/prelude_code.py --check
mkdir -p "$KIT/build" "$KIT/dist"
sh ../emulators/chip8/build.sh build/chip8/chip8.wasm
sh ../emulators/chip8/pack.sh "$KIT/build/chip8.t9"
PY="$PY" sh tools/instruments.sh "$KIT/build/instruments.t9"
"$PY" "$KIT/gen_targets.py" "$KIT/build/targets_data.c" "$KIT/build/instruments.t9" chip8="$KIT/build/chip8.t9"
"$PY" "$KIT/gen_docs.py" "$KIT/build/docs_data.c" ../ai/ai.md ../ai/ai-advanced.md ../ai/polish-checklist.md ../ai/skill/make-tiny9-game/SKILL.md \
    ../ai/prompts/short.md ../ai/prompts/critique.md ../ai/prompts/art.md ../ai/prompts/genres.md ../ai/prompts/demake.md ../ai/prompts/advanced-graphics.md ../docs/api.md include/tc_api.h
"$PY" "$KIT/gen_examples.py" "$KIT/build/examples_data.c"
targets="${*:-linux-x86_64 linux-aarch64 macos-aarch64 macos-x86_64 windows-x86_64}"
for t in $targets; do
    case $t in
        linux-x86_64) zt=x86_64-linux-musl; ext="" ;;
        linux-aarch64) zt=aarch64-linux-musl; ext="" ;;
        macos-aarch64) zt=aarch64-macos; ext="" ;;
        macos-x86_64) zt=x86_64-macos; ext="" ;;
        windows-x86_64) zt=x86_64-windows-gnu; ext=".exe" ;;
        *) echo "unknown target $t" >&2; exit 2 ;;
    esac
    CC="$PY -m ziglang cc -target $zt -ffp-contract=off"      # Without -ffp-contract=off, ARM fuses multiply and add, and the last bits differ from those of the web page and a board.
    objs="$(third_party_objs "$KIT/build/obj-$t" -O2) $(run_objs "$KIT/build/obj-$t-run" "-O2 -Wall -Wextra" -O2 -D_FORTIFY_SOURCE=0) $(launch_objs "$KIT/build/obj-$t-run" "-O2 -Wall -Wextra" -O2 -D_FORTIFY_SOURCE=0)"
    $CC -std=c11 -O2 -Wall -Wextra -D_POSIX_C_SOURCE=200809L -D_FORTIFY_SOURCE=0 -DTC_ARENA_HOST=1 -DTC_SCREEN_HOST=1 -DTC_LEASE_HOST=1 $LUA_FLAGS -Icore -I"$KIT/src" $SRC $KSRC "$KIT/build/docs_data.c" "$KIT/build/targets_data.c" "$KIT/build/examples_data.c" $objs -s -lm -o "$KIT/dist/tiny9-$t$ext"
    rm -f "$KIT/dist/tiny9-$t.pdb" "$KIT/dist/tiny9-$t.lib"
    echo "built dist/tiny9-$t$ext ($(wc -c < "$KIT/dist/tiny9-$t$ext") bytes)"
done
