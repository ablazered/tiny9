#!/usr/bin/env python3
"""Make data carts for the Mega Drive program from ROM files, without rebuilding the engine or the program.

Usage: pack_rom.py FILE.md|FILE.gen|FILE.bin|FILE.smd [...] [--out DIR] [--threshold] [--ranged]

Output: DIR/<name>.t9 (default: next to the input file). No file is overwritten: an existing name gets the suffix -2, -3 ...
A file that is not a Mega Drive ROM or is longer than 5 MiB is refused. The other files in the list are packed.
A ROM that is too big for the 448 KB cart file window after deflate is stored raw and ranged. --ranged does this for any ROM."""
import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from md_body import EXTENSIONS as KNOWN, body  # noqa: E402

PACK = Path(__file__).resolve().parent.parent.parent.parent / "engine" / "tools" / "pack.py"
EXTENSIONS = {e: "megadrive" for e in KNOWN}


def free_name(folder: Path, stem: str) -> Path:
    path, n = folder / f"{stem}.t9", 2
    while path.exists():
        path, n = folder / f"{stem}-{n}.t9", n + 1
    return path


def pack_one(f: Path, folder: Path, threshold: bool, ranged: bool) -> Path:
    rom = f.read_bytes()
    name = re.sub(r"[^ -~]", "", f.stem).strip()[:48] or "Mega Drive game"
    notes = f"{name}\n\nYour own file {f.name}.\nNothing about it is stored by the program: the ROM is the cart.\n".encode()
    out = free_name(folder, re.sub(r"[^A-Za-z0-9]+", "-", name).strip("-").lower() or "rom")
    with tempfile.TemporaryDirectory(dir=folder) as tmp:
        raw = Path(tmp) / "rom.body"
        raw.write_bytes(body(rom, f.suffix.lower(), notes, threshold))
        subprocess.run([sys.executable, str(PACK), "--type", "data", "--target", EXTENSIONS[f.suffix.lower()], "--name", name, "--made-with", "your own file", "--how", "Your own ROM\nNotices first: A starts",
                        "--controls", "dpad=move Y=A B=B A=C start=start", *(["--ranged"] if ranged else []), str(raw), str(out)], check=True, capture_output=True, text=True)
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
