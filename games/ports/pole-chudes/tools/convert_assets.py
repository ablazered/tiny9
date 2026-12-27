#!/usr/bin/env python3
"""Convert the Pole Chudes 2 assets (data (c) Bashurov, from fersatgit/Pole2 via DenisSergeevitch/pole-chudes-2) to 1-bit Lua parts.

usage: convert_assets.py SRC_DIR OUT_PARTS_DIR [PREVIEW_DIR]
  SRC_DIR   clone of DenisSergeevitch/pole-chudes-2 (reads web/public/assets/*)
  Output    parts/02_spr_*.lua (sprites at 5/8 scale, 1 bit, mask where the DOS draw call has a transparent color),
            parts/02_col_*.lua (the EGA colors of the sprites, for a display that shows them),
            parts/03_q_*.lua   (686 word/theme pairs from POLE.OVL), parts/04_top8.lua (POLE.PIC initial table)."""
import json, os, sys
from PIL import Image

SRC, OUT = sys.argv[1], sys.argv[2]
PV = sys.argv[3] if len(sys.argv) > 3 else None
A = os.path.join(SRC, "web/public/assets")
PAL = [(0,0,0),(0,0,0xaa),(0,0xaa,0),(0,0xaa,0xaa),(0xaa,0x55,0),(0xff,0xaa,0xaa),(0xff,0xaa,0x55),(0xaa,0xaa,0xaa),
       (0x55,0x55,0x55),(0x55,0x55,0xff),(0x55,0xff,0x55),(0x55,0xff,0xff),(0xff,0x55,0x55),(0xff,0x55,0xff),(0xff,0xff,0x55),(0xff,0xff,0xff)]
RGB2I = {c: i for i, c in enumerate(PAL)}
# transparent palette index for each sprite (16 = none)
TRANS = {}
for i in range(0, 4): TRANS[i] = 3
for i in range(4, 17): TRANS[i] = 7
TRANS[17] = 8
for i in (18, 19, 20): TRANS[i] = 16
for i in (21, 22, 23, 24, 25, 26, 28, 29, 39, 48, 49, 50, 51, 53, 54, 55, 56, 57, 58, 59, 60): TRANS[i] = 2
TRANS.update({27: 7, 30: 1, 31: 1, 32: 1, 33: 1, 34: 1, 35: 1, 36: 7, 37: 7, 38: 7, 40: 7, 41: 7, 42: 16, 43: 16, 44: 16,
              45: 16, 46: 7, 47: 7, 52: 16})
NAMES = {0:"wheel0",1:"wheel1",2:"wheel2",3:"wheel3",4:"plus",5:"i5",6:"i10",7:"i15",8:"i20",9:"death",10:"x2",11:"x4",12:"zero",
         13:"prize",14:"i25",15:"i50",16:"arrow",17:"lb0",18:"lb1",19:"lb2",20:"lb3",21:"p_choose_l",22:"p_left",23:"as_stay",
         24:"as_m1",25:"as_m2",26:"as_m3",27:"yak_base",28:"snik",29:"hand",30:"money",31:"brick1",32:"brick2",33:"brick3",
         34:"lamp",35:"bubble",36:"box_closed",37:"box_open",38:"box_money",39:"bubble2",40:"wall_l",41:"wall_r",42:"yak_act",
         43:"eyes_open",44:"eyes_close",45:"yak_pas",46:"logo_pole",47:"logo_chudes",48:"c_ia",49:"c_carlsen",50:"c_owl",
         51:"c_rabbit",52:"adware",53:"c_pyat",54:"c_vinny",55:"c_freken",56:"c_bagira",57:"p_choose_r",58:"p_right",59:"player",60:"rub"}
BAYER = [[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]]
K = 5 / 8

KX = {35: 0.75, 39: 0.8}   # Speech bubbles are scaled wider than 5/8: the engine font has 6 px per letter, the DOS font 8 px.

