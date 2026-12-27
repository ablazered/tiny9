#!/bin/sh
# test.sh: the run for two played with buttons (test_two.py), the small cart on both 128x64 boards and, when TYPESCRIPT is set, the game against the code of the original in Chromium, frame by frame (test_orig.py)
set -eu
cd "$(dirname "$0")"; mkdir -p out; OUT=out sh pack.sh
T=../../../cli/dist/tiny9-linux-x86_64; [ -x "$T" ] || { echo "SKIP: no tiny9 tool"; exit 0; }
python3 test_two.py
for b in esp32c3-st7567-128x64 esp32-ssd1306-128x64; do
    "$T" run out/carts-128x64/offline-dino.t9 --board $b --random 3 --frames 3000 --out out/small > out/small.json
    python3 -c 'import json, sys
d = json.load(open("out/small.json")); e = [d[k] for k in ("load_error", "run_error", "runtime_errors", "unknown_functions") if d.get(k)]
print("small cart on", sys.argv[1], e or "ok", "| slowest frame %.1f ms" % d["chip"]["worst_ms"]); sys.exit(bool(e))' $b
done
if [ -n "${TYPESCRIPT:-}" ]; then python3 test_orig.py; else echo "SKIP: the comparison with the original needs TYPESCRIPT and T9_BROWSER_PY (test_orig.py)"; fi
