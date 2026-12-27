#!/usr/bin/env python3
"""Usage: fetch_core.py [--build DIR]
Fetches Musashi (commit pinned in core.json) into DIR/src/musashi.
Generates the 68000 core in DIR/m68k and the machine notices in DIR/notices.c.
Without a network or a fetched copy, prints a SKIP line, exits with status 0 and does not create DIR/notices.c."""
import argparse
import json
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ENGINE = HERE.parent.parent.parent / "engine"
sys.path.insert(0, str(ENGINE / "tools"))
sys.path.insert(0, str(HERE.parent.parent / "common"))
import fetch  # noqa: E402
from notes import wrap  # noqa: E402

STAMP = "prepared"


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--build", type=Path, default=ENGINE / "build" / "megadrive")
    b = ap.parse_args().build
    c = json.loads((HERE.parent / "core.json").read_text())
    src, out = b / "src" / "musashi", b / "m68k"
    try:
        fetch.git(src, c["source"], c["commit"])
    except fetch.Skip as e:
        fetch.skipped("the Mega Drive program (Musashi)", e)
        return 0
    script = HERE / "prepare_m68k.py"
    stamp = c["commit"] + " " + str(script.stat().st_mtime_ns)
    if not (out / STAMP).exists() or (out / STAMP).read_text() != stamp:
        subprocess.run([sys.executable, str(script), str(src), str(out)], check=True)
        (out / STAMP).write_text(stamp)
    readme = (src / "readme.txt").read_text(encoding="latin-1")
    at = readme.index("Permission is hereby granted")
    text = readme[at:]
    text = " ".join(text[: text.index("SOFTWARE.") + 9].split()) if "SOFTWARE." in text[:2000] else " ".join(text[:1200].split())
    ym = (HERE.parent / "md_ym.c").read_text().split("*/")[0]
    ym = ym[ym.index("BSD 3-Clause"):].replace("\n * ", "\n").replace("\n *", "\n")
    ym = "\n\n".join(" ".join(p.split()) for p in ym.split("\n\n"))
    notes = "\n".join(["Mega Drive, a program of Tiny9 (MIT).", f"68000: {c['title']} ({c['license']}).", f"{c['source']}", f"commit {c['commit']}, cut down to the 68000.",
                       "YM2612: after ymfm by Aaron Giles (BSD-3-Clause).", "https://github.com/aaronsgiles/ymfm, rewritten in C.", "", "Copyright Karl Stenerud. All rights reserved.", text, "", ym, ""])
    lines = wrap(notes)
    body = "\n".join('    "' + line.replace("\\", "\\\\").replace('"', '\\"') + '\\n"' for line in lines.splitlines())
    (b / "notices.c").write_text(f"/* made by fetch_core.py */\nextern const char md_notices[];\nextern const int md_notices_len;\nconst char md_notices[] =\n{body}\n    \"\\n\";\nconst int md_notices_len = (int)sizeof md_notices - 1;\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
