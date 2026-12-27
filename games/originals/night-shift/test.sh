#!/bin/sh
# test.sh: the pause, the save and the last screen, then the whole career played by its buttons on three screens (test/), then the program in the console on three boards: the tool cannot give a C program its data cart, so there it only says that the city is missing
set -eu
cd "$(dirname "$0")"; F=$PWD; R=${ROOT:-../../..}; mkdir -p build
( cd "$R/engine"; . tools/env.sh; for t in pause save won career; do $CC -std=gnu11 -O2 -w -fno-builtin -ffp-contract=off -fno-sanitize=undefined -Iinclude -Icore "$F/test/$t.c" "$F/test/engine.c" $CORE_SRC core/inflate.c -o "$F/build/$t" -lm; done )
for s in "400 240" "400 300" "240 168"; do ./build/pause $s; ./build/won $s 1; done
rm -f build/test.sav; SAVE=build/test.sav ./build/save | tail -n 1
for s in "400 240" "400 300" "240 168"; do rm -f build/test.sav; SAVE=build/test.sav ./build/career $s | tail -n 1; done
OUT=build sh pack.sh
T=$R/cli/dist/tiny9-linux-x86_64; [ -x "$T" ] || { echo "no tiny9 tool, the cart was not run"; exit 0; }
for b in esp32s3-ls027b7dh01-400x240 esp32s3-st7305-384x168 esp32s3-st7305-400x300; do
    "$T" run build/night-shift.t9 --board $b --frames 300 --out build/run > build/run.json
    python3 - $b <<'P'
import json, sys
d = json.load(open("build/run.json")); e = [d.get(k) for k in ("load_error", "run_error", "runtime_errors", "unknown_functions") if d.get(k)]
e += [p for p in d["problems"] if not p.startswith("too slow")]        # the chip model counts the interpreter; a board runs the machine code of the cart
print("without the city on", sys.argv[1], "ok" if not e else e); sys.exit(bool(e))
P
done
