"""Turns a Playdate game's assets into what the layer in emulators/playdate/lib loads."""
import base64
import math
import re
import struct
import wave
import io
from pathlib import Path

from pd_png import read_png, PngError

SHEET_W, SHEET_MAX_PIXELS, MAX_SHEETS = 1024, 1 << 20, 2


class AssetError(Exception):
    pass


def lua_str(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'


def pack_planes(rows, w, h):
    stride = (w + 7) // 8
    ink, mask = bytearray(stride * h), bytearray(stride * h)
    for y, row in enumerate(rows):
        for x, v in enumerate(row):
            if v:
                mask[y * stride + (x >> 3)] |= 0x80 >> (x & 7)
                if v == 7:
                    ink[y * stride + (x >> 3)] |= 0x80 >> (x & 7)
    return bytes(ink) + bytes(mask)


class Atlas:

    def __init__(self):
        self.items = []

    def add(self, key, w, h, rows):
        if w > SHEET_W or h > 1024:
            raise AssetError("picture %s is %dx%d, larger than a sheet" % (key, w, h))
        self.items.append((key, w, h, rows))

    def build(self):
        items = sorted(self.items, key=lambda i: (-i[2], -i[1]))
        sheets, place = [], {}
        cur = None
        for key, w, h, rows in items:
            for _ in range(2):
                if cur is None:
                    cur = {"shelves": [], "y": 0, "px": [], "pix": 0}
                    sheets.append(cur)
                spot = None
                for sf in cur["shelves"]:
                    if sf["h"] >= h and sf["x"] + w <= SHEET_W:
                        spot = (sf["x"], sf["y"]); sf["x"] += w; break
                if spot is None and cur["y"] + h <= 1024:
                    cur["shelves"].append({"x": w, "y": cur["y"], "h": h})
                    spot = (0, cur["y"]); cur["y"] += h
                if spot is not None:
                    place[key] = (len(sheets) - 1, spot[0], spot[1]); cur["px"].append((spot, w, h, rows)); break
                cur = None
            else:
                raise AssetError("picture %s does not fit" % key)
        if len(sheets) > MAX_SHEETS:
            raise AssetError("pictures need %d sheets, the engine has room for %d" % (len(sheets), MAX_SHEETS))
        out = []
        for sh in sheets:
            h = max(1, sh["y"])
            grid = [[0] * SHEET_W for _ in range(h)]
            for (x, y), w, ph, rows in sh["px"]:
                for r in range(ph):
                    grid[y + r][x:x + w] = rows[r]
            out.append((SHEET_W, h, pack_planes(grid, SHEET_W, h)))
        return out, place


def parse_fnt(text):
    props, glyphs, kern = {}, [], {}
    for line in text.split("\n"):
        line = line.rstrip("\r")
        if not line or line.startswith("--"):
            continue
        if "=" in line and "\t" not in line.split("=")[0] and re.match(r"^[a-z]+=", line):
            k, v = line.split("=", 1); props[k] = v; continue
        parts = line.split(None, 1) if line[0] != " " else line.split()
        if len(parts) < 2:
            continue
        name, val = parts[0], parts[1].strip()
        if name == "space":
            glyphs.append((32, int(val)))
        elif re.match(r"^U\+[0-9A-Fa-f]+$", name):
            glyphs.append((int(name[2:], 16), int(val)))
        elif len(name) == 1:
            glyphs.append((ord(name), int(val)))
        elif len(name) == 2:
            kern[(ord(name[0]), ord(name[1]))] = int(val)
    return props, glyphs, kern


def font_record(path, rel, png_rows, png_w, cw, ch, atlas_key, atlas, props, glyphs, kern):
    atlas.add(atlas_key, png_w, len(png_rows), png_rows)
    return {"key": rel, "atlas": atlas_key, "cw": cw, "ch": ch, "cols": png_w // cw, "glyphs": glyphs, "kern": kern,
            "tracking": int(props.get("tracking", 0))}


def font_lua(rec, place):
    sh, x, y = place[rec["atlas"]]
    space = next((w for cp, w in rec["glyphs"] if cp == 32), 4)
    w = ",".join("[%d]=%d" % (cp, wd) for cp, wd in rec["glyphs"])
    i = ",".join("[%d]=%d" % (cp, n) for n, (cp, wd) in enumerate(rec["glyphs"]))
    k = ",".join("[%d]=%d" % (a * 65536 + b, v) for (a, b), v in rec["kern"].items())
    return ("{sh=%d,x=%d,y=%d,cw=%d,ch=%d,cols=%d,space=%d,tracking=%d,w={%s},i={%s},kern={%s}}"
            % (sh, x, y, rec["cw"], rec["ch"], rec["cols"], space, rec["tracking"], w, i, k))


def wav_to_sfx(data):
    try:
        wf = wave.open(io.BytesIO(data))
    except Exception:
        return None
    n, rate, width, chans = wf.getnframes(), wf.getframerate(), wf.getsampwidth(), wf.getnchannels()
    if n == 0 or n / rate > 2.5 or width not in (1, 2):
        return None
    raw = wf.readframes(n)
    if width == 2:
        s = struct.unpack("<%dh" % (len(raw) // 2), raw)
        s = [v / 32768 for v in s[::chans]]
    else:
        s = [(v - 128) / 128 for v in raw[::chans]]
    peak = max(abs(v) for v in s) or 1e-6
    ms = max(30, int(n * 1000 / rate))

    def zcr(a, b):
        seg = s[a:b]
        z = sum(1 for i in range(1, len(seg)) if (seg[i - 1] < 0) != (seg[i] < 0))
        return z / 2 / max(1e-6, (b - a) / rate)

    third = max(8, n // 3)
    f0, f1 = zcr(0, third), zcr(n - third, n)
    mid = zcr(third, 2 * third)
    f = max(60, min(4000, (f0 + mid + f1) / 3 or 440))
    # Noise detection: a tone repeats at its period, but noise does not.
    seg = s[third:third + 1200] if n > third + 1200 else s[:1200]
    best = 0
    e0 = sum(v * v for v in seg) or 1e-9
    for lag in range(max(4, int(rate / 3000)), min(len(seg) // 2, int(rate / 60)), 2):
        c = sum(seg[i] * seg[i + lag] for i in range(len(seg) - lag)) / e0
        best = max(best, c)
    noisy = best < 0.35 and f > 800
    win = max(1, n // 8)
    env = [max(abs(v) for v in s[i:i + win]) / peak for i in range(0, n - win + 1, win)] or [1]
    pk = env.index(max(env))
    attack = int(ms * pk / len(env) * 0.6)
    sustain = round(min(1.0, max(0.0, sum(env[pk:]) / len(env[pk:]) * 0.8)), 2)
    d = {"wave": '"noise"' if noisy else '"sq50"', "freq": int(f0 or f), "slide": int((f1 - f0) / (ms / 1000)) if not noisy and f0 and f1 else 0,
         "ms": ms, "vol": round(min(1.0, 0.25 + peak * 0.6), 2), "attack": attack, "decay": int(ms * 0.3), "sustain": sustain, "release": int(ms * 0.3)}
    if noisy:
        d["freq"] = int(max(300, min(3000, f)))
    return "{" + ",".join("%s=%s" % (k, v) for k, v in d.items()) + "}"
