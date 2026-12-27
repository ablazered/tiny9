#!/usr/bin/env python3
"""Build the image of the device's user volume (raw partition "user").
  python3 uvol.py --size 0x760000 -o user.img [--image] NAME=FILE ...
The --image option adds the record ".image". The record lists the names of the files in the image, one per line."""
import argparse
import binascii
import struct
import sys
from pathlib import Path

SECTOR = 4096
HDR = 128
NAME_MAX = 63


def record(name, data, seq):
    raw = name.encode()
    if not raw or len(raw) > NAME_MAX:
        raise ValueError(f"{name!r}: a name of 1..{NAME_MAX} bytes")
    head = b"T9U1" + struct.pack("<II", len(data), seq) + raw.ljust(64, b"\0")
    head += struct.pack("<I", binascii.crc32(head) & 0xFFFFFFFF) + struct.pack("<III", binascii.crc32(data) & 0xFFFFFFFF, 0, 0xFFFFFFFF)
    out = head.ljust(HDR, b"\xff") + data
    return out + b"\xff" * (-len(out) % SECTOR)


def build(files, size):
    img = b"".join(record(n, d, i) for i, (n, d) in enumerate(files))
    if len(img) > size:
        raise ValueError(f"the files take {len(img)} bytes, the partition has {size}")
    return img + b"\xff" * (size - len(img))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("files", nargs="*", metavar="NAME=FILE")
    ap.add_argument("--size", required=True, type=lambda x: int(x, 0))
    ap.add_argument("-o", "--output", required=True)
    ap.add_argument("--image", action="store_true", help="add the record .image with the names")
    a = ap.parse_args()
    try:
        files = []
        for spec in a.files:
            name, _, path = spec.partition("=")
            if not path:
                raise ValueError(f"{spec!r}: write NAME=FILE")
            files.append((name, Path(path).read_bytes()))
        if a.image:
            files.insert(0, (".image", "".join(n + "\n" for n, _ in files).encode()))
        img = build(files, a.size)
    except (OSError, ValueError) as e:
        sys.exit(f"uvol.py: {e}")
    Path(a.output).write_bytes(img)
    used = sum(-(-(HDR + len(d)) // SECTOR) * SECTOR for _, d in files)
    print(f"{a.output}: {len(files)} files, {used // 1024} KB of {a.size // 1024} KB")


if __name__ == "__main__":
    main()
