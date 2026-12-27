#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Fetch the Doom engine and the game data named in core.json into DIR (default: engine/build/doom).

Usage: fetch_src.py [--build DIR] [--no-data]

  DIR/src/       doomgeneric at the pinned commit, with the project patches applied. The SHA-256 of the source archive is checked.
  DIR/opl/       the OPL music driver of Chocolate Doom 3.1.0 and the DOSBox OPL emulator (dbopl) of Chocolate Doom 2.2.1, pinned the same way
  DIR/freedoom/  freedoom1.wad and the license files of the pinned Freedoom release. The SHA-256 of the zip is checked.
                 The zip is cached as DIR/freedoom.zip.

--no-data: skip the game data. The program build does not need the game data.
The repository stores neither the engine nor the game data.
Without a network and a cached copy, the script prints one SKIP line and exits with 0.
On a hash mismatch or a patch that does not apply, the script exits with 1."""
import argparse, hashlib, io, json, shutil, subprocess, sys, tarfile, zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
ENGINE = ROOT.parent.parent.parent / "engine"
sys.path.insert(0, str(ENGINE / "tools"))
import fetch  # noqa: E402


def engine_src(core: dict, build: Path) -> None:
    src = build / "src"
    stamp = src / ".pinned"
    want = hashlib.sha256((core["archive_sha256"] + "".join((ROOT / p["file"]).read_text(encoding="latin-1") for p in core["patches"])).encode()).hexdigest()
    if stamp.exists() and stamp.read_text() == want:
        return
    archive = fetch.http(core["archive_url"], core["archive_sha256"], None)
    shutil.rmtree(src, ignore_errors=True)
    n = 0
    with tarfile.open(fileobj=io.BytesIO(archive), mode="r:gz") as tar:
        for m in tar:
            parts = m.name.split("/", 1)
            if not m.isreg() or len(parts) < 2 or ".." in parts[1].split("/"):
                continue
            if not any(parts[1] == k or (k.endswith("/") and parts[1].startswith(k)) for k in core["keep"]):
                continue
            out = src / parts[1]
            out.parent.mkdir(parents=True, exist_ok=True)
            out.write_bytes(tar.extractfile(m).read())
            n += 1
    for p in core["patches"]:
        r = subprocess.run(["patch", "-p1", "-s", "--no-backup-if-mismatch", "-d", str(src)], input=(ROOT / p["file"]).read_bytes(), capture_output=True)
        if r.returncode:
            sys.exit(f"fetch_src: {p['file']} does not apply: {(r.stdout + r.stderr).decode(errors='replace').strip()}")
    stamp.write_text(want)
    print(f"fetch_src: doomgeneric {core['commit'][:7]}: {n} files, {len(core['patches'])} patches")


def opl_src(items: list, build: Path) -> None:
    out = build / "opl"
    want = hashlib.sha256(("".join(i["archive_sha256"] for i in items) + "".join((ROOT / p["file"]).read_text() for i in items for p in i.get("patches", []))).encode()).hexdigest()
    if (out / ".pinned").exists() and (out / ".pinned").read_text() == want:
        return
    out.mkdir(parents=True, exist_ok=True)
    for it in items:
        archive = fetch.http(it["archive_url"], it["archive_sha256"], None)
        with tarfile.open(fileobj=io.BytesIO(archive), mode="r:gz") as tar:
            for m in tar:
                parts = m.name.split("/", 1)
                if m.isreg() and len(parts) == 2 and parts[1] in it["keep"]:
                    (out / parts[1].rsplit("/", 1)[-1]).write_bytes(tar.extractfile(m).read())
        for p in it.get("patches", []):            # The patches use opl/FILE paths, so they are applied in DIR, not in DIR/opl.
            r = subprocess.run(["patch", "-p1", "-s", "--no-backup-if-mismatch", "-d", str(build)], input=(ROOT / p["file"]).read_bytes(), capture_output=True)
            if r.returncode:
                sys.exit(f"fetch_src: {p['file']} does not apply: {(r.stdout + r.stderr).decode(errors='replace').strip()}")
    (out / ".pinned").write_text(want)
    print(f"fetch_src: OPL driver and emulator: {sum(len(i['keep']) for i in items)} files")


def game_data(data: dict, build: Path) -> None:
    out = build / "freedoom"
    if all((out / k).exists() for k in data["keep"]) and (out / ".pinned").exists() and (out / ".pinned").read_text() == data["archive_sha256"]:
        return
    z = fetch.http(data["archive_url"], data["archive_sha256"], build / "freedoom.zip")
    out.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(io.BytesIO(z)) as zf:
        for name in zf.namelist():
            base = name.rsplit("/", 1)[-1]
            if base in data["keep"]:
                (out / base).write_bytes(zf.read(name))
    (out / ".pinned").write_text(data["archive_sha256"])
    print(f"fetch_src: Freedoom {data['version']}: {', '.join(data['keep'])}")


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--build", type=Path, default=ENGINE / "build" / "doom")
    ap.add_argument("--no-data", action="store_true", help="the sources only")
    a = ap.parse_args()
    core = json.loads((ROOT / "core.json").read_text())
    try:
        engine_src(core["engine"], a.build)
        opl_src(core["opl"], a.build)
        if not a.no_data:
            game_data(core["data"], a.build)
    except fetch.Skip as e:
        fetch.skipped("doom sources and data", e)
    return 0


if __name__ == "__main__":
    sys.exit(main())
