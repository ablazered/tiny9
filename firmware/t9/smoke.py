#!/usr/bin/env python3
"""Smoke test of a debug image on a board.
Usage: smoke.py PORT [GAME_CART]
Requires pyserial. Write the carts with carts.py."""
import re, serial, sys, time

port = sys.argv[1]
gb = sys.argv[2] if len(sys.argv) > 2 else "gb-tobu-tobu-girl"
s = serial.Serial(port, 115200, timeout=0.2)
s.dtr = False
fails = []

def read_until(tag, limit):
    end, buf = time.time() + limit, ""
    while time.time() < end:
        buf += s.read(4096).decode("utf-8", "replace")
        if tag in buf:
            return buf
    return buf + "\n!!! no " + tag

def cmd(line, limit=70):
    s.write((line + "\n").encode())
    return read_until("DONE", limit)

def check(ok, what):
    print(("ok   " if ok else "FAIL ") + what)
    if not ok:
        fails.append(what)

s.rts = True; time.sleep(0.1); s.rts = False
read_until("BENCHREADY", 30)
time.sleep(4)
out = cmd("slow")
check("count=0 shell_starts=1" in out, "the shell starts once and no frame takes 100 ms in the first seconds: " + re.sub(r"\s+", " ", out.strip()[:120]))
out = cmd(f"run {gb}")
check("err=-" in out, f"{gb} starts: " + re.sub(r"\s+", " ", out.strip()[:120]))
out = cmd("bench 8 1")
m = re.search(r"updates=(\d+).* err=(\S+)", out)
check(bool(m) and int(m.group(1)) >= 8 and m.group(2) == "-", "the Game Boy cart runs 8 updates without an error: " + (m.group(0)[:60] if m else out[:80]))
out = cmd("stack")
m = re.search(r"mark_bytes=(\d+)", out)
check(bool(m) and int(m.group(1)) >= 8192, "the engine task keeps 8 KB of its stack free after the Game Boy frames: " + (m.group(0) if m else out[:80]))
cmd("run lua-example")
out = cmd("bench 120 1")
m = re.search(r"ups=([\d.]+)", out)
check(bool(m) and abs(float(m.group(1)) - 30) < 1.5, "lua-example holds 30 updates a second: " + (m.group(0) if m else out[:80]))
out = cmd("run lua-example") + cmd("saveclear") + cmd("savetest")
m = re.search(r"on_flash=1 .*put_to_flash_ms=(\d+)", out)
check(bool(m) and int(m.group(1)) < 1000, "a change of a save is on flash within 1 s: " + (m.group(0)[:80] if m else out[-120:]))
print("FAILED" if fails else "smoke test passed")
sys.exit(1 if fails else 0)