def shrink(idx, w, h, t, kx):
    nw, nh = max(1, int(w * kx + 0.5)), max(1, int(h * K + 0.5))
    sx, sy = w / nw, h / nh
    cols, alpha = [], []
    for j in range(nh):
        for i in range(nw):
            x0, x1, y0, y1 = i * sx, (i + 1) * sx, j * sy, (j + 1) * sy
            tot = cov = 0.0
            seen = {}
            for yy in range(int(y0), min(h, int(y1) + 1)):
                wy = min(y1, yy + 1) - max(y0, yy)
                if wy <= 0: continue
                for xx in range(int(x0), min(w, int(x1) + 1)):
                    wx = min(x1, xx + 1) - max(x0, xx)
                    if wx <= 0: continue
                    a = wx * wy; tot += a
                    c = idx[yy * w + xx]
                    if c != t: cov += a; seen[c] = seen.get(c, 0) + a
            alpha.append(cov / tot if tot else 0)
            cols.append({c: a / cov for c, a in seen.items()} if cov else {})
    return nw, nh, cols, alpha

def color(idx, w, h, t, nw, nh, alpha):
    sx, sy = w / nw, h / nh
    out = []
    for j in range(nh):
        for i in range(nw):
            x0, x1, y0, y1 = i * sx, (i + 1) * sx, j * sy, (j + 1) * sy
            area = {}
            for yy in range(int(y0), min(h, int(y1) + 1)):
                wy = min(y1, yy + 1) - max(y0, yy)
                if wy <= 0: continue
                for xx in range(int(x0), min(w, int(x1) + 1)):
                    wx = min(x1, xx + 1) - max(x0, xx)
                    c = idx[yy * w + xx]
                    if wx > 0 and c != t: area[c] = area.get(c, 0) + wx * wy * (1.5 if c == 0 else 1)
            out.append(max(area, key=area.get) if area and alpha[j * nw + i] >= 0.5 else t)
    return out

RUN = (1, 2, 3, 5, 12)
def runs(px):
    """Encode runs of one color as printable characters: 5 * color + index of the length in RUN, counted from '#' and skipping the backslash.
colors_of in 06_draw.lua reads this format."""
    s, i = "", 0
    while i < len(px):
        n = 1
        while i + n < len(px) and px[i + n] == px[i]: n += 1
        i += n
        while n:
            k = max(k for k in range(5) if RUN[k] <= n)
            v = 5 * px[i - 1] + k
            s += chr(35 + v if v < 57 else 36 + v)
            n -= RUN[k]
    return s

def render(nw, nh, cols, alpha, lines, tones):
    bits = []
    for j in range(nh):
        for i in range(nw):
            k = j * nw + i
            on = False
            if alpha[k] >= 0.5:
                c = cols[k]
                if any(c.get(n, 0) >= th for n, th in lines.items()): on = True
                else: on = BAYER[j & 3][i & 3] < tones.get(max(c, key=c.get), 0)
            bits.append(1 if on else 0)
    return bits

# DOS palette index -> ink sixteenths (0 paper, 16 ink)
TONE = {0: 16, 1: 12, 2: 8, 3: 4, 4: 8, 6: 3, 7: 3, 8: 8, 9: 8, 10: 4, 12: 8}
DEFAULT = ({0: 0.35}, TONE)
RULES = {
    **{n: ({0: 0.45, 2: 0.3, 10: 0.45}, {0: 16}) for n in range(0, 4)},
    4: ({0: 0.45, 1: 0.45}, {}),
    **{n: ({0: 0.3}, {3: 4, 8: 8, 7: 3, 4: 6, 12: 8}) for n in (27, 42, 43, 44, 45)},
    30: ({0: 0.45}, {4: 8, 1: 12}),   60: ({0: 0.45}, {4: 8}),
    31: ({1: 0.4}, {3: 8, 9: 4}),  32: ({1: 0.4}, {3: 8, 9: 4}),  33: ({1: 0.4}, {3: 8, 9: 4}),
    40: ({0: 0.3, 1: 0.35}, {3: 8, 9: 4}), 41: ({0: 0.3, 1: 0.35}, {3: 8, 9: 4}),
    34: ({0: 0.3}, {2: 16, 10: 4}),
    **{n: ({0: 0.35}, {4: 8, 14: 2}) for n in (23, 24, 25, 26)},
    **{n: ({0: 0.55}, {4: 8, 6: 2, 8: 8, 7: 3}) for n in (36, 37, 38)},
}

