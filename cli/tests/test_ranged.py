#!/usr/bin/env python3
"""Tests of ranged data carts in the `tiny9` tool and of the Lua instruction count in its reports.
usage: python3 tests/test_ranged.py [path/to/tiny9]
Needs engine/build/launch/ranged_prog.wasm, made by ./t9 test. Scratch files go to cli/build/test-ranged."""
import json, subprocess, sys
from pathlib import Path

KIT = Path(__file__).resolve().parent.parent
ENGINE = KIT.parent / "engine"
TINY = sys.argv[1] if len(sys.argv) > 1 else str(KIT / "dist" / "tiny9-linux-x86_64")
WORK = KIT / "build" / "test-ranged"
WORK.mkdir(parents=True, exist_ok=True)
PROGRAM = ENGINE / "build" / "launch" / "ranged_prog.wasm"
fails = []


def check(cond, what):
    print(("ok   " if cond else "FAIL ") + what)
    if not cond:
        fails.append(what)


def tiny9(*a):
    return subprocess.run([TINY, *map(str, a)], capture_output=True, text=True, encoding="utf-8")


def pack(*a):
    return subprocess.run([sys.executable, str(ENGINE / "tools/pack.py"), *map(str, a)], capture_output=True, text=True)


def mix(i):                                  # the bytes tests/ranged_prog.c expects
    x = (i * 2654435761) & 0xFFFFFFFF
    x ^= x >> 15
    x = (x * 2246822519) & 0xFFFFFFFF
    x ^= x >> 13
    return x >> 24


if not PROGRAM.exists():
    print(f"SKIP ranged: {PROGRAM} is not there (./t9 test builds it)")
else:
    prog = WORK / "prog.t9"
    check(pack("--type", "wasm", "--id", "rgprog", "--name", "Ranged program", "--opens", "rgb", PROGRAM, prog).returncode == 0, "the test program is packed")
    rom = WORK / "big.rgb"
    body = bytes(mix(i) for i in range(768 * 1024))
    rom.write_bytes(body)
    for how, args in (("from the file", [rom]), ("from the packed cart", None)):
        if args is None:
            r = tiny9("pack", rom, "--target", prog, "--out", WORK / "packed")
            info = json.loads(r.stdout) if r.stdout.startswith("{") else {}
            cart = Path(info.get("cart", ""))
            hdr = pack("--info", cart).stdout if cart.exists() else ""
            check(r.returncode == 0 and info.get("min_engine") == 1 and " ranged" in hdr and "problems:   none" in hdr, f"tiny9 pack: a 768 KB ROM that does not deflate is a ranged cart, min_engine 1 ({r.stderr.strip()[:80]})")
            args = [cart]
        r = tiny9("run", *args, "--target", prog, "--frames", "5", "--out", WORK / "run")
        log = (WORK / "run/engine.log").read_text() if (WORK / "run/engine.log").exists() else ""
        rep = json.loads(r.stdout) if r.stdout.startswith("{") else {}
        check(r.returncode == 0 and not rep.get("load_error") and "error in" not in log, f"run {how}: the program reads the ROM in ranges ({(r.stderr + log).strip()[:120]})")
    wrong = WORK / "wrong.rgb"
    wrong.write_bytes(bytes((mix(i) + 1) & 255 for i in range(768 * 1024)))
    r = tiny9("run", wrong, "--target", prog, "--frames", "2", "--out", WORK / "wrong")
    check(r.returncode != 0 and "refused the cart data" in r.stdout + r.stderr, f"a ROM with other bytes is refused by the test program: {(r.stdout + r.stderr).strip()[:100]}")
    cart = WORK / "packed" / "big.t9"
    bad = bytearray(cart.read_bytes())
    bad[len(bad) // 2] ^= 1
    (WORK / "bad.t9").write_bytes(bytes(bad))
    r = tiny9("run", WORK / "bad.t9", "--target", prog, "--frames", "2")
    check(r.returncode != 0 and "CRC" in r.stderr + r.stdout, f"a flipped byte of the body is refused (CRC-32 is checked once, when the file is opened): {r.stderr.strip()[:100]}")

    zrom = WORK / "zip.rgb"
    zbody = bytes((i // 3000) & 255 for i in range(3 * 1024 * 1024)) + bytes(mix(i) for i in range(500000))
    zrom.write_bytes(zbody)
    r = tiny9("pack", zrom, "--target", prog, "--out", WORK / "zipped")
    info = json.loads(r.stdout) if r.stdout.startswith("{") else {}
    zcart = Path(info.get("cart", ""))
    hdr = pack("--info", zcart).stdout if zcart.exists() else ""
    check(r.returncode == 0 and " deflate" in hdr and " ranged" in hdr and "problems:   none" in hdr and zcart.stat().st_size < len(zbody) // 4, f"tiny9 pack: a compressible 3 MB ROM is a ranged cart of deflated blocks ({r.stderr.strip()[:80]}) {hdr[:200]!r}")

    blocks = WORK / "blocks.bin"
    blocks.write_bytes(bytes(mix(i) if (i >> 16) % 5 == 2 else mix(i >> 5) for i in range(5 * 65536 + 12345)))        # must match blocky() in tests/ranged_prog.c
    for kb in (4, 8, 16, 32, 64):
        bcart = WORK / f"b{kb}.t9"
        packed = pack("--type", "data", "--target", "rgprog", "--name", f"B{kb}", "--ranged", "--block-kb", kb, blocks, bcart)
        r = tiny9("run", bcart, "--target", prog, "--frames", "5", "--out", WORK / f"blocks{kb}")
        check(packed.returncode == 0 and r.returncode == 0 and "refused" not in r.stdout + r.stderr, f"blocks of {kb} KB: the program reads the ROM in ranges ({(packed.stderr + r.stderr).strip()[:120]})")

(WORK / "loop.lua").write_text("-- name: Loop\n-- id: loop\nfunction _update() local s = 0 for i = 1, 1000 do s = s + i end end\nfunction _draw() cls(0) end\n")
r = tiny9("run", WORK / "loop.lua", "--frames", "30", "--out", WORK / "loop")
chip = json.loads(r.stdout)["chip"]
check(2000 <= chip["vm_instructions_avg"] <= 2400 and chip["vm_instructions_max"] >= chip["vm_instructions_avg"], f"the loop of 1000 steps is two instructions a step (ADD and FORLOOP): {chip['vm_instructions_avg']} avg, {chip['vm_instructions_max']} max")
print(f"{len(fails)} FAILED" if fails else "ALL OK")
sys.exit(1 if fails else 0)
