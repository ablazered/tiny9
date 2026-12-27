#!/usr/bin/env python3
"""robot.py CART TINY9 [--back | --late] [LEVEL ...]

Plays the levels with the solutions in data/moves and prints the levels that do not end as solved.
--back: drives the train into its own car on the way, takes it 10 cells back with B and continues from there.
--late: like --back, but the crash is one step before the gate, so the rewind also restores items and the closed gate."""
import json, os, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
KEY = dict(L="left", R="right", U="up", D="down")
STEP = 20


def keys(level, moves, back=False):
    out, f = ["10 start"], 20
    for k, n in (("right", (level - 1) % 10), ("down", (level - 1) // 10)):
        for _ in range(n):
            out.append("%d %s" % (f, k))
            f += 4
    out.append("%d a" % f)
    start = f + 100                                         # after the brick curtain
    def drive(first, last, start):
        for i in range(first, last):
            if i == first or moves[i] != moves[i - 1]:
                out.append("%d %s" % (start + STEP * (i - first) - (STEP // 2 if i > first else 0), KEY[moves[i]]))
        return start + STEP * (last - first)
    if back:
        k = len(moves) - 1 if back == "late" else max(12, len(moves) * 2 // 3)
        f = drive(0, k, start)
        out.append("%d %s" % (f - STEP // 2, KEY[dict(L="R", R="L", U="D", D="U")[moves[k - 1]]]))
        out += ["%d b" % (f + 40), "%d b" % (f + 50)]
        end = drive(k - 10, len(moves), f + 110) + 330
    else:
        end = drive(0, len(moves), start) + 330             # Time for the train to leave and the next level to open.
    return "; ".join(out + ["%d start" % end, "%d left" % (end + 8)]), end + 14


def play(level):
    text, frames = keys(level, MOVES[level], BACK)
    with tempfile.TemporaryDirectory(dir=TMP) as d:
        r = json.loads(subprocess.run([TINY9, "run", CART, "--frames", str(frames), "--keys", text, "--shots", str(frames - 2), "--out", d], capture_output=True, text=True).stdout)
        im = Image.open(r["shots"][0]).convert("L")
    w, h, n = 39, 23, level - 1                             # The level list layout on 400x240 comes from list() in main.lua.
    x, y = 5 + n % 10 * w + 6, 240 - 5 * h - 1 + n // 10 * h + 5
    other = x + (w if n % 10 < 9 else -w)                   # The neighboring number is not solved, so its background is paper.
    ok = im.getpixel((x * 2, y * 2)) < 128 < im.getpixel((other * 2, y * 2)) and not r["runtime_errors"] and not r["tolerance_notes"]
    return level, ok, r["chip"]["worst_ms"], r["chip"]["frames_over_budget"], frames


if __name__ == "__main__":
    CART, TINY9 = sys.argv[1:3]
    TMP = os.environ.get("TMPDIR", "/tmp")
    MOVES = open(os.path.join(HERE, "data/moves")).read().split("\n")
    BACK = "late" if "--late" in sys.argv else "--back" in sys.argv
    todo = [int(a) for a in sys.argv[3:] if a[:2] != "--"] or range(1, 51)
    with ThreadPoolExecutor(2) as pool:
        res = list(pool.map(play, todo))
    bad = [r[0] for r in res if not r[1]]
    print("levels solved: %d of %d%s" % (len(res) - len(bad), len(res), "; not solved: %s" % bad if bad else ""))
    print("slowest frame %.1f ms, frames over 16.7 ms: %d of %d" % (max(r[2] for r in res), sum(r[3] for r in res), sum(r[4] for r in res)))
    sys.exit(bool(bad))
