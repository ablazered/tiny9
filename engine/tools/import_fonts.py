#!/usr/bin/env python3
"""Convert the three source fonts to tools/font_<W>x<H>.txt. Needs PIL.

  python3 tools/import_fonts.py [DOWNLOADS]     DOWNLOADS defaults to build/font-downloads
Sources (see third_party/fonts/README.md): X11 misc-fixed 6x10 BDF, Terminus 4.49.1 ter-u12n.bdf,
int10h BmPlus_IBM_VGA_8x16.otb. For the output format, see the docstring of tools/mkfont.py.
Code points missing from a source are listed on stderr."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "fonts"))
from fontlib import load_bdf, load_ttf  # noqa: E402

HERE = Path(__file__).resolve().parent
WANT = (list(range(0x20, 0x7F)) + list(range(0x410, 0x450)) + [0x401, 0x451]
        + [0xA0, 0xB0, 0xB7, 0xAB, 0xBB, 0xD7, 0xB1, 0x2116, 0x2014, 0x2013, 0x2026, 0x2022,
           0x2018, 0x2019, 0x201C, 0x201D, 0x2264, 0x2265, 0x2260,
           0x2665, 0x2666, 0x2660, 0x2663, 0x266A, 0x2605, 0x25A0, 0x25A1, 0x25CF, 0x25CB,
           0x2588, 0x2584, 0x2580, 0x258C, 0x2590, 0x2591, 0x2592, 0x2593,
           0x25B2, 0x25BC, 0x25C4, 0x25BA, 0x2190, 0x2191, 0x2192, 0x2193]
        + [0x2500, 0x2502, 0x250C, 0x2510, 0x2514, 0x2518, 0x251C, 0x2524, 0x252C, 0x2534, 0x253C,
           0x2550, 0x2551, 0x2554, 0x2557, 0x255A, 0x255D])

WANT += (list(range(0xA1, 0x100)) + list(range(0x100, 0x180)) + [0x218, 0x219, 0x21A, 0x21B]
         + [0x490, 0x491, 0x404, 0x454, 0x406, 0x456, 0x407, 0x457, 0x40E, 0x45E,
            0x402, 0x452, 0x408, 0x458, 0x409, 0x459, 0x40A, 0x45A, 0x40B, 0x45B, 0x40F, 0x45F,
            0x403, 0x453, 0x40C, 0x45C, 0x405, 0x455,
            0x4D8, 0x4D9, 0x492, 0x493, 0x49A, 0x49B, 0x4A2, 0x4A3, 0x4E8, 0x4E9, 0x4B0, 0x4B1, 0x4AE, 0x4AF, 0x4BA, 0x4BB]
         + [c for c in range(0x391, 0x3AA) if c != 0x3A2] + list(range(0x3B1, 0x3CA)) + [0x3AA, 0x3AB, 0x386, 0x388, 0x389, 0x38A, 0x38C, 0x38E, 0x38F,
                                                                  0x3AC, 0x3AD, 0x3AE, 0x3AF, 0x3CC, 0x3CD, 0x3CE, 0x3CA, 0x3CB, 0x390, 0x3B0]
         + [0x201A, 0x201B, 0x201E, 0x2020, 0x2021, 0x2030, 0x2039, 0x203A, 0x20AC, 0x20B4, 0x20B8, 0x20BA, 0x20BD, 0x2122])
WANT = list(dict.fromkeys(WANT))


def cell_rows(g, w, h):
    """Return a glyph as h row integers. Bit (w-1) is the leftmost pixel."""
    out = [0] * h
    for i, r in enumerate(g.rows):
        y = g.y + i
        if not 0 <= y < h:
            if r:
                raise ValueError(f"ink outside the cell (row {y})")
            continue
        for c in range(g.w):
            if (r >> (g.w - 1 - c)) & 1:
                x = g.x + c
                if not 0 <= x < w:
                    raise ValueError(f"ink outside the cell (col {x})")
                out[y] |= 1 << (w - 1 - x)
    return out


def write(path, notice, w, h, font):
    lines = [f"// {line}" for line in notice] + [f"font {w} {h}"]
    lost = []
    for cp in WANT:
        g = font.glyphs.get(cp)
        if g is None:
            lost.append(cp)
            continue
        rows = cell_rows(g, w, h)
        ink = [i for i, r in enumerate(rows) if r]
        if not ink and cp not in (0x20, 0xA0):
            lost.append(cp)
            continue
        top, bot = (ink[0], ink[-1]) if ink else (0, -1)
        lines.append(f"@ U+{cp:04X} {top} {chr(cp) if cp > 0x20 else ''}".rstrip())
        lines += ["".join("#" if (r >> (w - 1 - c)) & 1 else "." for c in range(w)) for r in rows[top:bot + 1]]
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"{path.name}: {len(WANT) - len(lost)} glyphs; missing: " + " ".join(f"U+{c:04X}" for c in lost), file=sys.stderr)


def main():
    d = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("build/font-downloads")
    otb = d / "x/int10h/otb - Bm (linux bitmap)/BmPlus_IBM_VGA_8x16.otb"
    write(HERE / "font_6x10.txt", ["X11 misc-fixed 6x10 (ucs-fonts 6x10.bdf 1.35): public domain.",
                                   "Converted by tools/import_fonts.py, glyphs unchanged."], 6, 10, load_bdf(d / "6x10.bdf"))
    write(HERE / "font_6x12.txt", ["Terminus Font 4.49.1, ter-u12n.bdf. Copyright (C) 2020 Dimitar Toshkov Zhekov, with Reserved Font Name \"Terminus Font\".",
                                   "SIL Open Font License 1.1 (third_party/fonts/OFL-Terminus.txt). Converted by tools/import_fonts.py, glyphs unchanged.",
                                   "Our modified version is named \"Tiny Terminal 6x12\"."], 6, 12,
          load_bdf(d / "x/terminus-font-4.49.1/ter-u12n.bdf"))
    write(HERE / "font_8x16.txt", ["IBM VGA 8x16 (BmPlus_IBM_VGA_8x16.otb) from The Ultimate Oldschool PC Font Pack 2.2, (c) 2016-2020 VileR,",
                                   "https://int10h.org/oldschool-pc-fonts/ , license CC BY-SA 4.0 (third_party/fonts/CC-BY-SA-4.0-int10h.txt).",
                                   "Converted by tools/import_fonts.py (rasterized from the bitmap strike), glyphs unchanged. This file is under CC BY-SA 4.0."],
          8, 16, load_ttf(otb, 16))


if __name__ == "__main__":
    main()
