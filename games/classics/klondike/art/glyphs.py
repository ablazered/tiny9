"""Klondike card glyphs ('#' is ink). Run to get glyphs-3x.png, cover.png, cover-8x.png and the encoded strings for main.lua.
Encoding: each glyph is its width, then its rows as base-32 digits starting at '0'. Each digit holds 5 bits, and the first digit holds the high bits.
The character '|' separates the glyphs."""
from PIL import Image

RANKS = [".#./#.#/###/#.#/#.#", "##./..#/.#./#../###", "##./..#/.#./..#/##.", "#.#/#.#/###/..#/..#", "###/#../##./..#/##.",
         ".##/#../###/#.#/###", "###/..#/.#./.#./.#.", "###/#.#/###/#.#/###", "###/#.#/###/..#/##.", "#.###/#.#.#/#.#.#/#.#.#/#.###",
         "..#/..#/..#/#.#/.#.", ".#./#.#/#.#/##./.##", "#.#/#.#/##./#.#/#.#", "###/#.#/#.#/#.#/###", ".#./##./.#./.#./###", "./#/./#/."]
SUITS5 = ["..#../.###./#####/..#../.###.", ".#.#./#.#.#/#...#/.#.#./..#..", "..#../##.##/##.##/..#../.###.", "..#../.#.#./#...#/.#.#./..#.."]
SUITS9 = ["....#..../...###.../..#####../.#######./#########/#########/.##.#.##./....#..../..#####..",
          ".##...##./#..#.#..#/#...#...#/#.......#/.#.....#./..#...#../...#.#.../....#..../.........",
          "...###.../..#####../..#####../##.###.##/#########/#########/##..#..##/....#..../..#####..",
          "....#..../...#.#.../..#...#../.#.....#./#.......#/.#.....#./..#...#../...#.#.../....#...."]


def enc(g):
    rows = g.split("/")
    w = len(rows[0])
    n = (w + 4) // 5
    out = str(w)
    for r in rows:
        v = int(r.replace("#", "1").replace(".", "0"), 2)
        out += "".join(chr(48 + (v >> (5 * (n - 1 - i))) % 32) for i in range(n))
    return out


def img(s, sc=1):
    rows = s.split("/")
    im = Image.new("1", (len(rows[0]) * sc, len(rows) * sc), 1)
    for y, r in enumerate(rows):
        for x, c in enumerate(r):
            if c == "#":
                im.paste(0, (x * sc, y * sc, x * sc + sc, y * sc + sc))
    return im


def card(rank, suit, w, h, big):
    im = Image.new("1", (w, h), 1)
    im.paste(0, (0, 0, w, h))
    im.paste(1, (1, 1, w - 1, h - 1))
    k = 2 if big else 1
    rk, su = img(RANKS[rank], k), img((SUITS9 if big else SUITS5)[suit])
    im.paste(rk, (1 + k, 1 + k))
    im.paste(su, (w - 1 - k - su.width, 1 + k))
    if big:
        p = img(SUITS9[suit], 2)
        im.paste(p, ((w - p.width) // 2, (h + 14) // 2 - 9))
    return im


def cover():
    im = Image.new("1", (16, 16), 1)
    im.paste(0, (0, 0, 10, 14))
    for y in range(1, 13):
        for x in range(1, 9):
            im.putpixel((x, y), (x + y) % 2)
    im.paste(0, (5, 2, 16, 16))
    im.paste(1, (6, 3, 15, 15))
    im.paste(img(RANKS[0]), (7, 4))
    im.paste(img(SUITS5[0]), (9, 9))
    for p in ((0, 0), (9, 0), (0, 13), (5, 2), (15, 2), (5, 15), (15, 15)):
        im.putpixel(p, 1)
    return im


if __name__ == "__main__":
    cover().save("cover.png")
    cover().convert("L").resize((128, 128), Image.NEAREST).save("cover-8x.png")
    sheet = Image.new("1", (420, 160), 1)
    for i in range(13):
        sheet.paste(card(i, i % 4, 16, 12, False), (2 + i * 18, 2))
        sheet.paste(card(i, i % 4, 52, 66, True), (2 + (i % 7) * 58, 20 + (i // 7) * 70))
    sheet.convert("L").resize((1260, 480), Image.NEAREST).save("glyphs-3x.png")
    for name, gs in (("RANKS", RANKS), ("SUITS5", SUITS5), ("SUITS9", SUITS9)):
        print('%s = "%s"' % (name, "|".join(enc(g) for g in gs)))
