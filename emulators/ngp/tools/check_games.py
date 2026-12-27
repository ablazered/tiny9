#!/usr/bin/env python3
"""check_games.py RUNNER BUILD_DIR WASM_SMOKE [--update]
Checks every fetched game of games.json and prints SKIP for a game that is not fetched.
--update prints the picture hashes and skips the comparison.
"picture_hash" covers the luminances after FRAMES frames of SCRIPT."""
import json
import re
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
args = [a for a in sys.argv[1:] if a != "--update"]
update = "--update" in sys.argv
runner, build, smoke = args[0], Path(args[1]), args[2]
cfg = json.loads((HERE.parent / "games.json").read_text())
sys.path.insert(0, str(HERE))
from ngp_body import body  # noqa: E402

SCRIPT = "300:5:a,420:5:option,460:5:a,620:5:a,740:80:right,900:5:b,960:40:a,1100:60:left"
FRAMES = 1500


def run_machine(rom: Path) -> dict:
    out = subprocess.run([runner, str(rom), "--frames", str(FRAMES), "--press", SCRIPT], capture_output=True, text=True).stdout
    return {k: v for k, v in re.findall(r"(\w+)=(\w+)", out)}


def screen_hash(text: str) -> str:
    m = re.search(r"screen_hash=(\w+)", text)
    return m.group(1) if m else ""


fail = 0
heard = ran = 0
machines = {}
wasm = str(build / "ngp.wasm")
for g in cfg["games"]:
    rom = build / "src" / "games" / f"{g['id']}.{g['machine']}"
    if not rom.exists():
        print(f"SKIP {g['id']}: not fetched")
        continue
    a, b = run_machine(rom), run_machine(rom)
    if update:
        print(f'{g["id"]}: "picture_hash": "{a.get("hash")}"')
        continue
    machines.setdefault(g["machine"], []).append(g["name"])
    cart = build / "carts" / f"ngp-{g['id']}.t9"
    ok = a == b and a.get("hash") == g.get("picture_hash") and int(a.get("distinct", 0)) > 1 and int(a.get("audible", 0)) > 0 and cart.exists()
    smoke_out = ""
    if ok:
        tmp = build / f"{g['id']}.body"
        tmp.write_bytes(body(rom.read_bytes(), b"notices\n"))
        plain = subprocess.run([smoke, wasm, str(tmp)], capture_output=True, text=True).stdout
        ranged = subprocess.run([smoke, wasm, str(tmp), "--ranged"], capture_output=True, text=True).stdout
        tmp.unlink()
        smoke_out = plain.strip()
        ran += 1
        heard += "sound_peak=0 " not in plain
        ok = "error=none" in plain and "error=none" in ranged and screen_hash(plain) != "" and screen_hash(plain) == screen_hash(ranged)
        raw = subprocess.run([smoke, wasm, str(rom), {".ngp": "0", ".ngc": "1", ".ngpc": "2"}[rom.suffix]], capture_output=True, text=True).stdout
        ok = ok and "error=none" in raw
        refused = subprocess.run([smoke, wasm, str(rom), "3"], capture_output=True, text=True).stdout
        ok = ok and "refused" in refused
    print(f"{'PASS' if ok else 'FAIL'} {g['id']:18} {g['machine']}, hash {a.get('hash')} (pinned {g.get('picture_hash')}), pictures {a.get('distinct')}, wasm: {smoke_out.splitlines()[-1][-70:] if smoke_out else ""}")
    fail += not ok
if update:
    sys.exit(0)
if ran and not heard:
    print("FAIL no game's sound reached the engine's mixer in the wasm")
    fail += 1
print("machines covered by the games: " + "; ".join(f"{m}: {', '.join(n)}" for m, n in sorted(machines.items())))

first = next((g for g in cfg["games"] if (build / "src" / "games" / f"{g['id']}.{g['machine']}").exists()), None)
if first:
    rom = (build / "src" / "games" / f"{first['id']}.{first['machine']}").read_bytes()
    pad = bytearray(3 << 19)
    pad[:len(rom)] = rom
    x = 12345
    for i in range(len(rom), len(pad)):
        x = (x * 1103515245 + 12345) & 0xFFFFFFFF
        pad[i] = x >> 24
    big = build / f"big-rom.{first['machine']}"
    big.write_bytes(pad)
    folder = build / "big-carts"
    for old in folder.glob("*.t9") if folder.exists() else []:
        old.unlink()
    pack = subprocess.run([sys.executable, str(HERE / "pack_rom.py"), str(big), "--out", str(folder)], capture_output=True, text=True)
    cart = next(folder.glob("*.t9"), None) if pack.returncode == 0 else None
    info = subprocess.run([sys.executable, str(HERE.parent.parent.parent / "engine" / "tools" / "pack.py"), "--info", str(cart)], capture_output=True, text=True).stdout if cart else ""
    tmp = build / "big.body"
    tmp.write_bytes(body(bytes(pad), b"notices\n"))
    plain = subprocess.run([smoke, wasm, str(tmp)], capture_output=True, text=True).stdout
    ranged = subprocess.run([smoke, wasm, str(tmp), "--ranged"], capture_output=True, text=True).stdout
    tmp.unlink()
    ok = bool(cart) and cart.stat().st_size > 448 * 1024 and " ranged" in info and "problems:   none" in info and "error=none" in ranged and screen_hash(ranged) == screen_hash(plain) != ""
    print(f"{'PASS' if ok else 'FAIL'} {first['id']:18} padded to 1.5 MiB: ranged data cart of {cart.stat().st_size if cart else 0} bytes, wasm: {ranged.strip().splitlines()[-1][-70:] if ranged.strip() else ""}")
    fail += not ok
sys.exit(1 if fail else 0)
