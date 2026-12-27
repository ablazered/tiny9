#!/usr/bin/env python3
"""Turn a picture into a 1-bit sheet blob for sheet()/data(). `pack.py --blob-dir` accepts the blob.

usage:    img2sheet.py IN.png|IN.jpg [options] -o NAME.sheet
Options: see `tiny9 image --help`. The script looks for the tiny9 binary in $TINY9, then cli/dist/, then PATH.
Progressive or interlaced files, GIF, WebP, BMP, TIFF and other formats need Pillow (python -m pip install pillow, in a venv).

example:  img2sheet.py title.png --size 400x240 --method bayer -o build/blobs/title.sheet --preview build/title-preview.png
          pack.py --type lua --id mygame --name "My game" game.lua mygame.t9 --blob-dir build/blobs"""
import os, platform, shutil, subprocess, sys, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
NOT_C = ("progressive", "interlaced", "not a PNG or JPEG", "not supported")


def find_tiny9():
    if os.environ.get("TINY9"):
        return os.environ["TINY9"]
    system = {"linux": "linux", "darwin": "macos", "win32": "windows"}[sys.platform]
    arch = {"x86_64": "x86_64", "amd64": "x86_64", "aarch64": "aarch64", "arm64": "aarch64"}[platform.machine().lower()]
    built = ROOT.parent / "cli" / "dist" / f"tiny9-{system}-{arch}{'.exe' if system == 'windows' else ''}"
    return str(built) if built.exists() else shutil.which("tiny9") or sys.exit("img2sheet: no tiny9 binary (set TINY9, run cli/build.sh, or put tiny9 on PATH)")


def run(tiny9, args):
    return subprocess.run([tiny9, "image", *args], capture_output=True, text=True, encoding="utf-8")


def convert(args):
    tiny9 = find_tiny9()
    first = run(tiny9, args)
    if first.returncode == 0 or not any(word in first.stderr for word in NOT_C):
        return first
    try:
        from PIL import Image
    except ImportError:
        first.stderr += "img2sheet: Pillow could turn this file into a PNG: python -m pip install pillow (in a venv)\n"
        return first
    src = args[0]
    with tempfile.TemporaryDirectory(dir=Path(src).resolve().parent) as tmp:
        plain = Path(tmp) / "plain.png"
        Image.open(src).convert("RGBA").save(plain)
        return run(tiny9, [str(plain), *args[1:]])


def main():
    args = sys.argv[1:]
    if not args or args[0] in ("-h", "--help"):
        print(__doc__)
        return 0 if args else 2
    done = convert(args)
    sys.stdout.write(done.stdout); sys.stderr.write(done.stderr)
    return done.returncode


if __name__ == "__main__":
    sys.exit(main())
