#!/usr/bin/env python3
"""Makes data carts for the Sega program from ROM files. The engine and the program are not rebuilt.

Usage: pack_rom.py FILE.sms|FILE.gg|FILE.sg [...] [--out DIR] [--threshold] [--pal] [--ranged]

Output: DIR/<name>.t9 (default: next to the ROM file). An existing name gets the suffix -2, -3 and so on.
A file that is too short or longer than 1 MiB is refused, and the other files are packed.
A ROM is stored raw and marked as ranged when its deflated cart does not fit the 448 KB cart file window.
The --ranged option does the same for any ROM."""
import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from sega_body import MACHINES, body  # noqa: E402

PACK = Path(__file__).resolve().parent.parent.parent.parent / "engine" / "tools" / "pack.py"
EXTENSIONS = {e: "sega" for e in MACHINES}


def free_name(folder: Path, stem: str) -> Path:
    path, n = folder / f"{stem}.t9", 2
    while path.exists():
        path, n = folder / f"{stem}-{n}.t9", n + 1
    return path


def pack_one(f: Path, folder: Path, threshold: bool, pal: bool, ranged: bool) -> Path:
    rom = f.read_bytes()
    name = re.sub(r"[^ -~]", "", f.stem).strip()[:48] or "Game"
    notes = f"{name}\n\nYour own file {f.name}.\nNothing about it is stored by the program: the ROM is the cart.\n".encode()
    out = free_name(folder, re.sub(r"[^A-Za-z0-9]+", "-", name).strip("-").lower() or "rom")
    with tempfile.TemporaryDirectory(dir=folder) as tmp:
        raw = Path(tmp) / "rom.body"
        raw.write_bytes(body(rom, f.suffix.lower(), notes, threshold, pal))
        subprocess.run([sys.executable, str(PACK), "--type", "data", "--target", EXTENSIONS[f.suffix.lower()], "--name", name, "--made-with", "your own file", "--how", "Your own ROM\nNotices first: A starts",
                        "--controls", "dpad=move A=button 2 B=button 1 start=pause", *(["--ranged"] if ranged else []), str(raw), str(out)], check=True, capture_output=True, text=True)
    return out


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("files", nargs="+", type=Path)
    ap.add_argument("--out", type=Path)
    ap.add_argument("--threshold", action="store_true", help="ask for the threshold picture mode as the cart's default (the player can still change it)")
    ap.add_argument("--pal", action="store_true", help="a game for a PAL machine: 50 frames a second")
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
            out = pack_one(f, folder, a.threshold, a.pal, a.ranged)
        except (OSError, ValueError, subprocess.CalledProcessError) as e:
            why = (e.stderr.strip().splitlines() or [str(e)])[-1] if isinstance(e, subprocess.CalledProcessError) else str(e)
            print(f"pack_rom: {f}: refused: {why}", file=sys.stderr)
            status = 1
            continue
        print(f"pack_rom: {out} ({f.stat().st_size} bytes of ROM, target {EXTENSIONS[f.suffix.lower()]})")
    return status


if __name__ == "__main__":
    sys.exit(main())
