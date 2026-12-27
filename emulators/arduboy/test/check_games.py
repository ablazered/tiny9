#!/usr/bin/env python3
"""Runs Arduboy carts of games.json in the engine (ab_run) and checks each game.

Usage: check_games.py [ID ...] (default: every cart)

Checks:
  boots          400 frames run without an error and the screen is not empty.
  reacts         Scripted buttons change the screen compared with a run without input.
  cost           The mean frame cost in the chip model is below the frame period.
                 A game in KNOWN_SLOW may exceed its listed time by at most SLOW_TOLERANCE.
  deterministic  Two equal runs end on the same screen.
  save           EEPROM writes stay in the first 1024 bytes of the save area. A second start from that save works.

The exit code is 1 on any failure."""
import json, re, subprocess, sys, tempfile
from pathlib import Path

ENGINE = Path(__file__).resolve().parents[3] / "engine"
RUN = ENGINE / "build/arduboy/test/ab_run"
CARTS = ENGINE / "build/arduboy/carts"
SCRIPT = ("30-34:10,60-64:10,90-94:10,120-124:10,150-154:10,160-220:2,230-260:8,270-274:10,280-340:1,350-354:20,360-400:4,"
          "410-414:10,420-480:10,490-540:2,550-560:8,570-574:10")
FRAME_US = 16667
KNOWN_SLOW = {"boris-goes-skiing": 17561, "crate-confusion": 31170, "hangman": 22210, "hollow-seeker": 19237, "laying-pipe": 83670,
              "lite-out": 37868, "night-raid": 25275, "oh-mummy": 38130, "poop-panic": 23230}
SLOW_TOLERANCE = 0.05


def run(cart, frames, script="", save=None):
    cmd = [str(RUN), str(cart), "--frames", str(frames)] + (["--script", script] if script else []) + (["--save", str(save)] if save else [])
    p = subprocess.run(cmd, capture_output=True, text=True, timeout=300)
    m = re.search(r"error=(.*?) distinct_screens=(\d+) ink=(\d+) final=(\w+) worst_us=(\d+) \(wasm (\d+) pixels (\d+) present (\d+) audio (\d+)\) mean_us=(\d+) save_writes=(\d+)", p.stdout)
    if not m:
        return None, p.stdout + p.stderr
    k = "error distinct ink final worst wasm pixels present audio mean writes".split()
    return {a: (int(b) if b.isdigit() else b) for a, b in zip(k, m.groups())}, ""


def check(g):
    cart = CARTS / f"ab-{g['id']}.t9"
    bad = []
    r, out = run(cart, 600, SCRIPT)
    if r is None:
        return [f"no result: {out.strip()[:200]}"], None
    if r["error"] != "none":
        bad.append(f"error: {r['error']}")
    if r["ink"] == 0:
        bad.append("empty screen")
    idle, _ = run(cart, 600)
    if idle and idle["final"] == r["final"]:
        bad.append("the screen does not change with the buttons")
    again, _ = run(cart, 600, SCRIPT)
    if again and again["final"] != r["final"]:
        bad.append("two identical runs end on different screens")
    modeled = KNOWN_SLOW.get(g["id"])
    if modeled is None:
        if r["mean"] > FRAME_US:
            bad.append(f"mean frame {r['mean']} us is over the frame period")
    elif r["mean"] > modeled * (1 + SLOW_TOLERANCE):
        bad.append(f"mean frame {r['mean']} us is slower than its modeled {modeled} us (+{SLOW_TOLERANCE:.0%} allowed)")
    elif r["mean"] < modeled * (1 - SLOW_TOLERANCE):
        bad.append(f"mean frame {r['mean']} us is faster than its modeled {modeled} us: update KNOWN_SLOW")
    if r["writes"]:
        with tempfile.TemporaryDirectory() as d:
            sv = Path(d) / "save.bin"
            run(cart, 300, SCRIPT, sv)
            data = sv.read_bytes()
            if not any(data[:1024]):
                bad.append("EEPROM writes did not reach the first 1024 bytes of the save area")
            if any(data[1024:]):
                bad.append("a write went past the 1024-byte EEPROM image")
            second, out2 = run(cart, 300, SCRIPT, sv)
            if second is None or second["error"] != "none":
                bad.append("second start from the saved image failed")
    return bad, r


def main():
    games = json.loads((ENGINE.parent / "emulators/arduboy/games.json").read_text())
    ids = sys.argv[1:]
    failed = 0
    print(f"{'game':16} {'frames':>6} {'mean ms':>8} {'worst ms':>9}  (worst frame: wasm / pixels / present, ms)")
    for g in games:
        if ids and g["id"] not in ids:
            continue
        bad, r = check(g)
        if r:
            print(f"{g['id']:16} {600:>6} {r['mean'] / 1000:>8.2f} {r['worst'] / 1000:>9.2f}  ({r['wasm'] / 1000:.2f} / {r['pixels'] / 1000:.2f} / {r['present'] / 1000:.2f})" + ("   FAIL " + "; ".join(bad) if bad else ""))
        else:
            print(f"{g['id']:16} FAIL {'; '.join(bad)}")
        failed += bool(bad)
    print("arduboy games: ALL OK" if not failed else f"arduboy games: {failed} FAILED")
    sys.exit(1 if failed else 0)


main()
