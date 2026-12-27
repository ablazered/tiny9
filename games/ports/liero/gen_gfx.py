"""Converts TC sprites (data/tc/*.tga, 8-bit palette TGA) to 1-bit Lua strings for the Tiny9 console."""
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
TC = os.path.join(HERE, "data", "tc")
BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]
DENSITY_GAMMA = 0.5                                      # A gamma below 1 keeps the sprites from looking washed out, because the palette is light.
WORM_COLOR_SHIFT = 9                                    # Worm 2 uses the palette colors 30..34 shifted by 9.


def read_tga(name):
    d = open(os.path.join(TC, name), "rb").read()
    idl, cmap, typ = d[0], d[1], d[2]
    assert typ == 1 and cmap == 1 and d[16] == 8, name
    w, h = d[12] | d[13] << 8, d[14] | d[15] << 8
    off = 18 + idl
    pal = [(d[off + 3 * i + 2], d[off + 3 * i + 1], d[off + 3 * i]) for i in range(256)]
    off += 768
    rows = [list(d[off + (h - 1 - y) * w:off + (h - y) * w]) for y in range(h)]
    return w, h, pal, rows


def density(pal, idx):
    r, g, b = pal[idx]
    return round(16 * (1 - (0.299 * r + 0.587 * g + 0.114 * b) / 255) ** DENSITY_GAMMA)


def pack(bits_rows, w):
    out = bytearray()
    for r in bits_rows:
        for xb in range((w + 7) // 8):
            v = 0
            for k in range(8):
                x = xb * 8 + k
                v = (v << 1) | (r[x] if x < w else 0)
            out.append(v)
    return bytes(out)


def mono(sprite, w, pal):
    ink = [[1 if px and density(pal, px) > BAYER[y & 3][x & 3] else 0 for x, px in enumerate(r)] for y, r in enumerate(sprite)]
    msk = [[1 if px else 0 for px in r] for r in sprite]
    return pack(ink, w), pack(msk, w)


def sprites(name, sw, sh, count):
    w, h, pal, rows = read_tga(name)
    assert w == sw and h == sh * count, (name, w, h)
    return pal, [rows[i * sh:(i + 1) * sh] for i in range(count)]


def lstr(b):
    out = []
    for c in b:
        if c == 34 or c == 92:
            out.append("\\" + chr(c))
        elif 32 <= c < 127:
            out.append(chr(c))
        else:
            out.append("\\%03d" % c)
    return '"' + "".join(out) + '"'


def worm_sprites(large, pal):
    """84 sprites, index worm * 42 + dir * 21 + frame.
dir 1 is the sprite as drawn. dir 0 is the mirrored sprite with column 15 empty.
The hit rows are for the first worm."""
    ink, msk, hit = [], [], []
    for wi in range(2):
        for d in (0, 1):
            for f in range(21):
                src = large[16 + f]
                rows = []
                for y in range(16):
                    r = []
                    for x in range(16):
                        px = src[y][x]
                        if d == 1:
                            v = px
                        else:
                            v = 0 if x == 15 else src[y][14 - x]
                        if wi == 1 and 30 <= v <= 34:
                            v += WORM_COLOR_SHIFT
                        r.append(v)
                    rows.append(r)
                i, m = mono(rows, 16, pal)
                ink.append(i)
                msk.append(m)
                if wi == 0:
                    hit.append([sum(1 << (15 - x) for x in range(16) if 30 <= rows[y][x] <= 38) for y in range(16)])
    return b"".join(ink), b"".join(msk), hit


def cone_sprites(large, pal):
    ink, msk = [], []
    for d in (0, 1):
        for f in range(7):
            src = large[9 + f]
            rows = [[src[y][x] if d == 1 else (0 if x == 15 else src[y][14 - x]) for x in range(16)] for y in range(16)]
            i, m = mono(rows, 16, pal)
            ink.append(i)
            msk.append(m)
    return b"".join(ink), b"".join(msk)


def font(pal_unused=None):
    """font.tga holds 250 characters of 7x8 pixels. Pixel value 50 is ink.
The width of a character is the x of the first pixel in its last row that is neither 0 nor 50."""
    w, h, pal, rows = read_tga("font.tga")
    assert w == 7 and h == 2000
    glyphs, widths = bytearray(), bytearray()
    for c in range(250):
        wd = 0
        bits = []
        for y in range(8):
            row = rows[c * 8 + y]
            r = [0] * 7
            for x in range(7):
                p = row[x]
                if p == 0:
                    continue
                if p == 50:
                    r[x] = 1
                else:
                    wd = x
                    break
            bits.append(r)
        glyphs += pack(bits, 7)
        widths.append(wd)
    return bytes(glyphs), bytes(widths)


def small_text():
    w, h, pal, rows = read_tga("text.tga")
    assert w == 4 and h == 104
    out = bytearray()
    for c in range(26):
        out += pack([[1 if p else 0 for p in rows[c * 4 + y]] for y in range(4)], 4)
    return bytes(out)


def stone_rows(sprite, mat, want):
    return [sum(1 << (15 - x) for x in range(16) if sprite[y][x] and mat[sprite[y][x]] in want) for y in range(16)]


def emit(materials, stone_tab, nonworm_idx):
    pal, large = sprites("large.tga", 16, 16, 110)
    _, small = sprites("small.tga", 7, 7, 130)
    li, lm = zip(*[mono(s, 16, pal) for s in large])
    si, sm = zip(*[mono(s, 7, pal) for s in small])
    wi, wm, hit = worm_sprites(large, pal)
    ci, cm = cone_sprites(large, pal)
    fg, fw = font()
    stones = sorted({3, 4, 5, 6, 7, 8} | {i for r in stone_tab for i in r})
    out = ["-- GENERATED by gen_gfx.py from data/tc/*.tga (OpenLiero TC, data WTFPL). Do not edit.",
           "TCD.G = {",
           " LI=%s," % lstr(b"".join(li)), " LM=%s," % lstr(b"".join(lm)),
           " SI=%s," % lstr(b"".join(si)), " SM=%s," % lstr(b"".join(sm)),
           " WI=%s," % lstr(wi), " WM=%s," % lstr(wm),
           " CI=%s," % lstr(ci), " CM=%s," % lstr(cm),
           " FONT=%s," % lstr(fg), " FONTW=%s," % lstr(fw),
           " TEXT4=%s," % lstr(small_text()),
           " HIT={%s}," % ",".join("{%s}" % ",".join(map(str, h)) for h in hit),
           " STONE={%s}," % ",".join("[%d]={%s}" % (i, ",".join(map(str, stone_rows(large[i], materials, (4,))))) for i in stones),
           "}"]
    return "\n".join(out) + "\n"
