#!/usr/bin/env python3
"""Check the player-visible names of the carts in LIST.
Usage: check_cart_names.py LIST [EXTRA_DIR]
LIST has one KEY=FILE entry per line (build/device-carts.list).
The user's own carts in EXTRA_DIR are not checked."""
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent / "tools"))
import pack

SMALL = {"a", "an", "and", "of", "the", "in", "on", "to", "for", "or"}
AS_WRITTEN = {"openNES Snake", "openNES Breakout"}
LUA, DATA = pack.TYPES["lua"], pack.TYPES["data"]


def wrong(name):
    if name in AS_WRITTEN:
        return None
    if name.endswith("."):
        return "ends with a full stop"
    start = True
    for word in name.split():
        first = next((c for c in word if c.isalnum()), "0")
        if first.islower() and not (not start and (word in SMALL or first >= "\u0400")):
            return f"the word {word!r} starts with a small letter"
        start = word.endswith(":")
    return None


extra = sys.argv[2] if len(sys.argv) > 2 else ""
files = dict(line.split("=", 1) for line in pathlib.Path(sys.argv[1]).read_text().splitlines() if line)
heads = {k: pack.parse(pathlib.Path(f).read_bytes()) for k, f in files.items() if not (extra and f.startswith(extra))}
name = {k: h["strings"][0].decode() for k, h in heads.items()}
program = {h["strings"][2].decode(): name[k] for k, h in heads.items() if h["type"] == LUA}
bad = [f"{k}: {name[k]!r}: {why}" for k in heads if (why := wrong(name[k]))]
for k, h in heads.items():
    game = program.get(h["strings"][1].decode()) if h["type"] == DATA else None
    if game and not name[k].startswith(game + ": "):
        bad.append(f"{k}: {name[k]!r}: the data of {game} is named {game + ': ...'!r}")
for line in bad:
    print("check_cart_names:", line)
sys.exit(1 if bad else 0)
