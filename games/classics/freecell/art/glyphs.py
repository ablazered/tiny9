"""Writes glyphs.lua, glyphs-4x.png and ../icon.png.
Ranks 18, 16 and 12 rows tall are Roboto Condensed Bold (SIL OFL 1.1, licenses/OFL-RobotoCondensed.txt).
Glyph: a width character (code 48 + width), then each row as base-32 digits from '0', first digit the high bits."""
import math
import os
from PIL import Image, ImageDraw, ImageFont
FONT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "RobotoCondensed.ttf")
NAMES = "A 2 3 4 5 6 7 8 9 10 J Q K".split()
R7 = [".###./##.##/##.##/#####/##.##/##.##/##.##", ".###./##.##/...##/..##./.##../##.../#####", "####./...##/...##/.###./...##/...##/####.",
      "...##./..###./.####./##.##./######/...##./...##.", "#####/##.../####./...##/...##/##.##/.###.", ".###./##.../####./##.##/##.##/##.##/.###.",
      "#####/...##/..##./..##./.##../.##../.##..", ".###./##.##/##.##/.###./##.##/##.##/.###.", ".###./##.##/##.##/##.##/.####/...##/.###.",
      "##.####/##.#..#/##.#..#/##.#..#/##.#..#/##.#..#/##.####", "...##/...##/...##/...##/...##/##.##/.###.", ".###../##.##./##.##./##.##./##.##./##.##./.#####",
      "##..##/##.##./####../###.../####../##.##./##..##"]
R5 = [".#./#.#/###/#.#/#.#", "##./..#/.#./#../###", "##./..#/.#./..#/##.", "#.#/#.#/###/..#/..#", "###/#../##./..#/##.",
      ".##/#../###/#.#/###", "###/..#/.#./.#./.#.", "###/#.#/###/#.#/###", "###/#.#/###/..#/##.", "#.###/#.#.#/#.#.#/#.#.#/#.###",
      "..#/..#/..#/#.#/.#.", ".#./#.#/#.#/##./.##", "#.#/#.#/##./#.#/#.#"]
S5 = ["..#../.###./#####/..#../.###.", ".#.#./#.#.#/#...#/.#.#./..#..", "..#../##.##/##.##/..#../.###.", "..#../.#.#./#...#/.#.#./..#.."]
S7 = ["...#.../..###../.#####./#######/#######/...#.../..###..", ".##.##./#..#..#/#.....#/#.....#/.#...#./..#.#../...#...",
      "..###../..###../##.#.##/#######/##.#.##/...#.../..###..", "...#.../..#.#../.#...#./#.....#/.#...#./..#.#../...#..."]


def bits(s):
    rows = s.split("/")
    im = Image.new("1", (len(rows[0]), len(rows)), 0)
    for y, r in enumerate(rows):
        for x, c in enumerate(r):
            im.putpixel((x, y), c == "#")
    return im


