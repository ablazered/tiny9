"""PNG writer (standard library only). Packed 1-bit frames: MSB first, ink = 1.

png.py FRAME.bin OUT.png [SCALE] [WxH]   one frame (SCALE defaults to 3, WxH to 400x240)
png.py --sheet OUT.png COLUMNS SCALE FRAME.bin...   several 400x240 frames, 4 px gray gaps"""
import struct
import sys
import zlib

GRAY, RGBA = 0, 6
CHANNELS = {GRAY: 1, RGBA: 4}


def _chunk(tag: bytes, data: bytes) -> bytes:
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data))


def encode(w: int, h: int, rows, color: int = GRAY, level: int = 9) -> bytes:
    rows = list(rows)
    assert len(rows) == h and all(len(r) == w * CHANNELS[color] for r in rows), "png.encode: row sizes do not match w, h, color"
    raw = b"".join(b"\0" + bytes(r) for r in rows)
    return (b"\x89PNG\r\n\x1a\n" + _chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, color, 0, 0, 0))
            + _chunk(b"IDAT", zlib.compress(raw, level)) + _chunk(b"IEND", b""))


def write_png(path, rows, scale: int = 1) -> None:
    out = []
    for r in rows:
        line = b"".join(bytes([0 if v else 255]) * scale for v in r)
        out += [line] * scale
    with open(path, "wb") as f:
        f.write(encode(len(rows[0]) * scale, len(out), out))


def _lut(k: int):
    return [b"".join(bytes([0 if b >> (7 - i) & 1 else 255]) * k for i in range(8)) for b in range(256)]


def frame_rows(frame: bytes, w: int, h: int, k: int = 1):
    stride = (w + 7) // 8
    if len(frame) != stride * h:
        raise SystemExit(f"png: frame of {len(frame)} bytes, {w}x{h} needs {stride * h}")
    lut = _lut(k)
    rows = []
    for y in range(h):
        row = b"".join(lut[b] for b in frame[y * stride:(y + 1) * stride])[:w * k]
        rows += [row] * k
    return rows


def write_frame(path, frame: bytes, w: int = 400, h: int = 240, k: int = 3) -> None:
    with open(path, "wb") as f:
        f.write(encode(w * k, h * k, frame_rows(frame, w, h, k)))


def sheet(frames, cols: int, k: int, w: int = 400, h: int = 240, gap: int = 4):
    nrows = (len(frames) + cols - 1) // cols
    cw, ch = w * k + gap, h * k + gap
    width, height = cols * cw + gap, nrows * ch + gap
    pix = [bytearray(b"\x90" * width) for _ in range(height)]
    for n, fr in enumerate(frames):
        ox, oy = gap + (n % cols) * cw, gap + (n // cols) * ch
        for y, row in enumerate(frame_rows(fr, w, h, k)):
            pix[oy + y][ox:ox + w * k] = row
    return encode(width, height, pix)


def main(argv) -> None:
    if len(argv) > 1 and argv[1] == "--sheet":
        out, cols, k = argv[2], int(argv[3]), int(argv[4])
        data = sheet([open(p, "rb").read() for p in argv[5:]], cols, k)
        open(out, "wb").write(data)
        print(f"wrote {out}")
        return
    if len(argv) < 3:
        raise SystemExit(__doc__)
    k = int(argv[3]) if len(argv) > 3 else 3
    w, h = (int(v) for v in argv[4].lower().split("x")) if len(argv) > 4 else (400, 240)
    write_frame(argv[2], open(argv[1], "rb").read(), w, h, k)
    print(f"wrote {argv[2]} ({w * k}x{h * k})")


if __name__ == "__main__":
    main(sys.argv)
