#!/usr/bin/env python3
"""Check every fetched game of games.json. Arguments: RUNNER BUILD_DIR WASM_SMOKE."""
import json
import re
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
runner, build, smoke = sys.argv[1], Path(sys.argv[2]), sys.argv[3]
cfg = json.loads((HERE.parent / "games.json").read_text())
sys.path.insert(0, str(HERE))
from gb_body import body  # noqa: E402
fail = 0
for g in cfg["games"]:
    rom = build / "src" / "games" / f"{g['id']}.gb"
    if not rom.exists():
        print(f"SKIP {g['id']}: not fetched")
        continue
    out = subprocess.run([runner, "--rom", str(rom), "--frames", "900", "--press", "200:5:start,300:5:start,350:5:a,420:60:right,500:5:a,560:5:start,640:5:a", "--dump", "250,900", str(build / "shots" / g["id"])], capture_output=True, text=True).stdout
    hashes = set()
    for f in (250, 900):
        raw = (build / "shots" / f"{g['id']}-{f}.pbm").read_bytes()
        hashes.add(hash(raw))
    sounds = int(re.search(r"sound_starts=(\d+)", out).group(1))
    mismatch = int(re.search(r"voice_mismatch=(\d+)", out).group(1))
    cart = build / "carts" / f"gb-{g['id']}.t9"
    ok = len(hashes) == 2 and sounds > 0 and mismatch == 0 and cart.exists()
    smoke_out = ""
    if ok:
        tmp = build / f"{g['id']}.body"
        tmp.write_bytes(body(rom.read_bytes(), b"notices\n"))
        smoke_out = subprocess.run([smoke, str(build / "gameboy.wasm"), str(tmp)], capture_output=True, text=True).stdout
        again = subprocess.run([smoke, str(build / "gameboy.wasm"), str(tmp), "--ranged"], capture_output=True, text=True).stdout
        tmp.unlink()
        ok = "error=none" in smoke_out and "sound_peak=0 " not in smoke_out
        ok = ok and "error=none" in again and "sound_peak=0 " not in again and again.split("ink=")[1].split()[0] == smoke_out.split("ink=")[1].split()[0]
        for kind in ("0", "1"):
            raw = subprocess.run([smoke, str(build / "gameboy.wasm"), str(rom), kind], capture_output=True, text=True).stdout
            ok = ok and "error=none" in raw and "sound_peak=0 " not in raw
            smoke_out += f" | as file kind {kind}: {raw.strip()[:60]}"
        refused = subprocess.run([smoke, str(build / "gameboy.wasm"), str(rom), "2"], capture_output=True, text=True).stdout
        ok = ok and "refused" in refused
    print(f"{'PASS' if ok else 'FAIL'} {g['id']:22} sound voices {sounds}, picture changes {len(hashes) == 2}, wasm: {smoke_out.strip()[:90]}")
    fail += not ok

first = next((g for g in cfg["games"] if (build / "src" / "games" / f"{g['id']}.gb").exists()), None)
if first:
    rom = (build / "src" / "games" / f"{first['id']}.gb").read_bytes()
    pad = bytearray(1 << 20)
    pad[:len(rom)] = rom
    x = 12345
    for i in range(len(rom), len(pad)):
        x = (x * 1103515245 + 12345) & 0xFFFFFFFF
        pad[i] = x >> 24
    big = build / "big-rom.gb"
    big.write_bytes(pad)
    folder = build / "big-carts"
    for old in folder.glob("*.t9") if folder.exists() else []:
        old.unlink()
    pack = subprocess.run([sys.executable, str(HERE / "pack_rom.py"), str(big), "--out", str(folder)], capture_output=True, text=True)
    cart = next(folder.glob("*.t9"), None) if pack.returncode == 0 else None
    info = subprocess.run([sys.executable, str(HERE.parent.parent.parent / "engine" / "tools" / "pack.py"), "--info", str(cart)], capture_output=True, text=True).stdout if cart else ""
    tmp = build / "big.body"
    tmp.write_bytes(body(bytes(pad), b"notices\n"))
    plain = subprocess.run([smoke, str(build / "gameboy.wasm"), str(tmp)], capture_output=True, text=True).stdout
    ranged = subprocess.run([smoke, str(build / "gameboy.wasm"), str(tmp), "--ranged"], capture_output=True, text=True).stdout
    tmp.unlink()
    ok = bool(cart) and cart.stat().st_size > 448 * 1024 and " ranged" in info and "problems:   none" in info and "error=none" in ranged and ranged.split("ink=")[1].split()[0] == plain.split("ink=")[1].split()[0]
    print(f"{'PASS' if ok else 'FAIL'} {first['id']:22} padded to 1 MiB: ranged data cart of {cart.stat().st_size if cart else 0} bytes, wasm: {ranged.strip()[:90]}")
    fail += not ok
sys.exit(1 if fail else 0)