def rank(name, cap):
    s = cap
    while True:
        f = ImageFont.truetype(FONT, s)
        f.set_variation_by_axes([700])
        b = f.getbbox("H")
        if b[3] - b[1] >= cap:
            break
        s += 1

    def one(ch):
        b = f.getbbox(ch)
        im = Image.new("1", (b[2] - b[0] + 4, cap + 6), 0)
        d = ImageDraw.Draw(im)
        d.fontmode = "1"
        d.text((2 - b[0], 2 - f.getbbox("H")[1]), ch, font=f, fill=1)
        bb = im.getbbox()
        return im.crop((bb[0], 2, bb[2], 2 + cap))
    if name == "Q":
        o = one("O")
        im = Image.new("1", (o.width + 1, cap), 0)
        im.paste(o, (0, 0))
        d = ImageDraw.Draw(im)
        n = 2 if cap < 16 else 3
        for i in range(n):
            d.line((o.width // 2 + i - 1, cap - 2 - cap // 4, o.width - n + 1 + i, cap - 1), fill=1)
        return im
    if name != "10":
        return one(name)
    a, o = one("1"), one("0")
    g = 2 if cap > 11 else 1
    im = Image.new("1", (a.width + o.width + g, cap), 0)
    im.paste(a, (0, 0))
    im.paste(o, (a.width + g, 0))
    return im


def shape(s, n):
    """Suit s: 0 spades, 1 hearts, 2 clubs, 3 diamonds."""
    k = 16
    N = n * k
    im = Image.new("L", (N, N), 0)
    d = ImageDraw.Draw(im)

    def P(*p):
        d.polygon([(x * N, y * N) for x, y in p], fill=255)

    def C(x, y, r):
        d.ellipse(((x - r) * N, (y - r) * N, (x + r) * N, (y + r) * N), fill=255)

    def stem():
        P((.5, .5), (.56, .8), (.72, 1), (.28, 1), (.44, .8))
    if s == 3:
        P((.5, 0), (.93, .5), (.5, 1), (.07, .5))
    elif s == 1:
        C(.265, .285, .265)
        C(.735, .285, .265)
        P((.035, .42), (.5, .25), (.965, .42), (.5, 1))
    elif s == 0:
        C(.265, .58, .255)
        C(.735, .58, .255)
        P((.03, .48), (.5, 0), (.97, .48), (.5, .74))
        stem()
    else:
        C(.5, .245, .24)
        C(.245, .6, .24)
        C(.755, .6, .24)
        P((.4, .4), (.6, .4), (.64, .6), (.36, .6))
        stem()
    out = Image.new("1", (n, n), 0)
    sm = im.resize((n, n), Image.BOX)
    for y in range(n):
        for x in range(n):
            out.putpixel((x, y), sm.getpixel((min(x, n - 1 - x), y)) > 120)
    return out


def suit(s, n):
    im = shape(s, n)
    if s % 2 == 0:
        return im
    t = 3 if n > 20 else 2.3 if n > 12 else 1.5 if n > 10 else 1
    out = im.copy()
    R = int(t) + 1
    for y in range(n):
        for x in range(n):
            if im.getpixel((x, y)):
                near = min((math.hypot(i, j) for i in range(-R, R + 1) for j in range(-R, R + 1)
                            if not (0 <= x + i < n and 0 <= y + j < n and im.getpixel((x + i, y + j)))), default=9)
                out.putpixel((x, y), near <= t)
    return out


def face(kind):
    im = Image.new("1", (31, 31), 0)
    d = ImageDraw.Draw(im)
    L = lambda *p: d.line(p, fill=1)
    W = lambda *p: d.line(p, fill=0)
    if kind == "K":
        d.polygon([(3, 1), (9, 5), (15, 0), (21, 5), (27, 1), (25, 10), (5, 10)], fill=1)
        for x in (8, 15, 22):
            d.rectangle((x - 1, 6, x + 1, 7), fill=0)
        W(6, 9, 24, 9)
        d.rectangle((5, 11, 25, 24), fill=1)
        d.rectangle((8, 11, 22, 24), fill=0)
        W(5, 14, 5, 14); W(25, 14, 25, 14)
        for y in (13, 16, 19, 22):
            W(6, y, 6, y); W(24, y, 24, y)
        L(10, 13, 13, 13); L(17, 13, 20, 13)
        d.rectangle((10, 15, 13, 16), outline=1); d.rectangle((17, 15, 20, 16), outline=1)
        W(11, 15, 11, 15); W(18, 15, 18, 15); W(10, 16, 11, 16); W(17, 16, 18, 16)
        L(16, 15, 17, 18); L(15, 19, 17, 19)
        d.polygon([(8, 21), (15, 20), (22, 21), (24, 23), (21, 27), (15, 30), (9, 27), (6, 23)], fill=1)
        W(13, 23, 17, 23)
        W(10, 25, 10, 27); W(20, 25, 20, 27); W(15, 26, 15, 28)
    elif kind == "Q":
        d.polygon([(6, 2), (10, 5), (15, 0), (20, 5), (24, 2), (22, 8), (8, 8)], fill=1)
        for x in (10, 15, 20):
            W(x, 6, x, 6)
        d.ellipse((3, 7, 27, 27), fill=1)
        d.rectangle((3, 17, 8, 30), fill=1); d.rectangle((22, 17, 27, 30), fill=1)
        d.ellipse((8, 9, 22, 26), fill=0)
        for y in (13, 17, 21, 25):
            W(5, y, 5, y + 1); W(25, y, 25, y + 1)
        L(11, 14, 13, 14); L(18, 14, 20, 14)
        L(11, 16, 14, 16); L(17, 16, 20, 16); d.rectangle((12, 17, 13, 17), fill=1); d.rectangle((19, 17, 20, 17), fill=1)
        L(16, 18, 17, 20); L(15, 20, 17, 20)
        L(14, 23, 17, 23); L(15, 24, 16, 24)
        d.polygon([(12, 26), (19, 26), (21, 30), (10, 30)], fill=0); L(12, 26, 9, 30); L(19, 26, 22, 30)
        for x in (12, 14, 16, 18):
            L(x, 29, x, 29)
    else:
        d.polygon([(4, 9), (6, 3), (15, 1), (24, 4), (26, 9)], fill=1)
        W(6, 7, 24, 7)
        L(25, 4, 29, 0); L(24, 3, 28, 0); L(26, 4, 30, 2)
        d.rectangle((5, 9, 25, 22), fill=1)
        d.ellipse((4, 18, 9, 24), fill=1); d.ellipse((21, 18, 26, 24), fill=1)
        d.rectangle((9, 9, 21, 20), fill=0); d.ellipse((9, 13, 21, 26), fill=0)
        W(7, 12, 7, 13); W(7, 16, 7, 17); W(7, 20, 7, 21); W(23, 12, 23, 13); W(23, 16, 23, 17); W(23, 20, 23, 21)
        L(11, 13, 13, 12); L(17, 12, 20, 13)
        L(11, 15, 14, 15); L(17, 15, 20, 15); d.rectangle((12, 16, 13, 16), fill=1); d.rectangle((19, 16, 20, 16), fill=1)
        L(16, 16, 17, 19); L(15, 19, 17, 19)
        L(13, 22, 17, 22); L(18, 21, 18, 21)
        L(9, 22, 13, 26); L(21, 22, 17, 26); L(13, 26, 17, 26)
        d.polygon([(4, 30), (9, 26), (15, 29), (21, 26), (26, 30)], fill=1)
    return im


def enc(im):
    n = (im.width + 4) // 5
    out = chr(48 + im.width)
    for y in range(im.height):
        v = 0
        for x in range(im.width):
            v = v * 2 + (1 if im.getpixel((x, y)) else 0)
        out += "".join(chr(48 + (v >> (5 * (n - 1 - i))) % 32) for i in range(n))
    return out


SETS = {"R18": [rank(n, 18) for n in NAMES], "R16": [rank(n, 16) for n in NAMES], "R12": [rank(n, 12) for n in NAMES],
        "R7": [bits(s) for s in R7], "R5": [bits(s) for s in R5],
        "S27": [suit(s, 27) for s in range(4)], "S17": [suit(s, 17) for s in range(4)], "S15": [suit(s, 15) for s in range(4)],
        "S11": [suit(s, 11) for s in range(4)], "S7": [bits(s) for s in S7], "S5": [bits(s) for s in S5],
        "FACE": [face(k) for k in "JQK"]}

if __name__ == "__main__":
    with open("glyphs.lua", "w") as f:
        for k, v in SETS.items():
            f.write('G_%s = [==[%s]==]\n' % (k, "|".join(enc(g) for g in v)))
    W = Image.new("1", (330, 260), 1)
    y = 4
    for k, v in SETS.items():
        x = 4
        for g in v:
            W.paste(0, (x, y), g)
            x += g.width + 4
        y += v[0].height + 4
    W.resize((W.width * 4, W.height * 4), 0).save("glyphs-4x.png")
    ic = Image.new("1", (16, 16), 1)
    d = ImageDraw.Draw(ic)
    d.rectangle((0, 0, 9, 13), outline=0, fill=1)
    ic.paste(0, (2, 2), bits(S5[1]))
    d.rectangle((5, 2, 15, 15), outline=0, fill=1)
    ic.paste(0, (7, 5), bits(S7[0]))
    ic.save("../icon.png")
    print({k: max(g.width for g in v) for k, v in SETS.items()})
