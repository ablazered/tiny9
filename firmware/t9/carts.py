#!/usr/bin/env python3
"""Write the cartridges of the device into its raw "carts" flash partition.
  python3 carts.py --partition-table build/<board>/partition_table/partition-table.bin --port <serial port> launcher=launcher.t9 snake=snake.t9 ...
  python3 carts.py --offset 0x560000 --size 0x500000 --image-only carts.img KEY=FILE.t9 ...      (builds only the image, no board needed)
KEY is the name of the cart in the store (the cart id). The key of the launcher must be `launcher`.
A FILE that is not a cartridge becomes a data cart for a program in the same image. The `opens` record of that program must declare
the file extension (docs/cart.md "User files"). It is an error if the image has no such program.
Image layout (little endian):
  16 KB directory: "T9CARTS1", u32 count, u32 crc of the entries, then the entries
  entry (56 bytes): {char key[40], u32 offset, u32 length, u32 crc32, u32 0}
  then the cart files, each at a 4-byte aligned offset
The script runs esptool (python -m esptool) unless --image-only or --dry-run is given. The script never touches any other partition.
A partition table may be the .csv or the binary partition-table.bin."""
import argparse
import binascii
import struct
import subprocess
import sys
from pathlib import Path

MAGIC = b"T9CARTS1"
DIR_BYTES = 16384
ENTRY = struct.Struct("<40sIIII")
KEY_MAX = 39
MAX_ENTRIES = (DIR_BYTES - 16) // ENTRY.size


def crc32(b):
    return binascii.crc32(b) & 0xFFFFFFFF


def opens_of(cart):
    if len(cart) < 27 or cart[:4] != b"TCRT" or cart[5] not in (1, 2):
        return None
    try:
        hl = struct.unpack_from("<H", cart, 10)[0]
        at = 24
        names = []
        for _ in range(3):
            names.append(cart[at + 1:at + 1 + cart[at]])
            at += 1 + cart[at]
        while at + 3 <= hl:
            n = struct.unpack_from("<H", cart, at + 1)[0]
            if cart[at] == 9:
                return names[2].decode(), cart[at + 3:at + 3 + n].decode().split(" ")
            at += 3 + n
    except (IndexError, struct.error, UnicodeDecodeError):
        pass                                             # the engine refuses such a cart
    return None


def wrap_file(path, data, programs):
    ext = Path(path).suffix.lower().lstrip(".")
    for pid, exts in programs:
        if ext in exts:
            sys.path.insert(0, str(Path(__file__).resolve().parent.parent.parent / "engine" / "tools"))
            import pack
            head, body = pack.build("data", "", Path(path).stem[:64], pid, 1, True, data, file_ext=ext)
            return head + body
    raise ValueError(f"{path}: no program of this image opens .{ext} files (a program cart declares them with --opens)")


def build_image(carts):
    if len(carts) > MAX_ENTRIES:
        raise ValueError(f"at most {MAX_ENTRIES} carts")
    keys = [k for k, _ in carts]
    if len(set(keys)) != len(keys):
        raise ValueError("a key appears twice")
    body, entries, off = bytearray(), bytearray(), DIR_BYTES
    for key, data in carts:
        raw = key.encode()
        if not raw or len(raw) > KEY_MAX or any(c < 0x21 or c > 0x7E for c in raw):
            raise ValueError(f"key {key!r}: 1..{KEY_MAX} printable ASCII characters, no spaces")
        if len(data) < 27 or data[:4] != b"TCRT":
            raise ValueError(f"{key}: not a cartridge (no TCRT header)")
        hl = struct.unpack_from("<H", data, 10)[0]
        if hl < 27 or hl > len(data):
            raise ValueError(f"{key}: header length {hl} is outside the file")
        entries += ENTRY.pack(raw, off, len(data), crc32(data), 0)
        body += data + bytes(-len(data) % 4)
        off += len(data) + (-len(data) % 4)
    directory = MAGIC + struct.pack("<II", len(carts), crc32(bytes(entries))) + bytes(entries)
    return directory + bytes(DIR_BYTES - len(directory)) + bytes(body)


def size_of(text):
    mult = {"K": 1024, "M": 1048576}.get(text[-1].upper(), 1)
    return int(text.rstrip("KkMm"), 0) * mult


def partition_of(path, name):
    p = Path(path)
    if p.suffix == ".csv":
        for line in p.read_text().splitlines():
            f = [x.strip() for x in line.split(",")]
            if f and f[0] == name and len(f) >= 5:
                return int(f[3], 0), size_of(f[4])
        raise ValueError(f"no partition {name!r} in {path}")
    raw = p.read_bytes()
    for i in range(0, len(raw) - 31, 32):
        if raw[i:i + 2] != b"\xaa\x50":
            continue
        _t, _s, off, size = struct.unpack_from("<BBII", raw, i + 2)
        if raw[i + 12:i + 28].split(b"\0")[0].decode() == name:
            return off, size
    raise ValueError(f"no partition {name!r} in {path}")


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("carts", nargs="+", metavar="KEY=FILE.t9")
    ap.add_argument("--partition-table")
    ap.add_argument("--name", default="carts", help="partition name (default carts)")
    ap.add_argument("--offset", type=lambda x: int(x, 0))
    ap.add_argument("--size", type=lambda x: int(x, 0))
    ap.add_argument("--port")
    ap.add_argument("--image-only", metavar="FILE", help="write the image to FILE and stop")
    ap.add_argument("--dry-run", action="store_true", help="print the esptool command and stop")
    a = ap.parse_args(argv)
    try:
        items = []
        for spec in a.carts:
            key, _, path = spec.partition("=")
            if not path:
                raise ValueError(f"{spec!r}: write KEY=FILE.t9")
            items.append((key, Path(path).read_bytes(), path))
        programs = [o for _, d, _ in items if (o := opens_of(d))]
        items = [(k, d if d[:4] == b"TCRT" else wrap_file(p, d, programs)) for k, d, p in items]
        img = build_image(items)
        if a.partition_table:
            off, size = partition_of(a.partition_table, a.name)
        else:
            off, size = a.offset, a.size
        if size is not None and len(img) > size:
            raise ValueError(f"the image is {len(img)} bytes, the partition {a.name} holds {size}")
        if a.image_only:
            Path(a.image_only).write_bytes(img)
            print(f"{a.image_only}: {len(img)} bytes, {len(items)} carts")
            return 0
        if off is None or size is None:
            raise ValueError("give --partition-table, or --offset and --size")
        tmp = Path(f"carts-{off:x}.img")
        tmp.write_bytes(img)
        cmd = [sys.executable, "-m", "esptool", *(["--port", a.port] if a.port else []), "write_flash", hex(off), str(tmp)]
        print(" ".join(cmd))
        if a.dry_run:
            return 0
        return subprocess.run(cmd).returncode
    except (ValueError, OSError) as e:
        print(f"carts.py: {e}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
