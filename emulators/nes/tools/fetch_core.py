#!/usr/bin/env python3
"""Usage: fetch_core.py [--build DIR]

Fetches the NES machine named in core.json (PeakRacing/nes: a pinned commit, SHA-256 checked) into <build>/src/peak/.
Applies the project patches and writes <build>/notices.c (core, license text verbatim, modified files and changes).
Without a network or a cached archive: prints one warning line, writes nothing and exits 0.
Exits 1 if the hash differs or the pinned archive is gone."""
import argparse
import hashlib
import io
import json
import re
import shutil
import subprocess
import sys
import tarfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
ENGINE = ROOT.parent.parent / "engine"
sys.path.insert(0, str(ENGINE / "tools"))
sys.path.insert(0, str(HERE))
import fetch  # noqa: E402
sys.path.insert(0, str(Path(__file__).resolve().parent.parent.parent / "common"))
from notes import wrap  # noqa: E402

NOTES_MAX = 16384          # Must match NN_CORE_NOTES_MAX in nes_prog.h.


def extract(archive: bytes, keep: list[str], dest: Path) -> int:
    n = 0
    with tarfile.open(fileobj=io.BytesIO(archive), mode="r:gz") as tar:
        for m in tar:
            parts = m.name.split("/", 1)
            if not m.isreg() or len(parts) < 2 or ".." in parts[1].split("/") or not any(parts[1] == k or (k.endswith("/") and parts[1].startswith(k)) for k in keep):
                continue
            out = dest / parts[1]
            out.parent.mkdir(parents=True, exist_ok=True)
            out.write_bytes(tar.extractfile(m).read())
            n += 1
    return n


def apply(patches: list[dict], src: Path) -> None:
    for p in patches:
        text = (ROOT / p["file"]).read_bytes()
        r = subprocess.run(["patch", "-p1", "-s", "--no-backup-if-mismatch", "-d", str(src)], input=text, capture_output=True)
        if r.returncode:
            sys.exit(f"fetch_core: {p['file']} does not apply: {(r.stdout + r.stderr).decode(errors='replace').strip()}")


def boards(core: dict, src: Path, build: Path) -> None:
    dispatch = sorted({int(n) for n in re.findall(r"NES_CASE_LOAD_MAPPER\((\d+)\)", (src / "src/nes_mapper.c").read_text())})
    keep = core["mappers"]
    missing = [m for m in keep if not (src / f"src/nes_mapper/nes_mapper{m}.c").exists() or m not in dispatch]
    if missing:
        sys.exit(f"fetch_core: core.json lists boards the machine does not have: {missing}")
    (build / "mappers.txt").write_text(" ".join(map(str, keep)) + "\n")
    stubs = ['#include "nes.h"', "/* the boards that are not compiled in: the machine's dispatch still names them (core.json \"mappers\") */"]
    stubs += [f"int nes_mapper{m}_init(nes_t* nes) {{ (void)nes; return NES_ERROR; }}" for m in dispatch if m not in keep]
    (build / "stubs.c").write_text("\n".join(stubs) + "\n")


def notices(core: dict, src: Path) -> str:
    head = [f"NES machine: {core['title']}", f"License: {core['license']}", f"Source: {core['source']}", f"Commit: {core['commit']}", "",
            "This cart contains the compiled machine, fetched from the source above when the cart was built (not part of the Tiny9 repository). Tiny9's own code (engine, program) is MIT; this machine keeps its own license, the text follows.", "",
            "Files of the machine that Tiny9 modified (each carries a notice of it):"]
    for p in core["patches"]:
        head += [f"  {', '.join(p['modified'])}", f"    {p['description']}"]
    texts = [(src / f).read_text(errors="replace").strip() + "\n" for f in core["license_files"] if (src / f).exists()]
    return wrap("\n".join(head) + "\n\n" + "\n".join(texts))


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--build", type=Path, default=ENGINE / "build" / "nes")
    a = ap.parse_args()
    core = json.loads((ROOT / "core.json").read_text())
    src = a.build / "src" / "peak"
    stamp = src / ".pinned"
    want = hashlib.sha256((core["archive_sha256"] + "".join((ROOT / p["file"]).read_text() for p in core["patches"]) + str(core["mappers"])).encode()).hexdigest()
    if not (stamp.exists() and stamp.read_text() == want and (a.build / "notices.c").exists()):
        try:
            archive = fetch.http(core["archive_url"], core["archive_sha256"], None)
        except fetch.Skip as e:
            fetch.skipped("nes-core", e)
            return 0
        shutil.rmtree(src, ignore_errors=True)
        count = extract(archive, core["keep"], src)
        apply(core["patches"], src)
        boards(core, src, a.build)
        text = notices(core, src) + "\n"
        assert all(len(l.encode()) <= 63 for l in text.splitlines()) and len(text) <= NOTES_MAX, f"notices: {len(text)} bytes"
        lit = text.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n\"\n\"")
        (a.build / "notices.c").write_text(f'const char nn_core_notices[] =\n"{lit}";\nconst int nn_core_notices_len = sizeof nn_core_notices - 1;\n')
        stamp.write_text(want)
        print(f"fetch_core: nes core: {count} files, {len(core['patches'])} patches, notices {len(text)} bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