# hand-drawn pictures at console size: '#' ink, '.' paper, ' ' transparent
HAND = {
    "prize": [
        "    #########",
        "    #########",
        "   ###   ### ",
        "   ###   ### ",
        "  ###   ###  ",
        "  ###   ###  ",
        " ###   ###   ",
        " ###   ###   ",
        "###   ###    ",
        "###   ###    "],
    "zero": [
        "  #########  ",
        " ###.....### ",
        "##..####..## ",
        "#..##.###..##",
        "#...####....#",
        "#.....####..#",
        "##........#.#",
        "#.#..#####..#",
        "#..#.......##",
        "#...#######  "],
    "death": [
        "   #######   ",
        "  #########  ",
        "  #..###..#  ",
        "  #..###..#  ",
        "  ####.####  ",
        "   ##...##   ",
        "## #.#.#.# ##",
        "  ###   ###  ",
        "    #####    ",
        "###       ###"],
    "hand": [
        "##########",
        "##########",
        " #......# ",
        " ######## ",
        "  #....#  ",
        " #.....#  ",
        "#......## ",
        "#.......# ",
        "#.......# ",
        "#..#..#.# ",
        " ##.#.#.# ",
        "  #.# ##  ",
        "  #.#     ",
        "  #.#     ",
        "  #.#     ",
        "   #      "],
    "arrow": ["  ##  ", "  ##  ", " #..# ", " #..# ", " #..# ", "#....#", "#....#", "######"] + [" #..# "] * 21 + [" #### "],
}
DIGIT = {"0": [" ### ", "#####", "## ##", "## ##", "## ##", "## ##", "## ##", "## ##", "#####", " ### "],
         "1": ["  ###", " ####", "#####", "  ###", "  ###", "  ###", "  ###", "  ###", "  ###", "  ###"],
         "2": [" ### ", "#####", "## ##", "## ##", "   ##", "  ###", " ### ", "###  ", "#####", "#####"],
         "4": ["  ## ", "  ## ", " ### ", " ### ", "#### ", "## # ", "#####", "#####", "  ## ", "  ## "],
         "5": ["#####", "#####", "##   ", "#### ", "#####", "## ##", "   ##", "## ##", "#####", " ### "]}
TIMES = ["     ", "     ", "     ", "# # #", " ### ", "#####", " ### ", "# # #", "     ", "     "]
for name, left, digits, ink in (("i5", 4, "5", "."), ("i10", 1, "10", "."), ("i15", 1, "15", "."), ("i20", 1, "20", "."), ("i25", 1, "25", "#"), ("i50", 1, "50", "#"),
                                ("x2", 1, "x2", "#"), ("x4", 1, "x4", "#")):
    HAND[name] = [(" " * left + " ".join((TIMES if c == "x" else DIGIT[c])[r] for c in digits)).ljust(13).replace("#", ink) for r in range(10)]
GLYPH = {"S": [".###", "#...", "#...", ".##.", "...#", "...#", "###."], "N": ["#..#", "##.#", "##.#", "#.##", "#.##", "#..#", "#..#"],
         "I": ["#", "#", "#", "#", "#", "#", "#"], "C": [".##", "#..", "#..", "#..", "#..", "#..", ".##"],
         "K": ["#..#", "#.#.", "##..", "##..", "#.#.", "#.#.", "#..#"], "E": ["###", "#..", "#..", "##.", "#..", "#..", "###"],
         "R": ["###.", "#..#", "#..#", "###.", "#.#.", "#..#", "#..#"]}
word = [".".join(GLYPH[c][r] for c in "SNICKERS") for r in range(7)]
w = len(word[0]) + 8
HAND["snik"] = ([" " + "#" * (w - 2) + " ", "###" + "." * (w - 6) + "###"] + ["###." + row + ".###" for row in word]
                + ["###" + "." * (w - 6) + "###", " " + "#" * (w - 2) + " "])

