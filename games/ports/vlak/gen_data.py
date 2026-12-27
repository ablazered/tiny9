#!/usr/bin/env python3
"""gen_data.py OUT_DIR (needs Pillow, OUT_DIR is data): writes the data files of the cart from the sources in orig/.

levels  51 x 240 characters, row by row: '.' empty, '#' wall, '$' engine, '@' gate, 'A'..'S' the 19 things.
        Level 0 is the title picture (the picture spells VLAK), 1..50 are the levels.
moves   solutions, one line per level (L U R D)
t12 t14 t20 t24 t32  the tiles of art/tiles.py
e12 e14 e20 e24 e32  the engine of art/tiles.py, in tiles larger than a cell"""
import os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "art"))
import tiles

REF = os.path.join(HERE, "orig")
SIGN = dict(zip("CRY CRO TRE APL COW CHE POL GIR ICE CAK COM CAR BAL CLO ELE GLA MON AIR LEM EMP WAL LOC GAT".split(), "ABCDEFGHIJKLMNOPQRS.#$@"))


def levels():
    title = open(os.path.join(REF, "VLAK200.SCN"), encoding="utf-8").read().split("DEMOS\n")[1].split("\n")
    rows, moves = ["".join(title[1:13])], [re.sub("[^LURD]", "", title[0])]
    cpp = open(os.path.join(REF, "levels.cpp"), encoding="latin1").read()
    cells = "".join(SIGN[w] for w in re.findall(r"\b([A-Z]{3}),", cpp.split("Levels[")[1].split("};")[0]))
    rows += [cells[i * 240:i * 240 + 240] for i in range(1, 51)]
    blocks = re.split(r"//\s*\d+:", cpp.split("Solution[LEVNUM+1]")[1])[2:]
    moves += ["".join(re.findall('"([A-Z]*)"', b)) for b in blocks]
    assert len(rows) == len(moves) == 51 and all(len(r) == 240 and r.count("$") == r.count("@") == 1 for r in rows)
    return "".join(rows), "\n".join(moves) + "\n"


if __name__ == "__main__":
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)

    def save(name, data):
        with open(os.path.join(out, name), "wb") as f:
            f.write(data)
    cells, moves = levels()
    save("levels", cells.encode()), save("moves", moves.encode())
    for size in (12, 14, 20, 24, 32):
        save("t%d" % size, tiles.pack(tiles.make(size), size, size))
        e = size + 2 * tiles.margin(size)
        save("e%d" % size, tiles.pack(tiles.engines(size), e, e, 12, 1))
