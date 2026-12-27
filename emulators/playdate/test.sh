#!/bin/sh
# Playdate layer tests: the unit test of the `//=` rewrite, the layer's own test program, then every game cart that could be built (no network = those are skipped).
# Needs python3 and the tiny9 runner (cli/dist/tiny9-<os>-<arch>, or TINY9=path); without the runner the run tests are SKIPped.
set -u
D="$(cd "$(dirname "$0")" && pwd)"; ENGINE="$D/../../engine"
NAME=playdate; NO_RUNNER=1
W=build/playdate/out
# A misspelled field in the layer reads as nil, so "nil used as 0" counts as a failure.
check() {
  python3 - "$1" "$2" "$3" <<'PY'
import json, sys
name, path, budget = sys.argv[1:4]
d = json.load(open(path))
c = d["chip"]
bad = [p for p in d.get("problems", []) if "does not react" not in p]
bad += [n["message"] for n in d.get("tolerance_notes", []) if "nil used as 0" in n["message"]]
bad += [str(e) for e in d.get("runtime_errors", [])]
if budget == "no":      # the layer's test program draws little and is not a game: only errors count
    bad = [b for b in bad if "screen" not in b and "128x128" not in b]
ok = not bad and (budget == "no" or c["avg_ms"] < c["budget_ms"])
print("%-13s %s  avg %.1f ms  worst %.1f ms  Lua %d/frame  budget %.1f" % (name, "ok  " if ok else "FAIL", c["avg_ms"], c["worst_ms"], c["vm_instructions_avg"], c["budget_ms"]))
if not ok:
    print("   ", bad[:3])
sys.exit(0 if ok else 1)
PY
}
run() {
    T9="${TINY9:-../cli/dist/tiny9-$(uname -s | tr 'A-Z' 'a-z')-$(uname -m)}"
    mkdir -p "$W"
    python3 ../emulators/playdate/test/test_ops.py || fail=1
    python3 ../emulators/playdate/tools/playdate_build.py --out "$W/layer-build" --list ../emulators/playdate/test/games.json > "$W/layer-build.log" 2>&1 || { echo "layer cart build: FAIL"; tail -5 "$W/layer-build.log"; fail=1; }
    python3 ../emulators/playdate/tools/playdate_build.py > "$W/build.log" 2>&1 || { echo "game build: FAIL"; tail -5 "$W/build.log"; fail=1; }
    grep -E "^playdate: skipped" "$W/build.log" | sed 's/^/warning: /'
    if [ ! -x "$T9" ]; then echo "SKIP: tiny9 runner not found ($T9); the layer and game runs were not made"; SKIPPED="$SKIPPED layer games"; return 0; fi
    "$T9" run "$W/layer-build/carts/pd-layer-test.t9" --frames 60 --keys "3-4 right;5-60 a" --out "$W/layer" > "$W/layer.json" 2>&1
    if grep -q "PD-TEST OK" "$W/layer/engine.log" && ! grep -q "PD-TEST FAIL" "$W/layer/engine.log"; then echo "layer test: ok"; else echo "layer test: FAIL"; grep -h "PD-TEST" "$W/layer/engine.log"; fail=1; fi
    check layer-test "$W/layer.json" no || fail=1
    for id in $(python3 -c "import json; print(*[g['id'] for g in json.load(open('../emulators/playdate/games.json'))])"); do
      cart=build/playdate/carts/pd-$id.t9
      if [ ! -f "$cart" ]; then echo "SKIP $id (not built)"; continue; fi
      "$T9" run "$cart" --frames 300 --out "$W/$id" --keys "20 a;40-50 right;60-70 down;80-90 left;100-110 up;120 a;130 b" > "$W/$id.json" 2>&1
      check "$id" "$W/$id.json" yes || fail=1
    done
}
. "$ENGINE/tools/prog_test.sh"
