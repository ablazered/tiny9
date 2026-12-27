#!/usr/bin/env python3
"""Tests of how `tiny9 run` and `tiny9 check` handle the system keyboard.
usage: python3 tests/test_kbd.py [path/to/tiny9]    (stdlib only)"""
import json, subprocess, sys
from pathlib import Path

KIT = Path(__file__).resolve().parent.parent
TINY = sys.argv[1] if len(sys.argv) > 1 else str(KIT / "dist" / "tiny9-linux-x86_64")
WORK = KIT / "build" / "test-kbd"
WORK.mkdir(parents=True, exist_ok=True)
fails = []


def check(cond, what):
    print(("ok   " if cond else "FAIL ") + what)
    if not cond:
        fails.append(what)


def tiny9(*a):
    return subprocess.run([TINY, *map(str, a)], capture_output=True, text=True, encoding="utf-8")


def run(*keys, frames=60, name="r"):
    r = tiny9("run", GAME, "--frames", frames, "--out", WORK / name, *(["--keys", "; ".join(keys)] if keys else []))
    return json.loads(r.stdout)


GAME = WORK / "ask.lua"
GAME.write_text("""-- how: h
-- controls: A=x
t = 0 w = 0 dot = 0
function _update()
  t = t + 1
  if t == 5 then kbd_open("Name", "", 6) end
  local r = kbd()
  if r ~= nil then w = r and 10 * #r or 7 end
  if btnp(BTN_A) and t > 8 then dot = t end
end
function _draw() cls(0) if w > 0 then rectfill(0, 0, w - 1, 3, 7) end if dot > 0 then pset(0, 100 + dot, 7) end end
""")

base = run(name="none")
check(base["keyboard"]["stuck_frame"] == 5 and base["frames_run"] == 5 and not base["pass"], f"run: a keyboard no record answers stops the run and names its frame ({base['keyboard']}, frames {base['frames_run']})")
check(any("system keyboard was open at frame 5" in p and "5 text:...; 5 done" in p for p in base["problems"]), f"run: the problem says what to add ({base['problems']})")

ann = run("5 text:Ann", "5 done", name="ann")
bobby = run("5 text:Bobby", "5 done", name="bobby")
cancel = run("5 cancel", name="cancel")
x = lambda j: j["screen"]["ink_bbox"][2]
check(ann["keyboard"] == {"answers": 1, "auto_answers": 0, "stuck_frame": None} and ann["frames_run"] == 60, f"run: text: and done end the entry and the run goes on to the last frame ({ann['keyboard']}, frames {ann['frames_run']})")
check(x(bobby) - x(ann) == 20, f"run: kbd() returns the typed text (bar widths {x(ann)} and {x(bobby)})")
check(cancel["keyboard"]["answers"] == 1 and x(cancel) == 6 and cancel["frames_run"] >= 60, f"run: cancel makes kbd() return false (bar {x(cancel)}, frames {cancel['frames_run']})")
cut = run("5 text:ABCDEFGHI", "5 done", name="cut")
check(x(cut) == x(ann) + 30, f"run: the keyboard keeps the 6 characters of maxlen ({x(cut)})")
twice = run("5 text:Ab", "5 text:cd", "5 done", name="twice")
check(x(twice) == x(ann) + 10, f"run: records of one frame run in order ({x(twice)})")
cyr = run("5 text:Ёж", "5 done", name="cyr")
check(x(cyr) == 39, f"run: a UTF-8 text is typed as characters (2 characters, 4 bytes: {x(cyr)})")

a, b = (run("5 text:Ann", "5 done", f"{f} a", name=f"a{f}") for f in (20, 23))
check(b["screen"]["ink_bbox"][3] - a["screen"]["ink_bbox"][3] == 3, f"run: `F a` means frame F with the keyboard answered before it ({a['screen']['ink_bbox']}, {b['screen']['ink_bbox']})")
c, d = (run(f"{f} a", "5 text:Ann", "5 done", name=f"c{f}") for f in (20, 23))
check(c["screen"]["ink_bbox"] == a["screen"]["ink_bbox"] and d["screen"]["ink_bbox"] == b["screen"]["ink_bbox"], "run: the order of the entries in the script does not matter")

other = run("6 text:Ann", "6 done", name="other")
check(other["keyboard"]["stuck_frame"] == 5, "run: a record answers only the keyboard of its own frame")

bad = tiny9("run", GAME, "--keys", "5-8 done")
check(bad.returncode == 2 and "one frame number" in bad.stderr, f"run: a keyboard record with a frame range is refused ({bad.stderr[:80]})")
bad = tiny9("run", GAME, "--keys", "5 text:" + "x" * 300)
check(bad.returncode == 2 and "text: is longer" in bad.stderr, "run: a text of more than 199 bytes is refused")
bad = tiny9("run", GAME, "--keys", "; ".join("5 done" for _ in range(40)))
check(bad.returncode == 2 and "more than 32" in bad.stderr, "run: more than 32 keyboard records are refused")
check("text:" in tiny9("docs", "input").stdout and "kbd.stuck_frame" in tiny9("docs", "input").stdout, "docs input: describes the keyboard records")

r = tiny9("check", GAME, "--out", WORK / "chk")
rep = json.loads((WORK / "chk" / "report.json").read_text())
check(r.returncode == 0 and rep["pass"] and rep["keyboard"]["auto_answers"] == 1 and rep["keyboard"]["stuck_frame"] is None and rep["frames_run"] == 1600, f"check: the sweep answers the keyboard and runs all frames ({rep['keyboard']}, {rep['problems']})")
check("system keyboard: the check answered it 1 times (typed AAA123" in r.stdout, "check: the text report says how the keyboard was answered")
r = tiny9("check", GAME, "--keys", "0-10 right", "--out", WORK / "chk2")
rep = json.loads((WORK / "chk2" / "report.json").read_text())
check(r.returncode == 1 and rep["keyboard"]["stuck_frame"] == 5, "check: with a --keys script the check does not answer for it")
r = tiny9("check", GAME, "--sizes", "min,480x320", "--out", WORK / "szs")
check(r.returncode == 0, f"check --sizes: every size answers the keyboard ({r.stdout[-200:]})")

print(f"\n{len(fails)} failed" if fails else "\nall passed")
sys.exit(1 if fails else 0)