HANDC = {"plus": {"#": 1}, "zero": {"#": 0, ".": 5}, "arrow": {"#": 12, ".": 14}, "hand": {"#": 0, ".": 5}, "snik": {"#": 1, ".": 15}}

def edge(bits, mask, w, h, only=None):
    out = list(bits)
    for j in range(h):
        for i in range(w):
            k = j * w + i
            if mask[k] and (only is None or only[k]) and any(not (0 <= i + a < w and 0 <= j + b < h) or not mask[k + a + b * w]
                                                              for a, b in ((-1, 0), (1, 0), (0, -1), (0, 1))): out[k] = 1
    return out

def fill_specks(idx, w, h, c, to, most):
    seen = set()
    for k0 in range(w * h):
        if idx[k0] != c or k0 in seen: continue
        area, todo = [], [k0]; seen.add(k0)
        while todo:
            k = todo.pop(); area.append(k)
            for n in ((k - 1) if k % w else -1, (k + 1) if k % w < w - 1 else -1, k - w, k + w):
                if 0 <= n < w * h and idx[n] == c and n not in seen: seen.add(n); todo.append(n)
        if len(area) <= most:
            for k in area: idx[k] = to

def pack(flags, w, h):
    stride = (w + 7) // 8
    out = bytearray(stride * h)
    for j in range(h):
        for i in range(w):
            if flags[j * w + i]: out[j * stride + (i >> 3)] |= 0x80 >> (i & 7)
    return bytes(out)

def lit(b):
    s = []
    for c in b:
        if 32 <= c < 127 and c not in (34, 92): s.append(chr(c))
        else: s.append("\\%03d" % c)
    return "".join(s)

SHAPES = (35, 39)
LOGO = (46, 47)
lib = json.load(open(os.path.join(A, "POLE2.LIB.json")))["sprites"]
lines = ["-- generated by tools/convert_assets.py from the sprites of POLE2.LIB (c) Vadim Bashurov 1993, via",
         "-- fersatgit/Pole2 (Unlicense) and DenisSergeevitch/pole-chudes-2 (MIT code, original data (c) Bashurov).",
         "-- SP[name] = {w, h, bits, mask}: the sprite shrunk to 5/8 (640x350 EGA -> 400x219), 1 bit, 1 = ink; mask nil = opaque."]
cols_out = []
def emit_color(name, px, t): cols_out.append('SC.%s={%d,"%s"}' % (name, t, runs(px)))
def emit(name, nw, nh, bits, mask, sw, sh):
    has_mask = not all(mask)
    lines.append('SP.%s={w=%d,h=%d,b="%s"%s,sw=%d,sh=%d}' % (name, nw, nh, lit(pack(bits, nw, nh)),
                 ',m="%s"' % lit(pack(mask, nw, nh)) if has_mask else "", sw, sh))
    if PV:
        pv = Image.new("L", (nw, nh))
        pv.putdata([0 if b else (255 if mask[k] else 140) for k, b in enumerate(bits)])
        pv.resize((nw * 4, nh * 4), Image.NEAREST).save(os.path.join(PV, "%s.png" % name))
