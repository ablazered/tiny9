#!/usr/bin/env python3
"""Convert a P5 (gray) or P4 (1-bit, 1 = black) image from runner --dump to PNG.

Usage: pnm2png.py IN.pgm|IN.pbm OUT.png [SCALE]
SCALE is the enlargement factor (default 3)."""
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[3] / "engine" / "tools"))
import png  # noqa: E402


def read_pnm(path):
    data = open(path, "rb").read()
    parts, pos = [], 0
    while len(parts) < (4 if data[:2] == b"P5" else 3):
        while data[pos:pos + 1].isspace():
            pos += 1
        end = pos
        while not data[end:end + 1].isspace():
            end += 1
        parts.append(data[pos:end])
        pos = end
    pos += 1
    kind, w, h = parts[0], int(parts[1]), int(parts[2])
    if kind == b"P5":
        mx = int(parts[3])
        rows = [[255 - data[pos + y * w + x] * 255 // mx if False else data[pos + y * w + x] * 255 // mx for x in range(w)] for y in range(h)]
    else:
        stride = (w + 7) // 8
        rows = [[0 if data[pos + y * stride + x // 8] >> (7 - x % 8) & 1 else 255 for x in range(w)] for y in range(h)]
    return w, h, rows


def write_png(path, w, h, rows, scale):
    scaled = [bytes(v for v in row for _ in range(scale)) for row in rows for _ in range(scale)]
    open(path, "wb").write(png.encode(w * scale, h * scale, scaled))


if __name__ == "__main__":
    w, h, rows = read_pnm(sys.argv[1])
    write_png(sys.argv[2], w, h, rows, int(sys.argv[3]) if len(sys.argv) > 3 else 3)
