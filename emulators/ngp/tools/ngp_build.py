#!/usr/bin/env python3
"""Fetches the games listed in games.json (pinned URL and SHA-256) and packs one data cart ngp-<id>.t9 per game into <build>/carts.
The repository stores nothing of the fetched games.
Cart body: 16-byte header, the ROM and the notices text (author, source, license verbatim).
Unreachable network with an empty cache: warn, skip the item, exit 0.
SHA-256 mismatch or a pinned URL that answers 404/410: exit 1.

usage: ngp_build.py [--build DIR] [--only ID ...] [--program NGP.t9]"""
import argparse
import hashlib
import io
import json
import subprocess
import sys
import zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ENGINE = HERE.parent.parent.parent / "engine"
PACK = ENGINE / "tools" / "pack.py"
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE.parent.parent / "common"))
sys.path.insert(0, str(ENGINE / "tools"))
from ngp_body import body  # noqa: E402
from notes import WRAP, wrap  # noqa: E402
import cover_cart  # noqa: E402
import fetch  # noqa: E402
from fetch import Skip  # noqa: E402

SCREEN_CROP = "160,12,480,456"   # Crop of the 240x228 picture in a 2x screenshot of the 400x240 display (ngp_screen.c).
NOTES_MAX = 4096                 # Same value as NP_NOTES_MAX in ngp_prog.h.


def notices(g: dict, license_text: str) -> bytes:
    head = [g["name"], f"by {g['author']}, {g['year']}", f"Source: {g['source']}"] + ([f"Game page: {g['website']}"] if g.get("website") else [])
    head += [f"File: {g['file_url']}", f"ROM SHA-256: {g['rom_sha256']}",
             f"License: {g['license']}. The text below, the file {g['license_url']}, covers {g.get('license_covers', 'the game')}.", ""]
    extra = [t for n in g.get("notices", []) for t in ("", *wrap(n).splitlines())]
    tail = ["", "Played by the Neo Geo Pocket program of Tiny9 (MIT); no code of SNK."]
    lines = wrap("\n".join(head)).splitlines() + [""] + wrap(license_text.strip()).splitlines() + extra + wrap("\n".join(tail)).splitlines()
    assert all(len(l.encode()) <= WRAP for l in lines), f"{g['id']}: a notices line is over {WRAP} bytes"
    data = ("\n".join(lines) + "\n").encode("utf-8")
    assert len(data) <= NOTES_MAX, f"{g['id']}: notices are {len(data)} bytes"
    return data


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--build", type=Path, default=ENGINE / "build" / "ngp")
    ap.add_argument("--only", nargs="*")
    ap.add_argument("--program", type=Path, default=ENGINE / "build" / "web-carts" / "ngp.t9", help="the program cart the covers are made with (none = no covers)")
    a = ap.parse_args()
    cfg = json.loads((HERE.parent / "games.json").read_text())
    src, out = a.build / "src" / "games", a.build / "carts"
    out.mkdir(parents=True, exist_ok=True)
    skipped, made = [], 0
    for g in cfg["games"]:
        if a.only and g["id"] not in a.only:
            continue
        try:
            file = fetch.http(g["file_url"], g["file_sha256"], src / f"{g['id']}.{'zip' if 'member' in g else g['machine']}")
            lic = fetch.http(g["license_url"], g["license_sha256"], src / f"{g['id']}.LICENSE").decode("utf-8")
        except Skip as e:
            skipped.append(g["id"])
            fetch.skipped(g["id"], e)
            continue
        rom = zipfile.ZipFile(io.BytesIO(file)).read(g["member"]) if "member" in g else file
        if hashlib.sha256(rom).hexdigest() != g["rom_sha256"]:
            sys.exit(f"ngp_build: {g['id']}: the ROM differs from the pinned SHA-256")
        (src / f"{g['id']}.{g['machine']}").write_bytes(rom)
        raw = out / f"ngp-{g['id']}.body"
        raw.write_bytes(body(rom, notices(g, lic)))
        subprocess.run([sys.executable, str(PACK), "--type", "data", "--target", "ngp", "--name", g["name"], "--shelf", "Neo Geo Pocket", "--made-with", f"{g['author']}, {g['year']}, {g['license']}".encode()[:48].decode("utf-8", "ignore"),
                        "--how", "\n".join(g["how"]), "--controls", g["controls"], str(raw), str(out / f"ngp-{g['id']}.t9")], check=True, capture_output=True)
        raw.unlink()
        if "cover" in g:
            cover_cart.add(f"ngp-{g['id']}", out / f"ngp-{g['id']}.t9", a.program, crop=SCREEN_CROP, **g["cover"])
        made += 1
    print(f"ngp_build: {made} carts in {out}" + (f", skipped: {' '.join(skipped)}" if skipped else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
