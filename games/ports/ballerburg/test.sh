#!/bin/sh
# test.sh [SEEDS]: whole matches of computer against computer with every castle (each must end without an error), then the cart by its buttons on four boards
set -eu
cd "$(dirname "$0")"; mkdir -p out; OUT=out/ballerburg.t9 sh pack.sh
T=$PWD/../../../cli/dist/tiny9-linux-x86_64; [ -x "$T" ] || { echo "SKIP: no tiny9 tool"; exit 0; }
for s in ${1:-1 2 3 4 5 6}; do
    a=$((s % 7 + 1)); b=$(((s * 3) % 7 + 1)); c=$((s % 6 + 1)); d=$(((s + 2) % 6 + 1))
    sed "s/^who = .*/who = {[0] = $a, $b}/; s/castle, guns, sel, flag, mines, dead = {}, {}, {}, {}, {}, {}, {\[0\] = 1, 2}/castle, guns, sel, flag, mines, dead = {}, {}, {}, {}, {}, {}, {[0] = $c, $d}/" out/ballerburg.lua > out/bots.lua
    grep -q "who = {\[0\] = $a, $b}" out/bots.lua && grep -q "dead = {}, {}, {}, {}, {}, {}, {\[0\] = $c, $d}" out/bots.lua || { echo "test.sh: the lines of the players or of the castles in src/ changed"; exit 1; }
    echo 'do local v = victory_music function victory_music() printh("match: " .. turn \ 2 .. " rounds, " .. name_of(over.loser) .. " lost: " .. over.why) v() end end' >> out/bots.lua
    "$T" run out/bots.lua --seed "$s" --frames 40000 --keys "10 a" --out "out/bots$s" > "out/bots$s.json"
    "${PY:-python3}" - "$s" "castles $c and $d, computers $a and $b" <<'P'
import json, re, sys
s, what = sys.argv[1:]; d = json.load(open(f"out/bots{s}.json")); c = d["chip"]
bad = [d[k] for k in ("load_error", "run_error", "runtime_errors", "unknown_functions") if d.get(k)]
end = re.search(r"match: .*", open(f"out/bots{s}/engine.log").read())
print("match", s, what + ":", end[0][7:] if end else "NOT FINISHED", "| slowest frame %.1f ms, %d over the budget" % (c["worst_ms"], c["frames_over_budget"]), bad or "")
sys.exit(bool(bad) or not end)
P
done
for b in esp32s3-ls027b7dh01-400x240 esp32s3-st7305-384x168 esp32s3-st7305-400x300 esp32s3-axs15231b-480x320; do
    "$T" run out/ballerburg.t9 --board $b --frames 900 --keys "40 a; 110-130 up; 160 a; 700 x; 720 down; 740 b" --out out/run > out/run.json
    "${PY:-python3}" -c 'import json, sys
d = json.load(open("out/run.json")); e = [d[k] for k in ("load_error", "run_error", "runtime_errors", "unknown_functions") if d.get(k)]
print("cart on", sys.argv[1], e or "ok"); sys.exit(bool(e))' $b
done
"${PY:-python3}" - "$T" <<'P'
import subprocess, sys
def play(*script):                             # the answers of the peek commands
    out = subprocess.run([sys.argv[1], "-c", "load out/ballerburg.lua; run 40; press a; run 60; " + "; ".join(script)], capture_output=True, text=True).stdout.splitlines()
    return [out[i + 1] for i, l in enumerate(out) if l.startswith("> peek")]
bands = "peek " + ", ".join(f"scount({x}, {y}, 100, 24)" for y in range(24, 240, 24) for x in (0, 300))
market = ("poke gold[0] 777", "press x", "run 3", "press b")
state = "peek mode, gold[0], powder[0]"
def same(what, got, want):
    print("save,", what + ":", "ok" if got == want else f"{got} instead of {want}")
    if got != want: sys.exit(1)
for k in range(11): same(f"left after {k} frames", play(*market, f"run {k}" if k else "peek 0", "peek saving ~= nil", "reset", "run 20", state)[-2:], ["true", '"resume", 400, 180'])
r = play(*market, "run 30", "peek saving", "peek sheet(WORLD)", bands, "reset", "run 20", state, "peek sheet(WORLD)", bands)
same("finished", [r[0], r[3]], ["nil", '"resume", 777, 180']); same("the world", r[5], r[2])
same("a shot pressed while saving", play(*market, "run 2", "press a", "peek mode", "run 20", "peek mode", "reset", "run 20", state), ['"turn"', '"shot"', '"resume", 777, 180'])
P
