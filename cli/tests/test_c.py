#!/usr/bin/env python3
"""A game in C through check, run and pack. Needs a Python with ziglang on the PATH or in TINY9_CC."""
import json, os, subprocess, sys
from pathlib import Path

KIT = Path(__file__).resolve().parent.parent
TINY = sys.argv[1] if len(sys.argv) > 1 else str(KIT / "dist" / "tiny9-linux-x86_64")
WORK = KIT / "build" / "test c"                       # with a space: the path goes through a shell
WORK.mkdir(parents=True, exist_ok=True)
sys.path.insert(0, str(KIT.parent / "engine/tools"))
import pack  # noqa: E402

os.environ.setdefault("TINY9_CC", f"'{sys.executable}' -m ziglang cc")
fails = []


def check(cond, what):
    print(("ok   " if cond else "FAIL ") + what)
    if not cond:
        fails.append(what)


def tiny9(*a):
    return subprocess.run([TINY, *map(str, a)], capture_output=True, text=True, encoding="utf-8", cwd=WORK)


(WORK / "part.h").write_text("static int step(void) { return btn(BTN_RIGHT) ? 3 : 1; }\n")
SRC = """// name: C game
// id: c-game
// how: Ride
//   Second line
// controls: right=faster
#include "tc_api.h"
#include "part.h"
static int x;
TC_EXPORT("init") void init(void) {}
TC_EXPORT("update") void update(void) { x += step(); }
TC_EXPORT("draw") void draw(void) { cls(0); color(7); rectfill(x % width(), 100, x % width() + 20, 120); }
"""
(WORK / "game.c").write_text(SRC)
r = tiny9("check", "game.c", "--out", "out")
check(r.returncode == 0 and "RESULT: PASS" in r.stdout and '"C game"' in r.stdout, f"check game.c passes: {r.returncode} {r.stderr[-200:]}")
r = tiny9("pack", "game.c", "--out", "dist")
info = pack.parse((WORK / "dist/c-game.t9").read_bytes()) if r.returncode == 0 else None
check(info and info["type"] == 1 and info["xflags"] & 1 and info["strings"][0] == b"C game" and pack.problems(info) == [], f"pack game.c: a WASM cart marked as compiled ({r.stderr[-200:]})")
r = tiny9("check", "dist/c-game.t9")
check(r.returncode == 0, "the packed cart passes")
r = tiny9("run", "game.c", "--keys", "0-30 right", "--frames", "60", "--shots", "30", "--out", "run")
check(r.returncode == 0 and (WORK / "run/f30.png").is_file(), f"run game.c with keys and a screenshot: {r.stderr[-160:]!r}")
(WORK / "raw.wasm").write_bytes(info["raw"] if info else b"")
r = tiny9("pack", "raw.wasm", "--id", "raw", "--name", "Raw", "--out", "dist")
check(r.returncode == 0 and json.loads(r.stdout)["id"] == "raw", f"pack game.wasm with --id and --name: {r.stderr[-200:]}")
(WORK / "bad.c").write_text(SRC.replace("step()", "steps()"))
r = tiny9("check", "bad.c")
check(r.returncode != 0 and "bad.c:10" in r.stderr and "steps" in r.stderr, f"a compiler error names the file and the line: {r.stderr[:160]!r}")
os.environ["TINY9_CC"] = ""
os.environ["PATH"] = "/nowhere"
r = tiny9("check", "game.c")
check(r.returncode != 0 and "pip install ziglang" in r.stderr or "RESULT: PASS" in r.stdout, f"without the compiler: what to install ({r.stderr.strip()[:100]})")
r = tiny9("examples", "gnomon", "--out", "ex")
check(r.returncode == 0 and (WORK / "ex/gnomon/src/look.lua").read_bytes() == (KIT.parent / "games/originals/gnomon/src/look.lua").read_bytes(), "examples: the files are written as they are in the repository")
print("ALL OK" if not fails else f"{len(fails)} FAILED")
sys.exit(bool(fails))
