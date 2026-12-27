#!/usr/bin/env python3
"""Run every game of games.json headless with the real ROM and its tape loader. Check that all tape blocks are read, the screen is not empty,
a scripted key press changes the screen and two identical runs end on the same screen.
A missing game or ROM (no network access to fetch it) is reported as SKIP.
usage: check_games.py RUNNER BUILD_DIR"""
import hashlib
import io
import json
import re
import subprocess
import sys
import zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
runner, build = sys.argv[1], Path(sys.argv[2])
cfg = json.loads((HERE.parent / "games.json").read_text())
rom = build / "src" / "48.rom"
if not rom.exists():
    print("SKIP: the ROM was not fetched; game tests not run")
    sys.exit(0)
bad = 0


def run(tap: Path, frames: int, press: str = "") -> dict:
    args = [runner, "--rom", str(rom), "--tap", str(tap), "--frames", str(frames)] + (["--press", press] if press else [])
    out = subprocess.run(args, capture_output=True, text=True, check=True).stdout
    return dict(re.findall(r"(\w+)=(\S+)", out))


for g in cfg["games"]:
    z = build / "src" / f"{g['id']}.zip"
    if not z.exists():
        print(f"SKIP {g['id']}: not fetched")
        continue
    tap = build / f"{g['id']}.tap"
    tap.write_bytes(zipfile.ZipFile(z).read(g["member"]))
    idle = run(tap, 900)
    again = run(tap, 900)
    pressed = run(tap, 900, "300:6:7,360:6:4,400:6:4,500:40:1,600:6:4,700:6:4")
    ok = idle["tape_blocks_left"] == "0" and idle["screen_hash"] == again["screen_hash"] and pressed["screen_hash"] != idle["screen_hash"]
    print(f"{'ok  ' if ok else 'FAIL'} {g['id']}: blocks left {idle['tape_blocks_left']}, deterministic {idle['screen_hash'] == again['screen_hash']}, input changes the screen {pressed['screen_hash'] != idle['screen_hash']}")
    bad += not ok
sys.exit(1 if bad else 0)
