# Builds blobs/art.sheet and art.idx from art/*.lua. Sprites are pre-doubled, ringed, flashed and turned here: doing it in _init is too slow on ESP32-S3.
import re, os
H = os.path.dirname(os.path.abspath(__file__))
FILES = ["items_a", "items_b", "enemies", "bosses", "misc", "extra", "characters"]
ART, SRC = {}, {}
for f in FILES:
    for m in re.finditer(r'ART\.(\w+)\s*=\s*\{(.*?)\}', open(H + "/art/%s.lua" % f).read(), re.S):
        ART[m.group(1)] = re.findall(r'"([^"]*)"', m.group(2))
        SRC[m.group(1)] = f
ART["?"] = ["#########", "#ooooooo#", "#oo###oo#", "#ooooo#o#", "#ooo##oo#", "#ooooooo#", "#ooo#ooo#", "#########"]

def chunky(rows): return ["".join(c + c for c in r) for r in rows for _ in (0, 1)]
def outlined(rows):
    w, h = len(rows[0]), len(rows)
    ink = lambda x, y: 0 <= y < h and 0 <= x < w and rows[y][x] == "#"
    out = []
    for y in range(-1, h + 1):
        row = ""
        for x in range(-1, w + 1):
            c = rows[y][x] if 0 <= y < h and 0 <= x < w else "."
            if c == "." and any(ink(x + dx, y + dy) for dx in (-1, 0, 1) for dy in (-1, 0, 1)): c = "o"
            row += c
        out.append(row)
    return out
def flashed(rows): return [r.translate(str.maketrans("#o", "o#")) for r in rows]
def solid(rows): return [r.replace("o", "#") for r in rows]
def turn(rows, q):
    for _ in range(q): rows = ["".join(r[x] for r in rows) for x in range(len(rows[0]) - 1, -1, -1)]
    return rows

# Only enemies, bosses, heads and the lit bomb get flash sprites, because the sheet counts against the cart size limit.
FLASH = {k for k in ART if SRC.get(k) in ("enemies", "bosses", "characters") or k.endswith(("_down", "_side", "_sideb", "_up", "_shoot")) or k in ("bomb_lit", "isaac_hold")}
CHARS = {"isaac", "magdalene", "cain", "judas", "bluebaby", "eve", "samson", "azazel", "lazarus", "eden", "the_lost"}
SKIP = {k for k in ART if k.startswith("door_")}
SKIP |= {"rock", "rock_2", "tinted_rock", "poop", "poop_hit", "poop_flat", "tear", "enemy_tear", "body_down_1", "body_down_2", "body_side_1", "body_side_2"} & set(ART)
for k in SKIP: del ART[k]
TURN = {1: 0, 2: 3, 3: 2, 4: 1}
SPR = {}
for k, rows in ART.items():
    assert len(set(map(len, rows))) == 1, "ragged sprite " + k
    f = outlined(chunky(rows))
    SPR[k] = f
    if k in FLASH: SPR[k + "!"] = flashed(f)
    if k.endswith("_down") and k[:-5] in CHARS: SPR[k + "$"] = solid(f)
    if k in ("mom_eye", "mom_hand", "moms_knife"):
        for d, q in TURN.items():
            SPR["%s@%d" % (k, d)] = turn(f, q)
            SPR["%s!@%d" % (k, d)] = turn(flashed(f), q)

import sys
W = int(sys.argv[1]) if len(sys.argv) > 1 else 512
keys = sorted(SPR, key=lambda k: (-len(SPR[k]), k))
pos, x, y, sh = {}, 0, 0, 0
for k in keys:
    w, h = len(SPR[k][0]), len(SPR[k])
    if x + w > W: x, y, sh = 0, y + sh, 0
    pos[k] = (x, y, w, h)
    x += w; sh = max(sh, h)
Hh = y + sh
ink = bytearray((W // 8) * Hh); mask = bytearray((W // 8) * Hh)
for k, (x0, y0, w, h) in pos.items():
    for yy, r in enumerate(SPR[k]):
        for xx, c in enumerate(r):
            if c == ".": continue
            i = (y0 + yy) * (W // 8) + (x0 + xx) // 8
            b = 0x80 >> ((x0 + xx) % 8)
            mask[i] |= b
            if c == "#": ink[i] |= b
open(H + "/blobs/art.sheet", "wb").write(bytes(ink) + bytes(mask))
open(H + "/blobs/art.idx", "w").write("%d %d\n" % (W, Hh) + "".join("%s %d %d %d %d\n" % ((k,) + pos[k]) for k in sorted(pos)))
print(len(ART), "sprites,", len(SPR), "in the sheet", W, "x", Hh, "=", W * Hh, "px")
