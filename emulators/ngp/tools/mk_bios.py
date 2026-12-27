#!/usr/bin/env python3
"""Fetch the BIOS that the machine starts with and write it as C: ng_bios, and ng_bios_notes (the BIOS license for the notices page).

Usage: mk_bios.py OUT.c [CACHE_DIR]

bios.json holds the pinned URL, SHA-256 and license. The repository does not store any part of the BIOS.
Without network access or a cached copy, the script prints one line, writes no file and exits with status 0 (SKIP)."""
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ENGINE = HERE.parent.parent.parent / "engine"
sys.path.insert(0, str(ENGINE / "tools"))
sys.path.insert(0, str(HERE.parent.parent / "common"))
import fetch  # noqa: E402
from notes import wrap  # noqa: E402

out = Path(sys.argv[1])
cache = Path(sys.argv[2]) if len(sys.argv) > 2 else out.parent / "src"
b = json.loads((HERE.parent / "bios.json").read_text())
try:
    data = fetch.http(b["url"], b["sha256"], cache / "bios_hle.bin")
    lic = fetch.http(b["license_url"], b["license_sha256"], cache / "bios_hle.LICENSE").decode("utf-8")
except fetch.Skip as e:
    fetch.skipped("the BIOS", e)
    sys.exit(0)
assert len(data) == 65536
notes = wrap(f"\nThe BIOS in this program is {b['title']} by {b['author']}, {b['license']}. Source: {b['source']}\n\n" + lic.strip()) + "\n"
raw = notes.encode("utf-8")
out.parent.mkdir(parents=True, exist_ok=True)
rows = lambda d: ",\n".join(",".join(map(str, d[i:i + 32])) for i in range(0, len(d), 32))
out.write_text(f"/* made by tools/mk_bios.py */\n#include <stdint.h>\nconst uint8_t ng_bios[65536] = {{\n{rows(data)}\n}};\nconst char ng_bios_notes[] = {{\n{rows(raw)}\n}};\nconst int ng_bios_notes_len = {len(raw)};\n")
