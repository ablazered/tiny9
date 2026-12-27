"""Puts a cover into a packed cart.

The cover is a screenshot of frame `at`, by default the first frame from 2 s with 2 % ink.
keys: input script of `tiny9 run --keys` that gets past notices and title text.
crop: "X,Y,W,H", the game area in the x2 screenshot.
method: dithering method of the cover (default: thresh).
target: the program cart of a data cart.
The cart stays unchanged if the `tiny9` binary, the program cart or a usable screenshot is missing."""
import shlex
import subprocess
import sys
from pathlib import Path

ENGINE = Path(__file__).resolve().parent.parent


def add(cart_id: str, cart: Path, target: Path | None = None, keys: str | None = None, at: int | None = None, crop: str | None = None, method: str | None = None) -> bool:
    if target is not None and not target.exists():
        return False
    run = (["--target", str(target)] if target else []) + (["--keys", keys] if keys else [])
    sh = subprocess.run(["sh", str(ENGINE / "tools/cover.sh")] + (["--at", str(at)] if at else []) + (["--crop", crop] if crop else []) + (["--method", method] if method else []) + [cart_id, str(cart)] + run,
                        cwd=ENGINE, capture_output=True, text=True, check=True)
    if not sh.stdout.strip():
        return False
    tmp = cart.with_suffix(".cover")
    subprocess.run([sys.executable, str(ENGINE / "tools/pack.py"), "--add-cover", *shlex.split(sh.stdout), str(cart), str(tmp)], check=True, capture_output=True)
    tmp.replace(cart)
    return True
