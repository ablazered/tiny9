"""PNG reader. read_png returns (w, h, rows), where rows[y][x] is 0 (clear), 1 (white) or 7 (black).
Alpha below 50% is clear. keep_white=False also makes white clear."""
import struct
import zlib


class PngError(Exception):
    pass


def _unfilter(raw, w, h, bpp, stride):
    out, prev, pos = [], bytearray(stride), 0
    for _ in range(h):
        ft = raw[pos]
        line = bytearray(raw[pos + 1:pos + 1 + stride])
        pos += 1 + stride
        if ft == 1:
            for i in range(bpp, stride):
                line[i] = (line[i] + line[i - bpp]) & 255
        elif ft == 2:
            for i in range(stride):
                line[i] = (line[i] + prev[i]) & 255
        elif ft == 3:
            for i in range(stride):
                a = line[i - bpp] if i >= bpp else 0
                line[i] = (line[i] + ((a + prev[i]) >> 1)) & 255
        elif ft == 4:
            for i in range(stride):
                a = line[i - bpp] if i >= bpp else 0
                b = prev[i]
                c = prev[i - bpp] if i >= bpp else 0
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pr = a if pa <= pb and pa <= pc else b if pb <= pc else c
                line[i] = (line[i] + pr) & 255
        elif ft != 0:
            raise PngError("bad filter %d" % ft)
        out.append(line)
        prev = line
    return out


def read_png(data, keep_white=True):
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise PngError("not a PNG")
    pos, idat, plte, trns, hdr = 8, [], None, None, None
    while pos + 8 <= len(data):
        n, typ = struct.unpack(">I4s", data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + n]
        pos += 12 + n
        if typ == b"IHDR":
            hdr = struct.unpack(">IIBBBBB", body)
        elif typ == b"PLTE":
            plte = body
        elif typ == b"tRNS":
            trns = body
        elif typ == b"IDAT":
            idat.append(body)
        elif typ == b"IEND":
            break
    w, h, depth, ctype, _, _, interlace = hdr
    if interlace:
        raise PngError("interlaced PNG")
    chans = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[ctype]
    bits = depth * chans
    stride = (w * bits + 7) // 8
    bpp = max(1, bits // 8)
    lines = _unfilter(zlib.decompress(b"".join(idat)), w, h, bpp, stride)
    rows = []
    for line in lines:
        row = []
        for x in range(w):
            if depth == 8:
                px = line[x * chans:(x + 1) * chans]
            elif depth == 16:
                px = bytes(line[(x * chans + i) * 2] for i in range(chans))
            else:
                per = 8 // depth
                v = (line[x // per] >> (8 - depth * (x % per + 1))) & ((1 << depth) - 1)
                px = bytes([v if ctype == 3 else v * 255 // ((1 << depth) - 1)])
            a = 255
            if ctype == 3:
                i = px[0]
                r, g, b = plte[i * 3:i * 3 + 3]
                if trns and i < len(trns):
                    a = trns[i]
            elif ctype == 0:
                r = g = b = px[0]
                if trns and len(trns) >= 2 and r == (trns[1] if depth <= 8 else trns[0]):
                    a = 0
            elif ctype == 4:
                r = g = b = px[0]
                a = px[1]
            elif ctype == 2:
                r, g, b = px
                if trns and len(trns) >= 6 and (r, g, b) == (trns[1], trns[3], trns[5]):
                    a = 0
            else:
                r, g, b, a = px
            lum = 0.299 * r + 0.587 * g + 0.114 * b
            if a < 128:
                row.append(0)
            elif lum < 128:
                row.append(7)
            else:
                row.append(1 if keep_white else 0)
        rows.append(row)
    return w, h, rows
