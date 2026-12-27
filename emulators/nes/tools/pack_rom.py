#!/usr/bin/env python3
"""pack_rom.py FILE.nes [FILE.nes ...] [--out DIR] [--threshold] [--ranged]
Packs iNES and NES 2.0 ROM files into data carts for the NES program.
Output: DIR/<name>.t9 (default: next to the ROM). A taken name gets a suffix (-2, -3 ...).
A ROM above 448 KB after deflate is stored raw as a ranged cart. --ranged does this for any ROM.
The cart reports an unsupported mapper on screen at start."""
import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from nes_body import body  # noqa: E402

PACK = Path(__file__).resolve().parent.parent.parent.parent / "engine" / "tools" / "pack.py"
EXTENSIONS = {".nes": "nes"}


def free_name(folder: Path, stem: str) -> Path:
    path, n = folder / f"{stem}.t9", 2
    while path.exists():
        path, n = folder / f"{stem}-{n}.t9", n + 1
    return path


def pack_one(f: Path, folder: Path, threshold: bool, ranged: bool = False) -> Path:
    rom = f.read_bytes()
    name = re.sub(r"[^ -~]", "", f.stem).strip()[:48] or "NES game"
    notes = f"{name}\n\nYour own file {f.name}.\nNothing about it is stored by the program: the ROM is the cart.\n".encode()
    out = free_name(folder, re.sub(r"[^A-Za-z0-9]+", "-", name).strip("-").lower() or "rom")
    with tempfile.TemporaryDirectory(dir=folder) as tmp:
        raw = Path(tmp) / "rom.body"
        raw.write_bytes(body(rom, notes, threshold))
        subprocess.run([sys.executable, str(PACK), "--type", "data", "--target", EXTENSIONS[f.suffix.lower()], "--name", name, "--made-with", "your own file", "--how", "Your own ROM\nNotices first: A starts",
                        "--controls", "dpad=move A=A B=B start=start select=select", *(["--ranged"] if ranged else []), str(raw), str(out)], check=True, capture_output=True, text=True)
    return out


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("files", nargs="+", type=Path)
    ap.add_argument("--out", type=Path)
    ap.add_argument("--threshold", action="store_true", help="ask for the threshold picture mode as the cart's default (the player can still change it)")
    ap.add_argument("--ranged", action="store_true", help="store the cart raw and mark it as read in ranges, whatever its size")
    a = ap.parse_args()
    status = 0
    for f in a.files:
        if f.suffix.lower() not in EXTENSIONS:
            print(f"pack_rom: {f}: no program opens {f.suffix or 'files without an extension'} (known: {', '.join(sorted(EXTENSIONS))})", file=sys.stderr)
            status = 1
            continue
        folder = a.out or f.parent
        try:
            folder.mkdir(parents=True, exist_ok=True)
            out = pack_one(f, folder, a.threshold, a.ranged)
        except (OSError, ValueError, subprocess.CalledProcessError) as e:
            why = (e.stderr.strip().splitlines() or [str(e)])[-1] if isinstance(e, subprocess.CalledProcessError) else str(e)
            print(f"pack_rom: {f}: refused: {why}", file=sys.stderr)
            status = 1
            continue
        print(f"pack_rom: {out} ({f.stat().st_size} bytes of ROM, target {EXTENSIONS[f.suffix.lower()]})")
    return status


if __name__ == "__main__":
    sys.exit(main())
