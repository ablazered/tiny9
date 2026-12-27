#!/usr/bin/env python3
"""Fetches the games in games.json and packs one data cart gb-<id>.t9 per game into <build>/carts.
Cart body: a 16-byte header, the ROM and the notices text (author, source, license verbatim).
Downloads (ROM and license text) are pinned by URL and SHA-256. They are cached in <build>/src and never stored in the repository.
If the network is unreachable and nothing is cached, the item is skipped with exit code 0.
A SHA-256 mismatch or HTTP 404/410 gives exit code 1.
usage: gb_build.py [--build DIR] [--only ID ...]"""
import argparse
import json
import subprocess
import sys
import textwrap
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from gb_body import body  # noqa: E402

HERE = Path(__file__).resolve().parent
PACK = HERE.parent.parent.parent / "engine" / "tools" / "pack.py"
sys.path.insert(0, str(PACK.parent))
import cover_cart  # noqa: E402
import fetch  # noqa: E402
from fetch import Skip  # noqa: E402
SCREEN_CROP = "240,84,320,288"
NOTES_MAX = 4096          # GP_NOTES_MAX in gb_prog.h
WRAP = 63                 # GN_LINE_MAX: bytes per line of the notices page


def wrap(text: str) -> str:
    out = []
    for line in text.splitlines():
        size = len(line.encode())
        parts = -(-size // WRAP)
        out += textwrap.wrap(line, min(WRAP, -(-size // parts) + 6), break_long_words=True) if parts > 1 else [line]
    return "\n".join(out)


def notices(g: dict, license_text: str) -> bytes:
    head = [g["name"], f"by {g['author']}, {g['year']}", f"Source: {g['source']}"] + ([f"Game page: {g['website']}"] if g.get("website") else [])
    head += [f"ROM: {g['rom_url']}", f"ROM SHA-256: {g['rom_sha256']}",
             f"License: {g['license']} (the entry of Homebrew Hub, gbdev/database). The text below, the file {g['license_url']}, covers {g.get('license_covers', 'the game')}.", ""]
    extra = [t for n in g.get("notices", []) for t in ("", *wrap(n).splitlines())]
    tail = ["", "Played by the Game Boy program of Tiny9: the machine is Peanut-GB (MIT), the sound unit is Tiny9's own; no Nintendo code and no boot ROM."]
    lines = wrap("\n".join(head)).splitlines() + [""] + wrap(license_text.strip()).splitlines() + extra + wrap("\n".join(tail)).splitlines()
    assert all(len(l.encode()) <= WRAP for l in lines), f"{g['id']}: a notices line is over {WRAP} bytes"
    data = ("\n".join(lines) + "\n").encode("utf-8")
    assert len(data) <= NOTES_MAX, f"{g['id']}: notices are {len(data)} bytes"
    return data


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--build", type=Path, default=HERE.parent.parent.parent / "engine" / "build" / "gameboy")
    ap.add_argument("--only", nargs="*")
    ap.add_argument("--program", type=Path, default=HERE.parent.parent.parent / "engine" / "build" / "web-carts" / "gameboy.t9", help="the program cart the covers are made with (none = no covers)")
    a = ap.parse_args()
    cfg = json.loads((HERE.parent / "games.json").read_text())
    src, out = a.build / "src" / "games", a.build / "carts"
    out.mkdir(parents=True, exist_ok=True)
    skipped, made = [], 0
    for g in cfg["games"]:
        if a.only and g["id"] not in a.only:
            continue
        try:
            rom = fetch.http(g["rom_url"], g["rom_sha256"], src / f"{g['id']}.gb")
            lic = fetch.http(g["license_url"], g["license_sha256"], src / f"{g['id']}.LICENSE").decode("utf-8")
        except Skip as e:
            skipped.append(g["id"])
            fetch.skipped(g["id"], e)
            continue
        raw = out / f"gb-{g['id']}.body"
        raw.write_bytes(body(rom, notices(g, lic)))
        subprocess.run([sys.executable, str(PACK), "--type", "data", "--target", "gameboy", "--name", g["name"], "--shelf", "Game Boy", "--made-with", f"{g['author']}, {g['year']}, {g['license']}".encode()[:48].decode("utf-8", "ignore"),
                        "--how", "\n".join(g["how"]), "--controls", g["controls"], str(raw), str(out / f"gb-{g['id']}.t9")], check=True, capture_output=True)
        raw.unlink()
        if "cover" in g:
            cover_cart.add(f"gb-{g['id']}", out / f"gb-{g['id']}.t9", a.program, crop=SCREEN_CROP, **g["cover"])
        made += 1
    print(f"gb_build: {made} carts in {out}" + (f", skipped: {' '.join(skipped)}" if skipped else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
