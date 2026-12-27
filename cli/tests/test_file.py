#!/usr/bin/env python3
"""Needs build/launch/cart_prog.wasm. Build it with sh tests/run.sh."""
import json, subprocess, sys, zlib
from pathlib import Path

KIT = Path(__file__).resolve().parent.parent
ENGINE = KIT.parent / "engine"
TINY = sys.argv[1] if len(sys.argv) > 1 else str(KIT / "dist" / "tiny9-linux-x86_64")
WORK = KIT / "build" / "test-file"
WORK.mkdir(parents=True, exist_ok=True)
fails = []


def check(cond, what):
    print(("ok   " if cond else "FAIL ") + what)
    if not cond:
        fails.append(what)


def tiny9(*a):
    return subprocess.run([TINY, *map(str, a)], capture_output=True, text=True, encoding="utf-8")


sys.path.insert(0, str(ENGINE / "tools"))
import pack  # noqa: E402

prog = WORK / "player.t9"
subprocess.run([sys.executable, str(ENGINE / "tools/pack.py"), "--type", "wasm", "--id", "cartprog", "--name", "Player", "--opens", "tst bin2", str(ENGINE / "build/launch/cart_prog.wasm"), str(prog)], check=True, capture_output=True)
rom = WORK / "My Game.tst"
rom.write_bytes(b"xyz123")

r = tiny9("pack", rom, "--target", prog, "--out", WORK / "out")
check(r.returncode == 0, f"pack FILE with the extension of a --target program: rc {r.returncode} {r.stderr[:100]}")
out = json.loads(r.stdout) if r.returncode == 0 else {}
info = pack.parse(Path(out["cart"]).read_bytes()) if out else None
check(info and info["type"] == 3 and info["strings"][0] == b"My Game" and info["strings"][1] == b"cartprog" and info["files"] == [b"tst"] and pack.problems(info) == [], f"the cart is a data cart for cartprog named after the file: {info and info['strings']} {info and info['files']}")
cart = Path(out["cart"]).read_bytes()
hl, bl = int.from_bytes(cart[10:12], "little"), int.from_bytes(cart[12:16], "little")
body = cart[hl:hl + bl]
check((zlib.decompress(body, -15) if cart[6] & 1 else body) == b"xyz123", "the body is the file as it is")
r = tiny9("pack", rom, "--for", "elsewhere", "--out", WORK / "out3")
info = pack.parse(Path(json.loads(r.stdout)["cart"]).read_bytes()) if r.returncode == 0 else None
check(info and info["strings"][1] == b"elsewhere", "--for PROGRAM overrides the table")
(WORK / "noext").write_bytes(b"abc")
r = tiny9("pack", WORK / "noext", "--for", "elsewhere")
check(r.returncode == 2 and "extension" in r.stderr, f"--for needs an extension: {r.stderr.strip()[:80]}")

r = tiny9("run", rom, "--target", prog, "--frames", "5")
rep = json.loads(r.stdout) if r.stdout.strip().startswith("{") else {}
check(r.returncode == 0 and rep.get("load_error") is None and "data cart" in rep.get("kind", ""), f"run FILE: it loads and runs ({rep.get('kind')}, {r.stderr.strip()[:80]})")
(WORK / "x.big3").write_bytes(b"abc")
r = tiny9("run", WORK / "x.big3", "--for", "cartprog", "--target", prog, "--frames", "5")
rep = json.loads(r.stdout) if r.stdout.strip().startswith("{") else {}
check(r.returncode == 0 and rep.get("load_error") is None, f"an extension the program does not list opens in it as well (--for chose the program): {r.stderr.strip()[:80]}")
(WORK / "x.zzz").write_bytes(b"abc")
r = tiny9("pack", WORK / "x.zzz", "--for", "cartprog", "--out", WORK / "pz")
check(r.returncode == 0, f"--for names the program whatever the extension: {r.stderr.strip()[:80]}")
r = tiny9("pack", rom, "--target", prog, "--out", WORK / "pz")
check(r.returncode == 0, f"one program declares .tst: it is used without --for: {r.stderr.strip()[:80]}")
dup = WORK / "dup.t9"
subprocess.run([sys.executable, str(ENGINE / "tools/pack.py"), "--type", "wasm", "--id", "dupchip", "--name", "Second", "--opens", "ch8", str(ENGINE / "build/launch/cart_prog.wasm"), str(dup)], check=True, capture_output=True)
(WORK / "g.ch8").write_bytes(b"\x12\x00")
r = tiny9("pack", WORK / "g.ch8", "--target", dup, "--out", WORK / "pz")
check(r.returncode == 2 and "chip8" in r.stderr and "dupchip" in r.stderr and "--for" in r.stderr, f"two programs declare .ch8: an error lists them: {r.stderr.strip()[:140]}")
r = tiny9("pack", WORK / "g.ch8", "--target", dup, "--for", "dupchip", "--out", WORK / "pz")
check(r.returncode == 0, f"--for settles it: {r.stderr.strip()[:80]}")
r = tiny9("check", rom, "--target", prog)
check(r.returncode in (0, 1) and "data cart" in r.stdout, f"check FILE gives a verdict for the data cart: {r.stdout.splitlines()[:2]}")
py = ENGINE.parent / ".venv" / "bin" / "python"
cc = [str(py if py.exists() else sys.executable), "-m", "ziglang", "cc"]
exe = WORK / "test_report"
b = subprocess.run([*cc, "-std=c11", "-D_GNU_SOURCE", "-D_DEFAULT_SOURCE", f"-I{ENGINE / 'core'}", f"-I{KIT / 'src'}", str(KIT / "tests/test_report.c"), str(KIT / "src/report.c"), str(KIT / "src/buf.c"), str(KIT / "src/ragged.c"), str(KIT / "src/layout.c"), "-lm", "-o", str(exe)], capture_output=True, text=True)
r = subprocess.run([str(exe)], capture_output=True, text=True) if b.returncode == 0 else b
check(r.returncode == 0, "report.c: an interpreter far over budget gets the neutral line, others the problem " + (r.stdout + r.stderr).strip()[-200:])
print(f"{len(fails)} FAILED" if fails else "ALL OK")
sys.exit(1 if fails else 0)