for s in lib:
    n = s["index"]
    im = Image.open(os.path.join(A, s["file"])).convert("RGB")
    idx = [RGB2I[im.getpixel((x, y))] for y in range(im.height) for x in range(im.width)]
    name = NAMES[n]
    if name in HAND:
        rows = HAND[name]
        nw, nh = len(rows[0]), len(rows)
        flat = "".join(rows)
        assert len(flat) == nw * nh, name
        emit(name, nw, nh, [c == "#" for c in flat], [c != " " for c in flat], im.width, im.height)
        if name == "prize":
            w2, h2, _, alpha = shrink(idx, im.width, im.height, TRANS[n], K)
            assert (w2, h2) == (nw, nh)
            emit_color(name, color(idx, im.width, im.height, TRANS[n], nw, nh, alpha), TRANS[n])
        elif name in HANDC:
            px = [HANDC[name].get(c, 2) for c in flat]
            if name == "snik": px = [4 if c == 1 and not 3 <= k % nw < nw - 3 else c for k, c in enumerate(px)]
            emit_color(name, px, 2)
        continue
    if n == 52:
        box = Image.new("1", im.size)
        box.putdata([i == 14 for i in idx])
        x0, y0, x1, y1 = box.getbbox()
        nw, nh, cols, alpha = shrink([idx[y * im.width + x] for y in range(y0, y1) for x in range(x0, x1)], x1 - x0, y1 - y0, TRANS[n], K)
        bits = [1 if c.get(14, 0) >= 0.3 else 0 for c in cols]
        emit(name, nw, nh, bits, bits, x1 - x0, y1 - y0)
        emit_color(name, [14 if b else 2 for b in bits], 2)
        continue
    dos = list(idx)
    if n < 4:
        for c in (15, 7): fill_specks(idx, im.width, im.height, c, 0, 8)
    nw, nh, cols, alpha = shrink(idx, im.width, im.height, TRANS[n], KX.get(n, K))
    mask = [1 if a >= 0.5 else 0 for a in alpha]
    if n in SHAPES: bits = [0] * (nw * nh)
    elif n in LOGO: bits = [1 if m and c.get(1, 0) >= 0.6 else 0 for c, m in zip(cols, mask)]
    else: bits = render(nw, nh, cols, alpha, *RULES.get(n, DEFAULT))
    if n < 4: bits = edge(bits, mask, nw, nh)
    if n in (30, 60): bits = edge(bits, mask, nw, nh)
    emit(name, nw, nh, bits, mask, im.width, im.height)
    emit_color(name, color(dos, im.width, im.height, TRANS[n], nw, nh, alpha), TRANS[n])
head, body = lines[:3], lines[3:]
chunks, cur, size = [], [], 0
for r in body:
    if size + len(r) > 30000 and cur: chunks.append(cur); cur, size = [], 0
    cur.append(r); size += len(r)
chunks.append(cur)
for k, ch in enumerate(chunks):
    with open(os.path.join(OUT, "02_spr_%s.lua" % "abcdefgh"[k]), "w") as f:
        f.write("\n".join((head if k == 0 else []) + (["SP = {}"] if k == 0 else []) + ch) + "\n")
half = next(k for k in range(len(cols_out)) if sum(map(len, cols_out[:k + 1])) > sum(map(len, cols_out)) / 2)
for k, ch in enumerate((cols_out[:half], cols_out[half:])):
    with open(os.path.join(OUT, "02_col_%s.lua" % "ab"[k]), "w") as f:
        f.write("\n".join((["-- generated by tools/convert_assets.py: SC[name] = {transparent EGA color (16: none), the colors of the sprite SP[name] as runs}", "SC = {}"] if k == 0 else []) + ch) + "\n")
ovl = json.load(open(os.path.join(A, "POLE.OVL.json")))["questions"]
qs = ['"%s|%s"' % (q["word"], q["theme"]) for q in ovl]
rows = []
for i in range(0, len(qs), 5): rows.append("  " + ",".join(qs[i:i + 5]) + ",")
for k in range(0, len(rows), 60):
    with open(os.path.join(OUT, "03_q_%s.lua" % "abcdefgh"[k // 60]), "w") as f:
        if k == 0:
            f.write("-- Questions from POLE.OVL (c) Vadim Bashurov 1993 (via pole-chudes-2/web/public/assets/POLE.OVL.json): 'WORD|THEME'.\nQ = {\n")
        else: f.write("Q2 = {\n" if k == 60 else "Q%d = {\n" % (k // 60 + 1))
        f.write("\n".join(rows[k:k + 60]) + "\n}\n")
pic = json.load(open(os.path.join(A, "POLE.PIC.json")))["players"]
with open(os.path.join(OUT, "04_top8.lua"), "w") as f:
    f.write("-- POLE.PIC (c) Bashurov: the initial table of the 8 best players.\nTOP0 = {\n")
    for p in pic: f.write('  {"%s", %d},\n' % (p["name"], p["score"]))
    f.write("}\n")
print(len(chunks), "sprite parts,", len(qs), "questions")
