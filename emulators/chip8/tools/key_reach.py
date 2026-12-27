#!/usr/bin/env python3
"""Find which of the 16 keypad keys change the screen of each ROM in roms/programs.json.

  key_reach.py --runner ../../engine/build/chip8/runner [--only KEY ...]

The result is roms/reach.json, {rom: {key: n}}. n is the number of starting states (of 3) in which the key changes the screen.
Keys with n = 0 are left out. A key that the ROM polls only in a later state (a late level, a second menu) also gets n = 0.
roms/keymap_overrides.json sets such keys manually."""
import argparse
import json
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(HERE))
import import_archive as ia  # noqa: E402


def reach(runner: str, key: str, meta: dict) -> dict[str, int]:
    opts = meta.get("options", {})
    out = subprocess.run([runner, "--rom", str(ia.rom_file(key)), "--platform",
                          str(ia.PLATFORMS[meta.get("platform", "chip8")]), "--flags", str(ia.quirk_flags(opts)),
                          "--tps", str(ia.rom_tps(opts)), "--reach"],
                         capture_output=True, text=True, check=True).stdout.split()
    return {k: int(n) for k, n in (item.split(":") for item in out)}


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--runner", required=True)
    ap.add_argument("--only", nargs="*", default=[])
    args = ap.parse_args()
    programs = json.loads((HERE / "roms" / "programs.json").read_text())
    path = HERE / "roms" / "reach.json"
    known = json.loads(path.read_text()) if path.exists() else {}
    keys = [k for k in programs if (not args.only or k in args.only) and ia.rom_file(k).exists()]
    with ThreadPoolExecutor(max_workers=4) as pool:
        for key, res in zip(keys, pool.map(lambda k: reach(args.runner, k, programs[k]), keys)):
            known[key] = res
    path.write_text(json.dumps(known, indent=1, sort_keys=True) + "\n")
    print(f"{len(keys)} ROMs -> {path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
