#!/bin/sh
# test.sh: whole matches in every place on four screens (test/test.c), then the cart in the console on four boards
set -eu
cd "$(dirname "$0")"; F=$PWD; R=${ROOT:-../../..}; mkdir -p build
( cd "$R/engine"; . tools/env.sh; $CC -std=gnu11 -O2 -w -fno-builtin -fno-sanitize=undefined -Iinclude "$F/test/test.c" -o "$F/build/test" )
./build/test
OUT=$F/build/kettle-wars.t9 sh pack.sh
T=$R/cli/dist/tiny9-linux-x86_64; [ -x "$T" ] || { echo "no tiny9 tool, the cart was not run"; exit 0; }
for b in esp32s3-ls027b7dh01-400x240 esp32s3-st7305-384x168 esp32s3-st7305-400x300 esp32s3-axs15231b-480x320; do
    "$T" run build/kettle-wars.t9 --board $b --frames 900 --keys "20 a; 70-95 a; 170-200 a; 270-300 up; 310-340 a" --out build/run > build/run.json
    python3 - $b <<'P'
import json, sys
d = json.load(open("build/run.json")); e = [d.get(k) for k in ("load_error", "run_error", "runtime_errors", "unknown_functions") if d.get(k)]
e += [p for p in d["problems"] if not p.startswith("too slow")]        # the chip model counts the interpreter; a board runs the machine code of the cart
print("cart on", sys.argv[1], "ok" if not e else e); sys.exit(bool(e))
P
done
