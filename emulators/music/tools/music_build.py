#!/usr/bin/env python3
"""Fetch the modules listed in games.json and pack one data cart music-<id>.t9 per module into <build>/carts.
Downloads are checked against a pinned SHA-256 and cached in <build>/src.
Body format: "T9MU", u32 module length, u16 notices length, u16 list length, module, notices (UTF-8 lines), list (cart names, one per line).
An unreachable uncached module is skipped. A SHA-256 mismatch or HTTP 404/410 gives exit code 1.
usage: music_build.py [--build DIR] [--only ID ...]"""
import argparse
import hashlib
import json
import re
import struct
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ENGINE = HERE.parent.parent.parent / "engine"
PACK = ENGINE / "tools" / "pack.py"
sys.path.insert(0, str(ENGINE / "tools"))
import fetch  # noqa: E402
from fetch import Skip  # noqa: E402

NOTES_MAX = 2047     # Limits from the MU_ constants in mus.h. NOTES_MAX is MU_NOTES_MAX - 1.
NAME_MAX = 64
LIST_MAX = 32


def checker(build: Path) -> Path:
    exe = build / "test_time"
    src = [HERE.parent / f for f in ("test_time.c", "mus_time.c", "mus_mod.c", "mus_time.h", "mus_mod.h")]
    if not exe.exists() or any(s.stat().st_mtime > exe.stat().st_mtime for s in src):
        build.mkdir(parents=True, exist_ok=True)
        subprocess.run([sys.executable, "-W", "ignore", "-m", "ziglang", "cc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", f"-I{HERE.parent}",
                        *(str(s) for s in src[:3]), "-lm", "-o", str(exe)], check=True, cwd=ENGINE)
    return exe


def notices(g: dict) -> bytes:
    license = f"License: {g['license']}. {g['license_statement']}" if "file" in g else f"License: {g['license']} (the source page: \"{g['license_statement']}\")"
    lines = [g["name"], f"by {g['author']}" + (f", {g['year']}" if g.get("year") else ""), f"Source: {g['source']}", license]
    lines += g.get("notices", [])
    data = "\n".join(lines).encode("utf-8")
    assert len(data) <= NOTES_MAX, f"{g['id']}: notices are {len(data)} bytes"
    return data


def minutes(s: float) -> str:
    return f"{int(s) // 60}:{int(s) % 60:02d}"


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--build", type=Path, default=ENGINE / "build" / "music")
    ap.add_argument("--only", nargs="*")
    a = ap.parse_args()
    mods = json.loads((HERE.parent / "games.json").read_text())["modules"]
    assert len(mods) <= LIST_MAX and all(len(g["name"].encode()) <= NAME_MAX for g in mods)
    src, out = a.build / "src", a.build / "carts"
    out.mkdir(parents=True, exist_ok=True)
    test = checker(a.build)
    names = "\n".join(g["name"] for g in mods).encode("utf-8")
    skipped, made = [], 0
    for g in mods:
        if a.only and g["id"] not in a.only:
            continue
        path = src / f"{g['id']}.{g['ext']}"
        try:
            if "file" in g:
                mod = (HERE.parent / g["file"]).read_bytes()
                if hashlib.sha256(mod).hexdigest() != g["sha256"]:
                    sys.exit(f"music_build: {g['file']}: SHA-256 {hashlib.sha256(mod).hexdigest()} is not the pinned {g['sha256']}")
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(mod)
            else:
                mod = fetch.http(g["url"], g["sha256"], path)
        except Skip as e:
            skipped.append(g["id"])
            fetch.skipped(g["id"], e)
            continue
        r = subprocess.run([str(test), str(path)], capture_output=True, text=True)
        m = re.search(r", ([0-9.]+) s,", r.stdout)
        if r.returncode or not m:
            print(f"music_build: {g['id']} left out: the engine does not read it as its module player does ({r.stdout.strip()})")
            skipped.append(g["id"])
            continue
        note = notices(g)
        body = b"T9MU" + struct.pack("<IHH", len(mod), len(note), len(names)) + mod + note + names
        (out / f"{g['id']}.body").write_bytes(body)
        how = "\n".join([f"By {g['author']}", f"Length {minutes(float(m.group(1)))}, {g['ext'].upper()}", f"{g['license']}, The Mod Archive" if "modarchive.org" in g["source"] else g["license"],
                         "A pause or play, LEFT RIGHT other modules"])
        made_with = f"{g['author']}, {g['license']}".encode()[:48].decode("utf-8", "ignore")
        subprocess.run([sys.executable, str(PACK), "--type", "data", "--target", "music", "--name", g["name"], "--shelf", "Music", "--ranged", "--made-with", made_with,
                        "--how", how,
                        str(out / f"{g['id']}.body"), str(out / f"music-{g['id']}.t9")], check=True, capture_output=True)
        made += 1
    print(f"music_build: {made} carts in {out}" + (f", skipped: {' '.join(skipped)}" if skipped else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
