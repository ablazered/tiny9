#!/usr/bin/env python3
"""Makes data carts for the Game Boy program from ROM files (.gb, .gbc). No rebuild is needed.

Usage: pack_rom.py FILE [FILE ...] [--out DIR] [--threshold] [--ranged]

Output: DIR/<name>.t9 (default: next to the input file). No file is overwritten: an existing name gets the suffix -2, -3 and so on.
A cart larger than the 448 KB cart file window after deflate is stored raw and ranged. The option --ranged does this for any ROM."""
import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from gb_body import ROM_MAX, body  # noqa: E402

PACK = Path(__file__).resolve().parent.parent.parent.parent / "engine" / "tools" / "pack.py"
EXTENSIONS = {".gb": "gameboy", ".gbc": "gameboy"}
SUPPORTED = {0, 1, 2, 3, 5, 6, 8, 9, 15, 16, 17, 18, 19, 25, 26, 27, 28, 29, 30}      # cartridge types the program runs (header byte 0x147)


def title(rom: bytes, fallback: str) -> str:
    raw = rom[0x134:0x143].split(b"\0")[0].decode("ascii", "ignore").strip()
    raw = re.sub(r"[^ -~]", "", raw)
    return raw or fallback


def refusal(f: Path, rom: bytes) -> str | None:
    if not 0x150 <= len(rom) <= ROM_MAX:
        return f"{len(rom)} bytes: a Game Boy ROM is 336 bytes to {ROM_MAX} bytes (1 MiB)"
    if rom[0x147] not in SUPPORTED:
        return f"cartridge type {rom[0x147]:02X} is not one this program runs (MBC1/2/3/5 and no mapper)"
    return None


def free_name(folder: Path, stem: str) -> Path:
    path, n = folder / f"{stem}.t9", 2
    while path.exists():
        path, n = folder / f"{stem}-{n}.t9", n + 1
    return path


def pack_one(f: Path, folder: Path, threshold: bool, ranged: bool = False) -> Path:
    rom = f.read_bytes()
    why = refusal(f, rom)
    if why:
        raise ValueError(why)
    name = title(rom, f.stem)[:48]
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
