#!/usr/bin/env python3
"""Fetch Peanut-GB, named in core.json (pinned URL and SHA-256), into <build>/src/peanut/.
Write <build>/notices.c for the wasm build. The file holds the notices text of the program cart as a C string:
core, license, source and the verbatim license text.
Without network access and a cached copy, print one warning line, write nothing and exit 0.
Exit 1 if the hash differs or the pinned file is gone.

Usage: fetch_core.py [--build DIR]"""
import argparse
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ENGINE = HERE.parent.parent.parent / "engine"
sys.path.insert(0, str(ENGINE / "tools"))
sys.path.insert(0, str(HERE))
import fetch  # noqa: E402
from gb_build import wrap  # noqa: E402

NOTES_MAX = 4096          # Same value as GB_CORE_NOTES_MAX in gb_prog.h.


def header_comment(text: str) -> str:
    """Return the first /** ... */ block of a source file without asterisks. Peanut-GB has no license file, this comment is the license."""
    block = text[text.index("/*"):text.index("*/")]
    return "\n".join(line.lstrip(" /*\t").rstrip() for line in block.splitlines()[1:])


def notices(core: dict, src: Path) -> str:
    head = [f"Game Boy machine: {core['title']}", f"License: {core['license']}", f"Source: {core['source']}", f"Commit: {core['commit']}", "",
            "This cart contains the compiled machine, fetched from the source above when the cart was built (not part of the Tiny9 repository). Tiny9's own code (engine, sound, program) is MIT; Peanut-GB keeps its own license, the text follows.", ""]
    body = [(header_comment((src / t["file"]).read_text(errors="replace")) if t.get("header") else (src / t["file"]).read_text(errors="replace")).strip() + "\n" for t in core["license_texts"]]
    return wrap("\n".join(head) + "\n" + "\n".join(body))


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--build", type=Path, default=ENGINE / "build" / "gameboy")
    a = ap.parse_args()
    core = json.loads((HERE.parent / "core.json").read_text())
    src = a.build / "src" / "peanut"
    try:
        for f in core["files"]:
            fetch.http(f["url"], f["sha256"], src / f["name"])
    except fetch.Skip as e:
        fetch.skipped("peanut", e)
        return 0
    text = notices(core, src) + "\n"
    assert all(len(l.encode()) <= 63 for l in text.splitlines()) and len(text) <= NOTES_MAX, f"notices: {len(text)} bytes"
    lit = text.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n\"\n\"")
    (a.build / "notices.c").write_text(f'const char gb_core_notices[] =\n"{lit}";\nconst int gb_core_notices_len = sizeof gb_core_notices - 1;\n')
    print(f"fetch_core: peanut: {len(core['files'])} file, notices {len(text)} bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
