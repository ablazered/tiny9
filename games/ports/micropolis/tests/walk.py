#!/usr/bin/env python3
"""Plays the real game loop with button input: a scripted first town with save and Continue, then random button presses."""
import json, os, re, subprocess, sys
D = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); os.chdir(D); sys.path.insert(0, "tests")
from keys import K, start, town
T9 = os.environ.get("T9", "../../../cli/dist/tiny9-linux-x86_64"); bad = 0
def run(name, frames, args):
    p = subprocess.run([T9, "run", "build/trace.wasm", "--frames", str(frames), "--out", "build/" + name] + args, capture_output=True, text=True); d = json.loads(p.stdout)
    log = open("build/%s/engine.log" % name).read(); rows = [dict(zip("tick mode homes shops works plants dark roadless people funds time scenario moving speed".split(), map(int, m.split()))) for m in re.findall(r"@([-\d ]+)", log)]
    return d, rows
def ok(what, good, more=""):
    global bad
    print("ok  " if good else "FAIL", what, more); bad += not good
subprocess.check_call(["sh", "tools/cc.sh", "src/main.cpp", "build/trace.wasm", "-DTRACE"])
k = town(start(K())); built = k.t; k.wait(1900 - k.t).tap("start", 12).tap("up", 12).tap("a", 160).tap("a", 200)
d, r = run("walk", 2700, ["--keys", str(k)]); at = lambda t: next(x for x in r if x["tick"] == t)
ok("the town of the advice stands %d s after the first button" % ((built - 230) // 30), all(at(700)[a] == b for a, b in dict(homes=3, shops=1, works=2, plants=1).items()), at(700))
ok("every building has power and a road", at(700)["dark"] == 0 and at(700)["roadless"] == 0)
ok("no false mark 'no power' while the town is new", all(x["dark"] == 0 for x in r if built + 20 <= x["tick"] < 900))
ok("people move in", at(1800)["people"] > 100, at(1800)["people"])
ok("Save and leave shows the title", at(2000)["mode"] == 0)
a, b = at(1900), at(2300); ok("Continue brings the city back", b["mode"] == 3 and b["homes"] == 3 and 0 <= b["time"] - a["time"] < 40 and abs(b["funds"] - a["funds"]) < 400, (a["time"], b["time"], a["funds"], b["funds"]))
ok("no errors", not d["run_error"] and not d["runtime_errors"])
k = K(50).tap("down", 10).tap("a", 20)
for _ in range(4): k.tap("down", 5)
k.tap("a", 351); k.tap("start", 10).tap("right", 10).tap("up", 10).tap("a", 120); left = k.t; k.tap("a", 200); cont = k.t
k.tap("start", 10).tap("up", 10).tap("a", 120).tap("down", 6).tap("down", 6).tap("a", 20)
for _ in range(4): k.tap("down", 5)
k.tap("a", 30); asked = k.t; k.tap("a", 400); again = k.t
d, r = run("tokyo", again + 40, ["--keys", str(k)]); at = lambda t: next(x for x in r if x["tick"] >= t)
ok("trains and ships move", any(x["moving"] for x in r if x["tick"] < left - 130))
ok("Save and leave works in a paused big city", at(left - 20)["mode"] == 0, at(left - 20)["mode"])
ok("Continue keeps the scenario", at(cont - 20)["scenario"] == 5 and at(cont - 20)["mode"] == 3)
ok("a scenario asks before it takes the place of the save", at(asked - 10)["mode"] == 10)
ok("trains and ships move the second time", any(x["moving"] for x in r if x["tick"] > asked + 40), at(again)["mode"])
for seed in (1, 2, 3, 4):
    d, r = run("random", 9000, ["--random", str(seed)]); ok("random buttons %d" % seed, not d["run_error"] and not d["runtime_errors"] and len(r) > 40, "%d states, modes seen %s" % (len(r), sorted({x["mode"] for x in r})))
sys.exit(bad > 0)
