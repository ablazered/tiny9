#!/usr/bin/env python3
"""pack_rom.py FILE.ngp|FILE.ngc|FILE.ngpc [...] [--out DIR] [--threshold] [--ranged]
Makes data carts for the Neo Geo Pocket program from your ROM files, without rebuilding the engine or the program.
Output: DIR/<name>.t9 (default: next to the input file). Existing files are not overwritten (a suffix -2, -3 and so on is added).
Files that are too short or longer than 4 MiB are refused. The rest of the list is still packed.
A ROM over 448 KB after deflate is stored raw and marked as ranged. The --ranged option does this for any ROM."""
import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from ngp_body import EXTENSIONS as KNOWN, body  # noqa: E402

PACK = Path(__file__).resolve().parent.parent.parent.parent / "engine" / "tools" / "pack.py"
EXTENSIONS = {e: "ngp" for e in KNOWN}


def free_name(folder: Path, stem: str) -> Path:
    path, n = folder / f"{stem}.t9", 2
    while path.exists():
        path, n = folder / f"{stem}-{n}.t9", n + 1
    return path


def pack_one(f: Path, folder: Path, threshold: bool, ranged: bool) -> Path:
    rom = f.read_bytes()
    name = re.sub(r"[^ -~]", "", f.stem).strip()[:48] or "Neo Geo Pocket game"
    notes = f"{name}\n\nYour own file {f.name}.\nNothing about it is stored by the program: the ROM is the cart.\n".encode()
    out = free_name(folder, re.sub(r"[^A-Za-z0-9]+", "-", name).strip("-").lower() or "rom")
    with tempfile.TemporaryDirectory(dir=folder) as tmp:
        raw = Path(tmp) / "rom.body"
        raw.write_bytes(body(rom, notes, threshold))
        subprocess.run([sys.executable, str(PACK), "--type", "data", "--target", EXTENSIONS[f.suffix.lower()], "--name", name, "--made-with", "your own file", "--how", "Your own ROM\nNotices first: A starts",
                        "--controls", "dpad=move A=button A B=button B start=option", *(["--ranged"] if ranged or len(rom) > 2 << 20 else []), str(raw), str(out)], check=True, capture_output=True, text=True)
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
