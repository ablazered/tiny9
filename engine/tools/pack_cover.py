"""Cartridge cover record (TLV 0x0C): u16 w, u16 h, then h rows of (w+7)//8 bytes, 1 bit per pixel, 1 = ink, left pixel in the top bit."""
import json
import os
import struct
import tempfile

import img2sheet

TLV_COVER = 12
W_MAX, H_MAX = 400, 240
DEFAULT_SIZE = "200x120"


def check(payload: bytes):
    """Return None if the payload of a 0x0C record is a well-formed cover, otherwise the reason. The rules match tlvs() in core/cart_tlv.inc."""
    if len(payload) < 4:
        return "shorter than w and h"
    w, h = struct.unpack_from("<HH", payload)
    if not 1 <= w <= W_MAX or not 1 <= h <= H_MAX:
        return f"{w}x{h}, must be 1..{W_MAX} x 1..{H_MAX}"
    if len(payload) != 4 + (w + 7) // 8 * h:
        return f"{len(payload)} bytes, {w}x{h} needs {4 + (w + 7) // 8 * h}"
    return None


def record(w: int, h: int, bits: bytes) -> bytes:
    payload = struct.pack("<HH", w, h) + bits
    bad = check(payload)
    if bad:
        raise ValueError(f"cover {bad}")
    return struct.pack("<BH", TLV_COVER, len(payload)) + payload


def from_picture(path: str, size: str = DEFAULT_SIZE, method: str = "fs", crop: str = "") -> bytes:
    """method is fs, bayer, thresh or outline. crop is "X,Y,W,H". Raises ValueError."""
    with tempfile.TemporaryDirectory(dir=os.path.dirname(os.path.abspath(path))) as tmp:
        sheet = os.path.join(tmp, "cover.sheet")
        done = img2sheet.convert([path, "--size", size, "--fit", "contain", "--method", method, "--transparent", "none", *(["--crop", crop] if crop else []), "-o", sheet, "--json"])
        if done.returncode:
            raise ValueError(f"cover {path}: {done.stderr.strip() or 'tiny9 image failed'}")
        info = json.loads(done.stdout)
        with open(sheet, "rb") as f:
            data = f.read()
    w, h = info["w"], info["h"]
    return record(w, h, data[:(w + 7) // 8 * h])
