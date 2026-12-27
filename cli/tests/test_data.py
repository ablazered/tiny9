#!/usr/bin/env python3
"""Tests of `tiny9 run|check [--sizes] PROGRAM.t9 --data DATA.t9`.
usage: python3 tests/test_data.py [path/to/tiny9]    (scratch files go to cli/build/test-data)"""
import json, subprocess, sys
from pathlib import Path

KIT = Path(__file__).resolve().parent.parent
ENGINE = KIT.parent / "engine"
TINY = sys.argv[1] if len(sys.argv) > 1 else str(KIT / "dist" / "tiny9-linux-x86_64")
WORK = KIT / "build" / "test-data"
WORK.mkdir(parents=True, exist_ok=True)
fails = []


def check(cond, what):
    print(("ok   " if cond else "FAIL ") + what)
    if not cond:
        fails.append(what)


def tiny9(*a):
    return subprocess.run([TINY, *map(str, a)], capture_output=True, text=True, encoding="utf-8")


def pack(*a):
    subprocess.run([sys.executable, str(ENGINE / "tools/pack.py"), *map(str, a)], check=True, capture_output=True)


(WORK / "blobs").mkdir(exist_ok=True)
(WORK / "blobs/a.txt").write_bytes(b"alpha " * 1000)
(WORK / "blobs/b.bin").write_bytes(bytes(range(256)) * 4)
(WORK / "prog.lua").write_text("""
function _init()
  local a = data("a.txt")
  if not a or #a ~= 6000 or a:byte(1) ~= 97 then error("data cart missing or wrong") end
  local b = data("b.bin")                                -- one blob of an expansion cart is held at a time
  if not b or #b ~= 1024 or b:byte(256) ~= 255 then error("data cart missing or wrong") end
end
local x = 0
function _update() if btn(BTN_RIGHT) then x = x + 2 end if btn(BTN_LEFT) then x = x - 2 end end
function _draw() cls() rectfill(0, 0, SCREEN_W - 1, SCREEN_H - 1, 1) rectfill(x % SCREEN_W, 40, x % SCREEN_W + 20, 60, 0) print("blobs ok", 4, 4, 0) end
""")
pack("--type", "lua", "--id", "datapair", "--name", "Data pair", WORK / "prog.lua", WORK / "prog.t9")
pack("--type", "data", "--target", "datapair", "--name", "Pair data", "--blob-dir", WORK / "blobs", WORK / "data.t9")
(WORK / "prog2.lua").write_text("function _init() data(\"nosuch\") data(\"nosuch\") data(\"other\") end function _update() end function _draw() cls() end\n")
pack("--type", "lua", "--id", "datapair2", "--name", "Missing blob", WORK / "prog2.lua", WORK / "prog2.t9")
pack("--type", "data", "--target", "datapair2", "--name", "Pair data 2", "--blob-dir", WORK / "blobs", WORK / "data2.t9")
pack("--type", "data", "--target", "someone-else", "--name", "Other", "--blob-dir", WORK / "blobs", WORK / "other.t9")
prog, data = WORK / "prog.t9", WORK / "data.t9"


def report(r):
    return json.loads(r.stdout) if r.stdout.strip().startswith("{") else {}


r = tiny9("run", prog, "--frames", "5", "--out", WORK / "out0")
check(r.returncode != 0 or "data cart missing" in r.stdout + r.stderr, "without --data the program does not find its blobs")
r = tiny9("run", prog, "--data", data, "--frames", "5", "--out", WORK / "out1")
log = (WORK / "out1/engine.log").read_text() if (WORK / "out1/engine.log").exists() else ""
check(r.returncode == 0 and not report(r).get("load_error") and "error in" not in log, f"run --data: the program reads both blobs ({r.stderr.strip()[:100]})")
r = tiny9("run", WORK / "prog2.t9", "--data", WORK / "data2.t9", "--frames", "3", "--out", WORK / "out4")
log = (WORK / "out4/engine.log").read_text()
check(log.count("[tiny9] data: no blob nosuch (own cart, 1 expansion carts searched)") == 1 and log.count("no blob other") == 1, f"a missing blob: one console line per name: {log.strip()[:200]!r}")
r = tiny9("check", WORK / "prog2.t9", "--data", WORK / "data2.t9", "--out", WORK / "out5")
check(r.returncode == 1 and "data: no blob nosuch" in r.stdout.split("WARNINGS")[0], "check: a name no blob has is a problem")
r = tiny9("check", prog, "--data", data, "--out", WORK / "out2")
check(r.returncode == 0 and "data cart missing" not in r.stdout, f"check --data: {r.stdout.splitlines()[:2]}")
r = tiny9("check", prog, "--data", data, "--sizes", "--out", WORK / "out3")
check(r.returncode == 0 and "data cart missing" not in r.stdout, f"check --sizes --data: rc {r.returncode}")
r = tiny9("run", prog, "--data", WORK / "other.t9", "--frames", "2")
check(r.returncode == 2 and "not a data cart of blobs for the program 'datapair'" in r.stderr, f"a data cart of another program is refused: {r.stderr.strip()[:100]}")
r = tiny9("run", WORK / "prog.lua", "--data", data, "--frames", "2")
check(r.returncode == 2 and "packed Lua program cart" in r.stderr, f"--data needs a packed program: {r.stderr.strip()[:100]}")
r = tiny9("run", prog, "--data", WORK / "missing.t9", "--frames", "2")
check(r.returncode == 2 and "cannot read the data cart" in r.stderr, "a missing --data file is an error")
print(f"{len(fails)} FAILED" if fails else "ALL OK")
sys.exit(1 if fails else 0)
