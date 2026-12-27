#!/usr/bin/env python3
"""board_gen.py [--check] [--boards DIR] [--out DIR]
Generates boards/generated/ from boards/*.json and boards/chips/*.json (schema: boards/README.md).
--boards DIR reads the board files from another directory. The output goes to DIR/generated unless --out sets another directory.
--variants FILE writes the catalog JSON of one board file to stdout, for loading in the web page or with `tiny9 --board`.
--check exits 1 when the files in boards/generated/ differ from the generator output."""
import argparse
import sys
from pathlib import Path

import board_colors as K
import board_emit as E
from board_model import ROOT, BoardError, check_board, load_all, load_chips, load_json


def generate(root, boards_dir=None):
    boards, chips, panels, warn = load_all(root, boards_dir)
    files = {"t9_board_type.h": E.BOARD_TYPE, "catalog.json": E.catalog(boards, chips, panels), "t9_catalog.h": E.catalog_header(boards, chips, panels)}
    if boards_dir is None:         # The Colors row belongs to the core, not to a board. The only copy is in the public generated directory.
        files["t9_colors.h"] = K.header(load_json(root / "boards" / "colors.json"))
    for b in boards:
        files[f"{b['id']}/t9_board.h"] = E.board_header(b, chips, panels)
        files[f"{b['id']}/t9_pins.h"] = E.pins_header(b, chips, panels)
        files[f"{b['id']}/sdkconfig.board"] = E.sdkconfig(b, chips)
    return files, warn


def one_board(root, path):
    chips, panels = load_chips(root), load_json(root / "boards" / "panels.json")
    b = load_json(path)
    check_board(b, chips, panels, Path(path).name)
    return [b], chips, panels


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--boards", type=Path, help="directory of board files (default boards/ of the root)")
    ap.add_argument("--out", type=Path, help="output directory (default <boards directory>/generated)")
    ap.add_argument("--variants", type=Path, metavar="BOARD.json", help="print the catalog JSON of this one board file")
    ap.add_argument("--root", type=Path, default=ROOT, help="tree with boards/ (tests)")
    a = ap.parse_args(argv)
    try:
        if a.variants:
            print(E.catalog(*one_board(a.root, a.variants)), end="")
            return 0
        files, warn = generate(a.root, a.boards)
    except BoardError as e:
        print(f"board_gen: {e}", file=sys.stderr)
        return 2
    a.out = a.out or (a.boards or a.root / "boards") / "generated"
    for w in warn:
        print(f"warning: {w}", file=sys.stderr)
    bad = [n for n, t in files.items() if not (a.out / n).is_file() or (a.out / n).read_text() != t]
    if a.check:
        for n in bad:
            print(f"stale: {a.out / n}", file=sys.stderr)
        return 1 if bad else 0
    for n in bad:
        (a.out / n).parent.mkdir(parents=True, exist_ok=True)
        (a.out / n).write_text(files[n])
    print(f"board_gen: {len(files)} files, {len(bad)} written")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
