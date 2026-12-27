# SPDX-License-Identifier: GPL-2.0-or-later
"""Usage: source_archive.py [-o OUT.tar.gz] [--check]

Packs the complete source of the Doom cart into one archive, for a release that includes the cart.
The default output is engine/build/doom/doom-source.tar.gz.
The archive does not contain the game data (tools/fetch_src.py downloads the data).
The same input files give the same archive.
--check: builds the module from the unpacked archive without a network and compares the result with engine/build/doom/doom.wasm.
The exit code is 1 when a byte differs.
Run --check after pack.sh, with the Python that has ziglang (PY of engine/tools/env.sh)."""
import argparse, gzip, hashlib, io, os, subprocess, sys, tarfile, tempfile
from pathlib import Path

PORT = Path(__file__).resolve().parent.parent
ROOT = PORT.parent.parent.parent
BUILD = ROOT / "engine/build/doom"
TOP = "doom-source"
NOT_SHIPPED = {"STATE.md", "ENGINE-NOTES.md"}
ENGINE_FILES = ["engine/include/tc_api.h", "engine/tools/env.sh", "engine/tools/sources.sh", "engine/tools/api.def", "engine/core/aot.h", "engine/core/cart.h", "web/wasmfuel.js"]
PACKER = ["fetch", "pack", "pack_cover", "img2sheet", "engine_need", "gen_bindings", "gen_native", "lua_lex"]
README = """# Source of Doom for Tiny9

This is the complete source of the cart `doom.t9` (and of its copies in the Tiny9 page and the full device images), under the GNU General Public License version 2 or later (`LICENSE`). The files in `engine/` and `web/` are parts of Tiny9 under the MIT license (`engine/LICENSE`).

- `games/ports/doom/`: the port, its patches and its scripts. Start with `README.md` there.
- `engine/build/doom/src/`: doomgeneric with the patches applied.
- `engine/build/doom/opl/`: the OPL music driver of Chocolate Doom and the DOSBox OPL emulator with the patches applied.
- `engine/tools/`, `engine/aot/`: the scripts that pack the cart and make its machine code for the ESP32-S3.

## Build

You need Python 3 and its package ziglang %s (`pip install ziglang==%s`).

    sh games/ports/doom/build.sh

The module is `engine/build/doom/doom.wasm`, the same bytes as in the cart. This step needs no network.

To pack the carts, run `sh games/ports/doom/pack.sh`. It downloads Freedoom at a pinned SHA-256 and needs the `tiny9` tool of the same release (`TINY9=/path/to/tiny9`). `engine/aot/README.md` describes how the machine code is made.
"""


def files() -> dict:
    out = {}
    def add(p: Path, name: str = "") -> None:
        out[name or p.relative_to(ROOT).as_posix()] = p.read_bytes()
    for p in PORT.rglob("*"):
        if p.is_file() and p.name not in NOT_SHIPPED and "__pycache__" not in p.parts:
            add(p)
    for d in ("src", "opl"):
        for p in (BUILD / d).rglob("*"):
            if p.is_file() and not p.name.startswith("dbopl_rates"):        # made by build.sh
                add(p)
    for f in ENGINE_FILES + [f"engine/tools/{m}.py" for m in PACKER]:
        add(ROOT / f)
    for p in (ROOT / "engine/aot").iterdir():
        if p.is_file():
            add(p)
    license = ROOT / "LICENSE"
    add(license if license.exists() else ROOT / "export/LICENSE", "engine/LICENSE")
    add(PORT / "LICENSE", "LICENSE")
    zig = next(l.split("=", 1)[1].strip() for l in open(ROOT / "t9") if l.startswith("ZIGLANG_VERSION="))
    out["README.md"] = (README % (zig, zig)).encode()
    return out


def archive(items: dict) -> bytes:
    raw = io.BytesIO()
    with tarfile.open(fileobj=raw, mode="w", format=tarfile.USTAR_FORMAT) as tar:
        for name in sorted(items):
            i = tarfile.TarInfo(f"{TOP}/{name}")
            i.size = len(items[name])
            i.mode = 0o644
            tar.addfile(i, io.BytesIO(items[name]))
    return gzip.compress(raw.getvalue(), 9, mtime=0)


def check(data: bytes) -> int:
    want = (BUILD / "doom.wasm").read_bytes()
    with tempfile.TemporaryDirectory(dir=BUILD) as d:
        with tarfile.open(fileobj=io.BytesIO(data)) as tar:
            tar.extractall(d, filter="data")
        dead = "http://127.0.0.1:9"
        env = {**os.environ, "PY": sys.executable, "http_proxy": dead, "https_proxy": dead}
        r = subprocess.run(["sh", "games/ports/doom/build.sh"], cwd=Path(d) / TOP, env=env, capture_output=True, text=True)
        built = Path(d) / TOP / "engine/build/doom/doom.wasm"
        if r.returncode or not built.exists():
            sys.exit(f"source_archive: the archive does not build: {(r.stdout + r.stderr)[-2000:]}")
        got = built.read_bytes()
    if got != want:
        sys.exit(f"source_archive: the module built from the archive differs from {BUILD / 'doom.wasm'} ({len(got)} and {len(want)} bytes)")
    print(f"source_archive: the archive builds the same doom.wasm, sha256 {hashlib.sha256(got).hexdigest()}")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("-o", "--output", type=Path, default=BUILD / "doom-source.tar.gz")
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()
    if not (BUILD / "src/.pinned").exists() or not (BUILD / "opl/.pinned").exists():
        sys.exit("source_archive: the sources are not fetched, run pack.sh first")
    items = files()
    data = archive(items)
    a.output.parent.mkdir(parents=True, exist_ok=True)
    a.output.write_bytes(data)
    print(f"source_archive: {a.output} {len(data)} bytes, {len(items)} files, sha256 {hashlib.sha256(data).hexdigest()}")
    return check(data) if a.check else 0


if __name__ == "__main__":
    sys.exit(main())
