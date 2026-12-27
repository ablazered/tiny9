#!/usr/bin/env python3
"""Usage: run_roms.py RUNNER [--build DIR]
Runs the test ROMs of roms.json on the headless runner and prints one result line for each ROM:
PASS, FAIL, KNOWN-FAIL (listed in roms.json with a reason), UNEXPECTED-PASS or SKIP (network unreachable).
Exits with 1 when a required ROM fails, a fetched file differs from the pinned SHA-256 or a pinned URL answers 404."""
import json
import re
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent.parent.parent / "engine" / "tools"))
import fetch  # noqa: E402
runner = sys.argv[1]
build = Path(sys.argv[sys.argv.index("--build") + 1]) if "--build" in sys.argv else HERE.parent.parent.parent / "engine" / "build" / "gameboy"
cfg = json.loads((HERE.parent / "roms.json").read_text())
counts: dict[str, int] = {}
bad = False


for r in cfg["roms"]:
    path = build / "src" / "roms" / (r["name"] + ".gb")
    try:
        fetch.http(r["url"], r["sha256"], path)
    except fetch.Skip:
        status, detail = "SKIP", "not fetched (no network)"
    else:
        run = subprocess.run([runner, "--rom", str(path), "--frames", str(r["frames"]), "--serial"], capture_output=True, text=True, timeout=300)
        out = run.stdout
        if r["kind"] == "serial":
            ok = "Passed" in out
        elif r["kind"] == "cram":
            ok = "test status=0 " in out
        else:
            m = re.search(r"picture_hash=([0-9a-f]+)", out)
            ok = bool(m) and m.group(1) == r["picture_hash"]
        if run.returncode != 0:
            status, detail = "FAIL", f"runner exit {run.returncode}: {run.stderr.strip()[:60]}"
        elif r["expect"] == "pass":
            status = "PASS" if ok else "FAIL"
            detail = "" if ok else (out.strip().splitlines() or ["no output"])[0][:80]
        else:
            status = "UNEXPECTED-PASS" if ok else "KNOWN-FAIL"
            detail = r.get("note", "")
        if status == "FAIL":
            bad = True
    counts[status] = counts.get(status, 0) + 1
    print(f"{status:16} {r['name']:34} {detail}")
print("run_roms: " + ", ".join(f"{k} {v}" for k, v in sorted(counts.items())))
sys.exit(1 if bad else 0)
