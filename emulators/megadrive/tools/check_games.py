#!/usr/bin/env python3
"""Check every fetched game of games.json.

Usage: check_games.py RUNNER BUILD_DIR WASM_SMOKE [--update]

Each game must show a changing picture, play sound and match its pinned "picture_hash" (last picture after SCRIPT).
Each game also runs as a data cart in the wasm build, passed whole and as a ranged cart. Both runs must leave the same screen.
--update prints the hashes instead of checking them."""
import json
import re
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from md_body import body  # noqa: E402

args = [a for a in sys.argv[1:] if a != "--update"]
runner, build, smoke = args[0], Path(args[1]), args[2]
SCRIPT, FRAMES = "300:6:start,420:6:start,540:6:start,660:6:a,780:6:a,900:60:right,1000:6:c,1100:60:down", 1500
fail = 0
for g in json.loads((HERE.parent / "games.json").read_text())["games"]:
    rom = build / "src" / "games" / f"{g['id']}.md"
    if not rom.exists():
        print(f"SKIP {g['id']}: not fetched")
        continue
    a = dict(re.findall(r"(\w+)=(\w+)", subprocess.run([runner, str(rom), "--frames", str(FRAMES), "--press", SCRIPT], capture_output=True, text=True).stdout))
    if "--update" in sys.argv:
        print(f'{g["id"]} {a.get("hash")}')
        continue
    tmp = build / f"{g['id']}.body"
    tmp.write_bytes(body(rom.read_bytes(), ".md", b"notices\n"))
    out = [subprocess.run([smoke, str(build / "megadrive.wasm"), str(tmp), *x], capture_output=True, text=True).stdout for x in ([], ["--ranged"])]
    tmp.unlink()
    h = [re.search(r"screen_hash=(\w+)", o) for o in out]
    ok = a.get("hash") == g.get("picture_hash") and int(a["distinct"]) > 1 and int(a["audible"]) > 0 and all("error=none" in o for o in out) and all(h) and h[0].group(1) == h[1].group(1)
    print(f"{'PASS' if ok else 'FAIL'} {g['id']:16} hash {a.get('hash')} (pinned {g.get('picture_hash')}), pictures {a.get('distinct')}, wasm: {out[0].strip().splitlines()[-1][-70:] if out[0].strip() else ''}")
    fail += not ok
sys.exit(1 if fail else 0)
