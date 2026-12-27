#!/usr/bin/env python3
"""Build and inspect .t9 cartridges (format version 1: docs/cart.md). Stdlib only.

  pack.py --type lua|wasm|data --id NAME --name "Title" [options] IN OUT.t9
  pack.py --type data --target ID --name NAME --blob-dir DIR OUT.t9   (data cart of blobs for the Lua program ID)
  pack.py --add-cover --cover FILE IN OUT.t9   (add a cover to a packed cart)
  pack.py --info FILE.t9

Options:
  --target NAME           e.g. chip8
  --min-engine N          raise min_engine_version (never lowers it)
  --version N             content version
  --screen WxH            logical screen of the program
  --screen-min WxH        smallest device screen the program runs on
  --min-heap KB, --min-pool KB
  --how TEXT, --controls TEXT   "How to play" texts
  --difficulty NAMES      2..5 names of 1..16 bytes, up to 64 bytes in all
  --made-with TEXT        one line, up to 48 bytes
  --no-compress           store the body raw
  --no-dict               do not try the preset Lua dictionary
  --ranged                data only: the program reads the body in ranges with data_read
  --block-kb N            block size of a ranged body (default 64)
  --cover FILE            png or jpg launcher picture, converted to 1 bit (needs the tiny9 binary)
  --cover-size WxH        default 200x120, at most 400x240
  --cover-crop X,Y,W,H    use only this part of the picture
  --cover-method fs|bayer|thresh|outline   dither, default fs
  --blob NAME=FILE, --blob-dir DIR       lua or data cart of blobs: files read with data("NAME")
  --module NAME=FILE, --module-dir DIR   lua only: parts loaded with require("NAME")
  --opens EXTS            file extensions the program opens, "gb gbc"
  --file-ext EXT          data only: the body is a user's file with this extension
  --shelf NAME            launcher shelf, 1..32 bytes of UTF-8
  --hints                 reserve the bottom 12 rows for button hints (programs and Lua carts)
  --compiled              WASM too heavy for an interpreter: the page uses the browser's WebAssembly

A Lua program can give id, name, how, controls, difficulty, made-with, screen ("WxH" or "min WxH"), hints (yes) and shelf
as `-- key: value` comment lines at the top of its source. A flag overrides the matching line. WASM programs need the flags."""
import argparse
import hashlib
import os
import re
import struct
import subprocess
import sys
import tempfile
import zlib

import engine_need
import pack_cover
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "aot"))
import section as aot_section

MAGIC = b"TCRT"
FORMAT_VERSION = 1
TYPES = {"wasm": 1, "lua": 2, "data": 3}
TYPE_NAMES = {v: k for k, v in TYPES.items()}
FLAG_DEFLATE = 1
FLAG_BLOBS = 2
XFLAG_COMPILED = 1
FLAG_CRITICAL_TLV = 16  # The header has a record the loader must know (needs or hints). An engine that does not know this bit refuses the cart.
FLAG_PACKS = 32  # data only, body not deflated: a table of blobs, each deflated alone, for the Lua program named by the target
FLAG_RANGED = 64  # data only, no blobs, packs or dictionary: read in ranges, never loaded whole. The body is raw, or deflated blocks with FLAG_DEFLATE.
FLAG_DICT1 = 4
DICT_V1_PATH = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "third_party", "lua-dict", "lua-dict-v1.bin")
PACK_TABLE_MAX = 4096                     # must match TC_PACK_TABLE_MAX in core/cart.h
BLOB_VERSION = 1
BLOB_MAX = 255
BLOB_NAME_MAX = 255
BLOB_NAME_RE = re.compile(r"[A-Za-z0-9_.-]{1,255}")
RANGED_AUTO = 448 * 1024  # Cart file limit of the smallest board that runs WASM. A data cart with a larger deflated file is ranged.
HANDED_MAX = 1216 * 1024  # Data limit of that board. A longer body cannot be inflated there, so the cart is ranged at any compressed size.
BLOCK_LOG2 = 16
BLOCK_LOG2_MIN = 12
ENGINE_VERSION = 1  # must match TC_ENGINE_VERSION of the C loader
NAME_MAX = 64
ID_MAX = 32
FORBIDDEN_RANGES = ((0x00, 0x1F), (0x7F, 0x9F), (0x2028, 0x202E), (0x2066, 0x2069))
FORBIDDEN_CPS = frozenset((0x061C, 0x200E, 0x200F, 0xFEFF, 0xFFFE, 0xFFFF))
ID_RE = re.compile(r"[a-z0-9_-]*")
# magic version type flags xflags min_engine header_len body_len raw_len crc
FIXED = struct.Struct("<4sBBBBHHIII")
CRC_OFFSET = 20
TLV_VERSION = 1
TLV_NEEDS = 2    # record: 4 x u16: screen w, h, min heap KB, min pool KB, 0 = none. A ninth byte of 1 means the screen is a minimum.
TLV_HINTS = 11
TLV_CRITICAL = (0x40, 0x7F)
TLV_AOT, AOT_TLV = 13, struct.Struct("<BHIIII")   # critical record, WASM: chip, loader ABI, memory bytes, image length, part length, CRC-32 of the machine code stored after the body
TLV_SHELF = 6
SHELF_MAX = 32
TLV_OPENS, TLV_FILE, OPENS_NAMES, OPENS_NAME_MAX = 9, 10, 8, 8
TLV_HELP = {"how": 4, "controls": 5, "difficulty": 7, "made-with": 8}   # Help texts are UTF-8 with "\n". One space separates the difficulty names.
HELP_MAX = {"how": 480, "controls": 240, "difficulty": 64, "made-with": 48}
DIFF_NAMES = 5          # must match TC_DIFF_NAMES and TC_DIFF_NAME_MAX
DIFF_NAME_MAX = 16
HEAD_MAX = 4096
VERSION_MAX = 0xFFFFFFFF


class CartError(Exception):
    """A problem the user can fix; printed without a traceback."""


def dict_v1() -> bytes:
    """The bytes must match core/dict_v1.inc."""
    try:
        with open(DICT_V1_PATH, "rb") as f:
            return f.read()
    except OSError as e:
        raise CartError(f"cannot read the dictionary {DICT_V1_PATH}: {e.strerror}")


def deflate_raw(data: bytes, zdict: bytes = b"") -> bytes:
    co = zlib.compressobj(9, zlib.DEFLATED, -15, 9, zlib.Z_DEFAULT_STRATEGY, zdict) if zdict else zlib.compressobj(9, zlib.DEFLATED, -15)
    return co.compress(data) + co.flush()


def blocks_body(raw: bytes, log2: int = BLOCK_LOG2) -> bytes:
    size = 1 << log2
    parts = []
    for at in range(0, len(raw), size):
        block = raw[at:at + size]
        z = deflate_raw(block)
        parts.append(z if len(z) < len(block) else block)
    offs, at = [], 1 + 4 * (len(parts) + 1)
    for p in parts:
        offs.append(at)
        at += len(p)
    return bytes([log2]) + struct.pack(f"<{len(offs) + 1}I", *offs, at) + b"".join(parts)


def blocks_raw(body: bytes, raw_len: int) -> bytes:
    if not body or not BLOCK_LOG2_MIN <= body[0] <= BLOCK_LOG2:
        raise CartError("blocks: bad block size")
    size, count = 1 << body[0], -(-raw_len // (1 << body[0]))
    table = 1 + 4 * (count + 1)
    if raw_len == 0 or table > len(body):
        raise CartError("blocks: the table does not fit the body")
    offs = struct.unpack_from(f"<{count + 1}I", body, 1)
    if offs[0] != table or offs[-1] != len(body):
        raise CartError("blocks: the offsets do not span the body")
    out = []
    for i in range(count):
        want = min(size, raw_len - i * size)
        z = body[offs[i]:offs[i + 1]]
        if not 0 < len(z) <= want:
            raise CartError(f"blocks: block {i} is {len(z)} bytes for {want} raw")
        try:
            block = z if len(z) == want else zlib.decompressobj(-15).decompress(z)
        except zlib.error as e:
            raise CartError(f"blocks: block {i} is not valid deflate: {e}")
        if len(block) != want:
            raise CartError(f"blocks: block {i} gives {len(block)} bytes, not {want}")
        out.append(block)
    return b"".join(out)


def check_name(name: str) -> bytes:
    """The forbidden code points must match name_cp_ok in core/cart.c."""
    try:
        raw = name.encode("utf-8")
    except UnicodeEncodeError as e:
        raise CartError(f"name is not valid UTF-8: {e}")
    if len(raw) > NAME_MAX:
        raise CartError(f"name is {len(raw)} bytes, max {NAME_MAX}")
    for ch in name:
        cp = ord(ch)
        if cp in FORBIDDEN_CPS or any(lo <= cp <= hi for lo, hi in FORBIDDEN_RANGES):
            raise CartError(f"name contains forbidden character U+{cp:04X}")
    return raw


def check_id(label: str, v: str) -> bytes:
    if len(v) > ID_MAX or not ID_RE.fullmatch(v):
        raise CartError(f"{label} must be at most {ID_MAX} characters of [a-z0-9_-]: {v!r}")
    return v.encode()


def check_help(label: str, text: str) -> bytes:
    """Must match help_ok in core/cart.c."""
    try:
        raw = text.encode("utf-8")
    except UnicodeEncodeError as e:
        raise CartError(f"{label} is not valid UTF-8: {e}")
    if not 1 <= len(raw) <= HELP_MAX[label]:
        raise CartError(f"{label} is {len(raw)} bytes, must be 1..{HELP_MAX[label]}")
    if label == "difficulty":
        names = raw.split(b" ")
        if not 2 <= len(names) <= DIFF_NAMES or any(not 1 <= len(n) <= DIFF_NAME_MAX for n in names):
            raise CartError(f"difficulty is {len(names)} names of {[len(n) for n in names]} bytes, must be 2..{DIFF_NAMES} names of 1..{DIFF_NAME_MAX} bytes with one space between")
    for ch in text:
        cp = ord(ch)
        if (ch != "\n" or label in ("difficulty", "made-with")) and (cp in FORBIDDEN_CPS or any(lo <= cp <= hi for lo, hi in FORBIDDEN_RANGES)):
            raise CartError(f"{label} contains forbidden character U+{cp:04X}")
    return raw


def shelf_record(name: str) -> bytes:
    name = name.strip(" \t")
    try:
        raw = name.encode("utf-8")
    except UnicodeEncodeError as e:
        raise CartError(f"shelf is not valid UTF-8: {e}")
    if not 1 <= len(raw) <= SHELF_MAX:
        raise CartError(f"shelf is {len(raw)} bytes, must be 1..{SHELF_MAX}")
    for ch in name:
        cp = ord(ch)
        if cp in FORBIDDEN_CPS or any(lo <= cp <= hi for lo, hi in FORBIDDEN_RANGES):
            raise CartError(f"shelf contains forbidden character U+{cp:04X}")
    return struct.pack("<BH", TLV_SHELF, len(raw)) + raw


def norm_difficulty(text: str) -> str:
    """Raw text over 64 bytes is rejected because the core truncates the text at that length."""
    if len(text.encode("utf-8")) > HELP_MAX["difficulty"]:
        raise CartError(f"difficulty is longer than {HELP_MAX['difficulty']} bytes")
    return " ".join(n for n in re.split(r"[ ,\n]+", text) if n)


def head_fields(src: bytes) -> dict:
    """Must match parse_head in core/help.inc."""
    out, open_key = {}, None
    for line in src[:HEAD_MAX].decode("utf-8", "replace").split("\n"):
        t = line.strip(" \t\r")
        if not t:
            open_key = None
            continue
        if not t.startswith("--") or t.startswith("--["):
            break
        body = t[2:]
        ind = len(body) - len(body.lstrip(" \t"))
        m = None if open_key and ind >= 2 else re.match(r"([A-Za-z][A-Za-z-]*):", body[ind:])
        if m:
            key = m.group(1).lower()
            open_key = key if (key in TLV_HELP or key == "shelf") and not out.get(key) else None
            if key in ("hints", "screen", "id", "name") and key not in out:
                out[key] = body[ind + m.end():].strip(" \t")
            if open_key:
                out[open_key] = body[ind + m.end():].strip(" \t").replace("\t", " ")
        elif open_key and ind >= 2:
            out[open_key] = (out[open_key] + "\n" if out[open_key] else "") + body[ind:].replace("\t", " ")
        else:
            open_key = None
    return out


def lp(b: bytes) -> bytes:
    return bytes([len(b)]) + b


def blob_body(code: bytes, blobs):
    if not 1 <= len(blobs) <= BLOB_MAX:
        raise CartError(f"a cart has 1..{BLOB_MAX} blobs, not {len(blobs)}")
    if not code:
        raise CartError("the program text is empty")
    names = [n for n, _ in blobs]
    if len(set(names)) != len(names):
        raise CartError("two blobs have the same name")
    for n, d in blobs:
        if not BLOB_NAME_RE.fullmatch(n):
            raise CartError(f"blob name must be 1..{BLOB_NAME_MAX} characters of [A-Za-z0-9_.-]: {n!r}")
        if not d:
            raise CartError(f"blob {n!r} is empty")
    table_len = 6 + sum(1 + len(n) + 8 for n in names)
    off = table_len + len(code)
    table = struct.pack("<BBI", BLOB_VERSION, len(blobs), len(code))
    for n, d in blobs:
        table += bytes([len(n)]) + n.encode() + struct.pack("<II", off, len(d))
        off += len(d)
    return table + code + b"".join(d for _, d in blobs)


def pack_body(blobs):
    if not 1 <= len(blobs) <= BLOB_MAX:
        raise CartError(f"a data cart has 1..{BLOB_MAX} blobs, not {len(blobs)}")
    names = [n for n, _ in blobs]
    if len(set(names)) != len(names):
        raise CartError("two blobs have the same name")
    streams = []
    for n, d in blobs:
        if not BLOB_NAME_RE.fullmatch(n):
            raise CartError(f"blob name must be 1..{BLOB_NAME_MAX} characters of [A-Za-z0-9_.-]: {n!r}")
        if not d:
            raise CartError(f"blob {n!r} is empty")
        z = deflate_raw(d)
        streams.append((1, z) if len(z) < len(d) else (0, d))
    off = 2 + sum(1 + len(n) + 17 for n in names)
    if off > PACK_TABLE_MAX:
        raise CartError(f"the blob table of a data cart is {off} bytes, at most {PACK_TABLE_MAX}: fewer or shorter blob names")
    table = struct.pack("<BB", BLOB_VERSION, len(blobs))
    for (n, d), (method, z) in zip(blobs, streams):
        table += bytes([len(n)]) + n.encode() + struct.pack("<BIIII", method, off, len(z), len(d), zlib.crc32(d))
        off += len(z)
    return table + b"".join(z for _, z in streams)


def pack_entries(body):
    if len(body) < 2 or body[0] != BLOB_VERSION or body[1] == 0:
        raise CartError("pack table: bad version or count")
    pos, entries = 2, []
    for _ in range(body[1]):
        nl = body[pos] if pos < len(body) else 0
        name = body[pos + 1:pos + 1 + nl].decode("latin-1")
        if not BLOB_NAME_RE.fullmatch(name) or len(body) - pos < nl + 18:
            raise CartError("pack table: bad entry")
        entries.append((name, *struct.unpack_from("<BIIII", body, pos + 1 + nl)))
        pos += 1 + nl + 17
    out, spans = [], []
    for name, method, off, stored, raw_len, crc in entries:
        if method > 1 or not raw_len or not stored or (method == 0 and stored != raw_len) or off < pos or off + stored > len(body):
            raise CartError(f"pack {name!r}: bad method, size or place")
        if any(off < o + n and o < off + stored for o, n in spans) or name in [x for x, _ in out]:
            raise CartError(f"pack {name!r}: repeats a name or overlaps another")
        spans.append((off, stored))
        z = body[off:off + stored]
        data = zlib.decompressobj(-15).decompress(z) if method else z
        if len(data) != raw_len or zlib.crc32(data) != crc:
            raise CartError(f"pack {name!r}: its bytes do not match the table")
        out.append((name, data))
    return out


def opens_ok(b):
    names = b.split(b" ")
    return 0 < len(b) <= 64 and len(names) <= OPENS_NAMES and all(1 <= len(n) <= OPENS_NAME_MAX and re.fullmatch(rb"[a-z0-9]+", n) for n in names)


def build(type_name, cart_id, name, target, min_engine, compress, raw, version=None, blobs=None, needs=None, texts=None, use_dict=True, shelf="", opens="", file_ext="", hints=False, cover=b"", since=None, screen_min=False, ranged=False, block_log2=BLOCK_LOG2, compiled=False):
    """Returns (header, body). CRC-32 covers the header (crc field zeroed) and the raw body. With blobs, raw is the program text."""
    name_b, id_b, target_b = check_name(name), check_id("id", cart_id), check_id("target", target)
    if type_name == "data":
        if not target or cart_id:
            raise CartError("type data needs --target and no --id")
    elif not cart_id or target:
        raise CartError(f"type {type_name} needs --id and no --target")
    if compiled and type_name != "wasm":
        raise CartError("--compiled is for a WASM program")
    packs = type_name == "data" and bool(blobs)
    if ranged and (type_name != "data" or blobs):
        raise CartError("--ranged is for a plain data cart (no blobs)")
    if packs:
        if file_ext:
            raise CartError("--file-ext and blobs do not go together: a user's file is one file")
        raw, compress = pack_body(blobs), False
    if type_name != "data":
        since = engine_need.since_table() if since is None else since
        needed = engine_need.lua_need([raw] + [b for n, b in blobs or [] if n.endswith(".lua")], since) if type_name == "lua" else engine_need.wasm_need(raw, since)
        min_engine = max(min_engine, needed)
    songs = engine_need.instrument_table()
    sources = [raw if isinstance(raw, bytes) else raw.encode()] + [b for n, b in blobs or [] if n.endswith(".lua")] if type_name == "lua" else []
    min_engine = max([min_engine] + [engine_need.text_need(t, songs) for t in sources] + [engine_need.song_need(b, songs) for _, b in blobs or []])
    help_texts = dict(head_fields(raw)) if type_name == "lua" else {}
    hints = hints or help_texts.get("hints", "").strip() == "yes"       # `-- hints: yes` (core/help.inc hints_normalize)
    if hints and type_name == "data":
        raise CartError("--hints is for a program, not a data cart")
    declared = re.fullmatch(r"(min )?([0-9]{1,5})x([0-9]{1,5})", help_texts.get("screen", ""))     # `-- screen: 400x240` or `-- screen: min 400x240` (core/help.inc screen_normalize); --screen wins, any other text is no declaration
    if declared and 0 < int(declared[2]) <= 0xFFFF and 0 < int(declared[3]) <= 0xFFFF and not (needs and needs[0]):
        needs = (int(declared[2]), int(declared[3]), *(needs[2:] if needs else (0, 0)))
        screen_min = bool(declared[1])
    if screen_min and not (needs and needs[0]):
        raise CartError("a minimum screen needs a size")
    help_texts.update({k: v for k, v in (texts or {}).items() if v})
    help_texts = {k: v for k, v in help_texts.items() if v}
    if "difficulty" in help_texts:
        help_texts["difficulty"] = norm_difficulty(help_texts["difficulty"])
    if "made-with" in help_texts:
        help_texts["made-with"] = " ".join(help_texts["made-with"].split("\n")).strip()
    if blobs and not packs:
        if type_name != "lua":
            raise CartError("blobs need --type lua or --type data")
        raw = blob_body(raw, blobs)
    body = deflate_raw(raw) if compress else raw
    dicted = False
    if compress and use_dict and type_name == "lua":
        with_dict = deflate_raw(raw, dict_v1())
        if len(with_dict) < len(body):
            body, dicted = with_dict, True
    if len(body) >= len(raw):
        body, dicted = raw, False
    flags = (FLAG_DEFLATE if body is not raw else 0) | (FLAG_BLOBS if blobs and not packs else 0) | (FLAG_PACKS if packs else 0) | (FLAG_DICT1 if dicted else 0) | (FLAG_CRITICAL_TLV if (needs and any(needs)) or hints else 0)
    strings = lp(name_b) + lp(target_b) + lp(id_b)
    if version is not None:
        if not 0 <= version <= VERSION_MAX:
            raise CartError(f"version must be 0..{VERSION_MAX}")
        strings += struct.pack("<BHI", TLV_VERSION, 4, version)
    if needs and any(needs):
        w, h, heap_kb, pool_kb = needs
        if any(not 0 <= v <= 0xFFFF for v in needs):
            raise CartError("screen size and memory (KB) must be 0..65535")
        if (w == 0) != (h == 0):
            raise CartError("--screen gives both width and height")
        strings += struct.pack("<BH4H", TLV_NEEDS, 8 + screen_min, w, h, heap_kb, pool_kb) + (b"\x01" if screen_min else b"")
    shelf = shelf or " ".join(help_texts.get("shelf", "").split("\n"))
    if shelf:
        strings += shelf_record(shelf)
    if hints:
        strings += struct.pack("<BHB", TLV_HINTS, 1, 1)
    strings += cover
    if opens:
        if not opens_ok(opens.encode()):
            raise CartError(f"--opens must be 1..{OPENS_NAMES} extensions of 1..{OPENS_NAME_MAX} characters of [a-z0-9], one space between: {opens!r}")
        strings += struct.pack("<BH", TLV_OPENS, len(opens)) + opens.encode()
    if file_ext:
        if type_name != "data" or not opens_ok(file_ext.encode()) or " " in file_ext:
            raise CartError(f"--file-ext is one extension of 1..{OPENS_NAME_MAX} characters of [a-z0-9], for a data cart: {file_ext!r}")
        strings += struct.pack("<BH", TLV_FILE, len(file_ext)) + file_ext.encode()
    for key in TLV_HELP:
        if key in help_texts:
            data = check_help(key, help_texts[key])
            strings += struct.pack("<BH", TLV_HELP[key], len(data)) + data
    header_len = FIXED.size + len(strings)
    if type_name == "data" and not packs and (ranged or header_len + len(body) > RANGED_AUTO or len(raw) > HANDED_MAX):
        ranged, body, flags = True, blocks_body(raw, block_log2) if compress else raw, (flags & ~FLAG_DEFLATE) | FLAG_RANGED
        if compress and len(body) < len(raw):
            flags |= FLAG_DEFLATE
        else:
            body = raw

    def head(crc):
        return FIXED.pack(MAGIC, FORMAT_VERSION, TYPES[type_name], flags, XFLAG_COMPILED if compiled else 0, min_engine,
                          header_len, len(body), len(raw), crc) + strings

    return head(zlib.crc32(body if ranged else raw, zlib.crc32(head(0)))), body


def parse(d: bytes):
    if len(d) < 4 or d[:4] != MAGIC:
        raise CartError("not a TCRT cartridge")
    if len(d) < FIXED.size:
        raise CartError("truncated: shorter than the fixed header")
    _, ver, typ, flags, xflags, min_eng, hlen, blen, rlen, crc = FIXED.unpack_from(d)
    if ver != FORMAT_VERSION:
        raise CartError(f"format version {ver}, this tool reads {FORMAT_VERSION}")
    if hlen < FIXED.size + 3 or hlen > len(d):
        raise CartError(f"header_len {hlen} is out of range (file is {len(d)} bytes)")
    pos, strings = FIXED.size, []
    for label in ("name", "target", "id"):
        if pos >= hlen or pos + 1 + d[pos] > hlen:
            raise CartError(f"{label} string runs past header_len")
        strings.append(d[pos + 1:pos + 1 + d[pos]])
        pos += 1 + d[pos]
    needs_min = []
    tlvs, versions, needs, helps, shelves, opens, files, hints, covers, aots = [], [], [], {t: [] for t in TLV_HELP.values()}, [], [], [], [], [], []
    while pos < hlen:
        if pos + 3 > hlen or pos + 3 + struct.unpack_from("<H", d, pos + 1)[0] > hlen:
            raise CartError("extension record runs past header_len")
        n = struct.unpack_from("<H", d, pos + 1)[0]
        tlvs.append((d[pos], n))
        if d[pos] == TLV_VERSION:
            versions.append(struct.unpack_from("<I", d, pos + 3)[0] if n == 4 else None)
        if d[pos] == TLV_NEEDS:
            needs.append(struct.unpack_from("<4H", d, pos + 3) if n in (8, 9) else None)
            needs_min.append(n == 9 and d[pos + 11] == 1)
            if n == 9 and d[pos + 11] != 1:
                needs[-1] = None
        if d[pos] == TLV_SHELF:
            shelves.append(d[pos + 3:pos + 3 + n])
        if d[pos] == TLV_OPENS:
            opens.append(d[pos + 3:pos + 3 + n])
        if d[pos] == TLV_FILE:
            files.append(d[pos + 3:pos + 3 + n])
        if d[pos] == pack_cover.TLV_COVER:
            covers.append(d[pos + 3:pos + 3 + n])
        if d[pos] == TLV_HINTS:
            hints.append(d[pos + 3:pos + 3 + n])
        if d[pos] == TLV_AOT:
            aots.append(AOT_TLV.unpack_from(d, pos + 3) if n == AOT_TLV.size else None)
        if d[pos] in helps:
            helps[d[pos]].append(d[pos + 3:pos + 3 + n])
        pos += 3 + n
    if hlen + blen > len(d):
        raise CartError(f"truncated: header {hlen} + body {blen} > file {len(d)}")
    body = d[hlen:hlen + blen]
    unused = 0
    try:
        if flags & FLAG_DEFLATE and flags & FLAG_RANGED:
            raw = blocks_raw(body, rlen)
        elif flags & FLAG_DEFLATE:
            z = zlib.decompressobj(-15, dict_v1()) if flags & FLAG_DICT1 else zlib.decompressobj(-15)
            raw = z.decompress(body)
            if not z.eof:
                raise CartError("body is not valid deflate: stream ends early")
            unused = len(z.unused_data)
        else:
            raw = body
    except zlib.error as e:
        raise CartError(f"body is not valid deflate: {e}")
    hdr0 = d[:CRC_OFFSET] + bytes(4) + d[CRC_OFFSET + 4:hlen]
    part_len = aots[0][4] if aots and aots[0] else 0
    part = d[hlen + blen:hlen + blen + part_len]
    return dict(raw=raw, aots=aots, part=part, ver=ver, type=typ, flags=flags, xflags=xflags, min_engine=min_eng, header_len=hlen,
                body_len=blen, raw_len=rlen, raw_found=len(raw), crc=crc,
                crc_ok=zlib.crc32(body if flags & FLAG_RANGED else raw, zlib.crc32(hdr0)) == crc, strings=strings, tlvs=tlvs, versions=versions, needs=needs, needs_min=needs_min, shelves=shelves, opens=opens, files=files, hints=hints, covers=covers, helps={k: helps[v] for k, v in TLV_HELP.items()},
                trailing=len(d) - hlen - blen - len(part), deflate_unused=unused)


def blob_table(raw: bytes):
    if len(raw) < 6 or raw[0] != BLOB_VERSION or not 1 <= raw[1] <= BLOB_MAX:
        raise CartError("blob table: bad version or count")
    count, code_len = raw[1], struct.unpack_from("<I", raw, 2)[0]
    pos, entries = 6, []
    for _ in range(count):
        if pos >= len(raw):
            raise CartError("blob table runs past the body")
        n = raw[pos]
        name = raw[pos + 1:pos + 1 + n].decode("latin-1")
        if not BLOB_NAME_RE.fullmatch(name) or pos + 1 + n + 8 > len(raw):
            raise CartError("blob table: bad name or truncated entry")
        entries.append((name, *struct.unpack_from("<II", raw, pos + 1 + n)))
        pos += 1 + n + 8
    if code_len == 0 or code_len > len(raw) - pos:
        raise CartError("blob table: code length is out of range")
    data = pos + code_len
    spans = []
    for name, off, ln in entries:
        if ln == 0 or off < data or off + ln > len(raw):
            raise CartError(f"blob {name!r} lies outside the data area")
        if any(name == n or (off < o + l and o < off + ln) for n, o, l in spans):
            raise CartError(f"blob {name!r} repeats a name or overlaps another blob")
        spans.append((name, off, ln))
    return pos, code_len, entries


def aot_problems(h):
    if not h["aots"]:
        return []
    rec = h["aots"][0]
    if len(h["aots"]) > 1 or rec is None or h["type"] != TYPES["wasm"] or not h["flags"] & FLAG_CRITICAL_TLV or not rec[3] or not rec[4]:
        return ["machine code record must be one record of 19 bytes with an image and a part, in a WASM program, with the critical-records flag (16)"]
    if len(h["part"]) != rec[4]:
        return [f"machine code part: {len(h['part'])} bytes in the file, the record says {rec[4]}"]
    if zlib.crc32(h["part"]) != rec[5]:
        return ["machine code part: crc32 mismatch"]
    try:
        blocks_raw(h["part"], rec[3])
    except CartError as e:
        return [f"machine code part: {e}"]
    return []


def problems(h):
    """Reasons why the C loader (core/cart.c) rejects a parsed cartridge."""
    out = []
    if h["type"] not in TYPE_NAMES:
        out.append(f"unknown type {h['type']}")
    if h["flags"] & ~(FLAG_DEFLATE | FLAG_BLOBS | FLAG_PACKS | FLAG_DICT1 | FLAG_CRITICAL_TLV | FLAG_RANGED):
        out.append(f"unknown critical flags {h['flags'] & ~(FLAG_DEFLATE | FLAG_BLOBS | FLAG_PACKS | FLAG_DICT1 | FLAG_CRITICAL_TLV | FLAG_RANGED):#04x}")
    if any(TLV_CRITICAL[0] <= t <= TLV_CRITICAL[1] for t, _ in h["tlvs"]):
        out.append("a critical record (tag 0x40 to 0x7F) this engine does not know")
    if (h["needs"] or h["hints"]) and not h["flags"] & FLAG_CRITICAL_TLV:
        out.append("needs or hints record without the critical-records flag (16)")
    if h["flags"] & FLAG_DICT1 and not (h["flags"] & FLAG_DEFLATE and h["type"] == TYPES["lua"]):
        out.append("dictionary needs deflate and type lua")
    if h["flags"] & FLAG_BLOBS:
        if h["type"] != TYPES["lua"]:
            out.append("blobs need type lua")
        else:
            try:
                blob_table(h["raw"])
            except CartError as e:
                out.append(str(e))
    if h["flags"] & FLAG_PACKS:
        if h["type"] != TYPES["data"] or h["flags"] & (FLAG_DEFLATE | FLAG_BLOBS):
            out.append("packs need type data, no deflate of the body and no blobs flag")
        else:
            try:
                pack_entries(h["raw"])
            except CartError as e:
                out.append(str(e))
    if h["flags"] & FLAG_RANGED and (h["type"] != TYPES["data"] or h["flags"] & (FLAG_BLOBS | FLAG_PACKS | FLAG_DICT1)):
        out.append("ranged needs type data and no blobs, packs or dictionary flag")
    if h["min_engine"] > ENGINE_VERSION:
        out.append(f"needs engine {h['min_engine']}, loader knows {ENGINE_VERSION}")
    if h["raw_len"] != h["raw_found"]:
        out.append(f"raw_len {h['raw_len']} but the body gives {h['raw_found']} bytes")
    if h["deflate_unused"]:
        out.append(f"{h['deflate_unused']} bytes after the end of the deflate stream")
    name_b, target_b, id_b = h["strings"]
    target, cart_id = target_b.decode("latin-1"), id_b.decode("latin-1")   # any non-ASCII byte fails check_id
    try:
        check_name(name_b.decode("utf-8"))
    except (UnicodeDecodeError, CartError) as e:
        out.append(f"name: {e}")
    for label, v in (("target", target), ("id", cart_id)):
        try:
            check_id(label, v)
        except CartError as e:
            out.append(str(e))
    if h["type"] in TYPE_NAMES:
        if TYPE_NAMES[h["type"]] == "data" and not (target and not cart_id):
            out.append("type data needs a target and no id")
        elif TYPE_NAMES[h["type"]] != "data" and not (cart_id and not target):
            out.append(f"type {TYPE_NAMES[h['type']]} needs an id and no target")
    if len(h["versions"]) > 1 or None in h["versions"]:
        out.append("version record must be one u32")
    if len(h["needs"]) > 1 or None in h["needs"] or any((n[0] == 0) != (n[1] == 0) for n in h["needs"] if n) or any(m and not n[0] for n, m in zip(h["needs"], h["needs_min"]) if n):
        out.append("requirements record must be one record of 4 x u16 (and a ninth byte 1 for a minimum screen with a size), screen w and h both or none")
    if len(h["shelves"]) > 1:
        out.append("shelf record twice")
    for s in h["shelves"]:
        try:
            if b"\n" in s:
                raise CartError("shelf is one line")
            shelf_record(s.decode("utf-8"))
        except (UnicodeDecodeError, CartError) as e:
            out.append(f"shelf: {e}")
    if len(h["opens"]) > 1 or any(not opens_ok(o) for o in h["opens"]):
        out.append(f"opens record must be one record of 1..{OPENS_NAMES} extensions of 1..{OPENS_NAME_MAX} characters of [a-z0-9]")
    if len(h["files"]) > 1 or any(TYPE_NAMES[h["type"]] != "data" or not opens_ok(f) or b" " in f for f in h["files"]):
        out.append("file record must be one extension of 1..8 characters of [a-z0-9], in a data cart")
    out += aot_problems(h)
    if len(h["hints"]) > 1 or any(x != b"\x01" for x in h["hints"]) or (h["hints"] and TYPE_NAMES[h["type"]] == "data"):
        out.append("hints record must be one record of one byte, the value 1, in a program")
    out += [f"cover: {bad}" for bad in map(pack_cover.check, h["covers"]) if bad]
    if len(h["covers"]) > 1:
        out.append("cover record twice")
    for key, found in h["helps"].items():
        if len(found) > 1:
            out.append(f"{key} record twice")
        for raw in found:
            try:
                check_help(key, raw.decode("utf-8"))
            except (UnicodeDecodeError, CartError) as e:
                out.append(f"{key}: {e}")
    if not h["crc_ok"]:
        out.append("crc32 mismatch")
    return out


def info(path):
    d = read_file(path)
    h = parse(d)
    print(f"file:       {path} ({len(d)} bytes, {h['trailing']} trailing)")
    print(f"version:    {h['ver']}")
    print(f"type:       {h['type']} ({TYPE_NAMES.get(h['type'], '?')})")
    print(f"flags:      {h['flags']:#04x}{' deflate' if h['flags'] & FLAG_DEFLATE else ''}{' dictionary-v1' if h['flags'] & FLAG_DICT1 else ''}{' ranged' if h['flags'] & FLAG_RANGED else ''}"
          f"  ignorable: {h['xflags']:#04x}{' compiled' if h['xflags'] & XFLAG_COMPILED else ''}")
    print(f"min_engine: {h['min_engine']}")
    print(f"version:    {h['versions'][0] if h['versions'] and h['versions'][0] is not None else 'none (0)'}")
    if h["needs"] and h["needs"][0]:
        w, hh, heap_kb, pool_kb = h["needs"][0]
        print(f"needs:      screen {'at least ' if h['needs_min'][0] else ''}{w}x{hh}, heap {heap_kb} KB, code pool {pool_kb} KB (0 = no requirement)")
    if h["hints"]:
        print("hints:      the hint zone is declared")
    for rec in h["aots"]:
        if rec:
            print(f"machine:    chip {rec[0]}, loader ABI {rec[1]}, memory {rec[2]} bytes, image {rec[3]} bytes, part {rec[4]} bytes after the body")
    for s in h["shelves"]:
        print(f"shelf:      {s.decode('utf-8', 'replace')!r}")
    for c in h["covers"]:
        print(f"cover:      {int.from_bytes(c[:2], 'little')}x{int.from_bytes(c[2:4], 'little')} ({len(c)} bytes)" if len(c) >= 4 else f"cover:      {len(c)} bytes (too short)")
    for key, found in h["helps"].items():
        for raw in found:
            print(f"{key + ':':11} {raw.decode('utf-8', 'replace')!r}")
    print(f"header_len: {h['header_len']}")
    print(f"body_len:   {h['body_len']}")
    print(f"raw_len:    {h['raw_len']} (found {h['raw_found']})")
    print(f"crc32:      {h['crc']:#010x} ({'ok' if h['crc_ok'] else 'MISMATCH'})")
    print(f"name:       {h['strings'][0].decode('utf-8', 'replace')}")
    print(f"target:     {h['strings'][1].decode('ascii', 'replace')}")
    print(f"id:         {h['strings'][2].decode('ascii', 'replace')}")
    if h["flags"] & FLAG_BLOBS and not [p for p in problems(h) if p.startswith("blob")]:
        code_off, code_len, entries = blob_table(h["raw"])
        print(f"code:       {code_len} bytes at {code_off}")
        for n, off, ln in entries:
            print(f"blob:       {n}  offset {off}  {ln} bytes")
    print(f"extensions: {', '.join(f'tag {t} ({n} bytes)' for t, n in h['tlvs']) or 'none'}")
    found = problems(h)
    print(f"problems:   {'; '.join(found) or 'none'}")
    return 1 if found else 0


def write_file(path, data):
    try:
        with open(path, "wb") as f:
            f.write(data)
    except OSError as e:
        raise CartError(f"cannot write {path}: {e.strerror}")


def read_file(path):
    try:
        with open(path, "rb") as f:
            return f.read()
    except OSError as e:
        raise CartError(f"cannot read {path}: {e.strerror}")


def aot_cart(d, elf, chip, mem_bytes):
    c = parse(d)
    if c["type"] != TYPES["wasm"]:
        raise CartError("the machine code is for a WASM program cart")
    part = blocks_body(elf)
    rec = struct.pack("<BH", TLV_AOT, AOT_TLV.size) + AOT_TLV.pack(aot_section.CHIP[chip], aot_section.ABI, mem_bytes, len(elf), len(part), zlib.crc32(part))
    hlen, pos, ext = c["header_len"], FIXED.size + sum(1 + len(x) for x in c["strings"]), b""
    while pos < hlen:
        n = struct.unpack_from("<H", d, pos + 1)[0]
        if d[pos] != TLV_AOT:
            ext += d[pos:pos + 3 + n]
        pos += 3 + n
    head_rest = d[FIXED.size:FIXED.size + sum(1 + len(x) for x in c["strings"])] + ext + rec
    flags = c["flags"] | FLAG_CRITICAL_TLV
    def head(crc):
        return FIXED.pack(MAGIC, FORMAT_VERSION, c["type"], flags, c["xflags"], c["min_engine"], FIXED.size + len(head_rest), c["body_len"], c["raw_len"], crc) + head_rest
    return head(zlib.crc32(c["raw"], zlib.crc32(head(0)))) + d[hlen:hlen + c["body_len"]] + part


def add_aot(src, dst, chip):
    """Exit 3 (no toolchain) or 2 (module cannot be compiled) copies the cart unchanged with a warning. Returns 0 if dst has the code, else 1."""
    d = read_file(src)
    c = parse(d)
    if c["type"] != TYPES["wasm"]:
        raise CartError(f"{src}: --add-aot is for a WASM program cart")
    module = c["raw"]
    cache = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "build", "aot-cache")
    os.makedirs(cache, exist_ok=True)
    kit = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "aot")
    key = hashlib.sha256(module)
    for n in sorted(os.listdir(kit)):
        if n.endswith((".c", ".h", ".sh", ".py", ".js")):
            key.update(read_file(os.path.join(kit, n)))
    elf = os.path.join(cache, key.hexdigest()[:24] + ".elf")
    builder = os.environ.get("TINY9_AOT_BUILD") or os.path.join(kit, "build_elf.sh")
    if not os.path.exists(elf):
        wasm = elf[:-4] + ".wasm"
        with open(wasm, "wb") as f:
            f.write(module)
        rc = subprocess.run(["sh", builder, wasm, elf]).returncode
        os.unlink(wasm)
        if rc:
            print(f"pack.py: {src}: no machine code for {chip} ({'no toolchain' if rc == 3 else 'the module cannot be compiled this way' if rc == 2 else 'the build failed'})", file=sys.stderr)
            write_file(dst, d)
            return 1
    meta = dict(l.split("=") for l in read_file(elf[:-4] + ".meta").decode().split())
    write_file(dst, aot_cart(d, read_file(elf), chip, int(meta["mem_bytes"])))
    return 0


def add_cover(src, dst, picture, size, method, crop):
    d = read_file(src)
    c = parse(d)
    if c["covers"]:
        raise CartError(f"{src}: has a cover already")
    try:
        rec = pack_cover.from_picture(picture, size, method, crop)
    except ValueError as e:
        raise CartError(str(e))
    hlen = c["header_len"]
    def head(crc):
        return FIXED.pack(MAGIC, FORMAT_VERSION, c["type"], c["flags"], c["xflags"], c["min_engine"], hlen + len(rec), c["body_len"], c["raw_len"], crc) + d[FIXED.size:hlen] + rec
    body = d[hlen:hlen + c["body_len"]]
    write_file(dst, head(zlib.crc32(body if c["flags"] & FLAG_RANGED else c["raw"], zlib.crc32(head(0)))) + body + c["part"])


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--info", metavar="FILE", help="print the header of a cartridge")
    ap.add_argument("--type", choices=sorted(TYPES))
    ap.add_argument("--id", default="")
    ap.add_argument("--name")
    ap.add_argument("--target", default="")
    ap.add_argument("--min-engine", type=int, default=1, help="raise min_engine_version to N; never below what the program's engine names need (printed by --info)")
    ap.add_argument("--version", type=int, help="content version u32; a larger one replaces the installed cart (default: none = 0)")
    ap.add_argument("--screen", metavar="WxH", help="logical screen the program asks for with screen(w, h); the launcher refuses the cart on a display that cannot show it whole")
    ap.add_argument("--screen-min", metavar="WxH", help="the smallest screen the program runs on; it gets the device screen as it is and the launcher refuses a smaller device")
    ap.add_argument("--min-heap", type=int, default=0, metavar="KB", help="smallest Lua heap (WASM: memory) the program needs")
    ap.add_argument("--min-pool", type=int, default=0, metavar="KB", help="smallest code pool the program needs")
    for key in TLV_HELP:
        what = "what the game was made with, one line shown by About" if key == "made-with" else f"the {key} text of the How to play screen"
        ap.add_argument(f"--{key}", metavar="TEXT", help=f"{what}, at most {HELP_MAX[key]} bytes (a Lua program may give it as a `-- {key}:` comment instead)")
    ap.add_argument("--no-compress", action="store_true")
    ap.add_argument("--block-kb", type=int, default=64, choices=(4, 8, 16, 32, 64), help="block size of a ranged body: a read inflates whole blocks, so small blocks suit a program that reads small pieces from many places, and the cart is larger")
    ap.add_argument("--ranged", action="store_true", help="with --type data: mark the cart as read in ranges (never loaded whole), its body deflated in 64 KB blocks (stored raw with --no-compress or when that does not shrink it); chosen automatically when the file would not fit the file window (448 KB)")
    ap.add_argument("--no-dict", action="store_true", help="do not try the preset Lua dictionary v1")
    ap.add_argument("--blob", action="append", default=[], metavar="NAME=FILE", help="a data file for data(NAME); repeatable (lua only)")
    ap.add_argument("--blob-dir", metavar="DIR", help="every file of DIR (not its subfolders) as a blob named after the file")
    ap.add_argument("--module", action="append", default=[], metavar="NAME=FILE", help="a part of the program, loaded by require(NAME); repeatable (lua only)")
    ap.add_argument("--module-dir", metavar="DIR", help="every *.lua file of DIR as a part named after the file")
    ap.add_argument("--opens", default="", metavar="EXTS", help="the file extensions this program opens, \"gb gbc\"; a host makes a user's file of that kind a data cart for it")
    ap.add_argument("--file-ext", default="", metavar="EXT", help="with --type data: the body is a user's file with this extension, as it is")
    ap.add_argument("--compiled", action="store_true", help="with --type wasm: the program is too heavy for an interpreter, so the page runs it with the browser's own WebAssembly engine")
    ap.add_argument("--hints", action="store_true", help="the program declares the button-hint zone (rows at the bottom of the display for the hint labels and the battery)")
    ap.add_argument("--cover", metavar="FILE", help="the picture (png or jpg) the launcher shows for the cart, converted to 1 bit by `tiny9 image`")
    ap.add_argument("--cover-size", default=pack_cover.DEFAULT_SIZE, metavar="WxH", help="the size the cover is fitted into, at most 400x240")
    ap.add_argument("--cover-method", default="fs", choices=["fs", "bayer", "thresh", "outline"], help="the dither of the cover")
    ap.add_argument("--cover-crop", default="", metavar="X,Y,W,H", help="the part of the cover picture that is used (a screenshot of a game that draws less than the whole display)")
    ap.add_argument("--shelf", default="", metavar="NAME", help="the shelf the cart stands on in the launcher: its name as plain text, one line of 1..32 bytes (English: \"DOS\", \"Game Boy\")")
    ap.add_argument("--add-aot", choices=sorted(aot_section.CHIP), metavar="CHIP", help="IN is a WASM program cart: OUT.t9 is the same cart with the machine code of its program for this chip (record 0x0D and the part after the body, docs/cart.md \"Machine code\")")
    ap.add_argument("--add-cover", action="store_true", help="IN is a packed cart without a cover: OUT.t9 is the same cart with the picture of --cover (and --cover-size, --cover-method) as its cover")
    ap.add_argument("files", nargs="*", metavar="IN OUT.t9")
    a = ap.parse_args()
    if a.info:
        return info(a.info)
    if a.add_cover:
        if len(a.files) != 2 or not a.cover:
            ap.error("--add-cover --cover FILE IN.t9 OUT.t9")
        add_cover(a.files[0], a.files[1], a.cover, a.cover_size, a.cover_method, a.cover_crop)
        return 0
    if a.add_aot:
        if len(a.files) != 2:
            ap.error("--add-aot CHIP IN.t9 OUT.t9")
        add_aot(a.files[0], a.files[1], a.add_aot)
        return 0
    blob_cart = a.type == "data" and (a.blob or a.blob_dir)
    if not a.type or (a.name is None and a.type != "lua") or len(a.files) != (1 if blob_cart else 2):
        ap.error("need --type, --name (a Lua program: or `-- name:` in its source), IN and OUT (a data cart of blobs: OUT only) (or --info FILE)")
    if not 0 <= a.min_engine <= 0xFFFF:
        ap.error("--min-engine must be 0..65535")
    needs = None
    if a.screen and a.screen_min:
        ap.error("--screen and --screen-min exclude each other")
    if a.screen or a.screen_min or a.min_heap or a.min_pool:
        sw, sh = 0, 0
        if a.screen or a.screen_min:
            try:
                sw, sh = (int(v) for v in (a.screen or a.screen_min).lower().split("x"))
            except ValueError:
                ap.error("--screen and --screen-min want WxH, for example 128x128")
        needs = (sw, sh, a.min_heap, a.min_pool)
    blobs = []
    for spec in a.blob:
        n, sep, path = spec.partition("=")
        if not sep:
            ap.error(f"--blob wants NAME=FILE, got {spec!r}")
        blobs.append((n, read_file(path)))
    if a.blob_dir:
        try:
            files = sorted(f for f in os.listdir(a.blob_dir) if os.path.isfile(os.path.join(a.blob_dir, f)))
        except OSError as e:
            raise CartError(f"cannot read {a.blob_dir}: {e.strerror}")
        blobs += [(f, read_file(os.path.join(a.blob_dir, f))) for f in files]
    for spec in a.module:
        n, sep, path = spec.partition("=")
        if not sep:
            ap.error(f"--module wants NAME=FILE, got {spec!r}")
        blobs.append((n + ".lua", read_file(path)))
    if a.module_dir:
        try:
            files = sorted(f for f in os.listdir(a.module_dir) if f.endswith(".lua") and os.path.isfile(os.path.join(a.module_dir, f)))
        except OSError as e:
            raise CartError(f"cannot read {a.module_dir}: {e.strerror}")
        blobs += [(f, read_file(os.path.join(a.module_dir, f))) for f in files]
    packs = a.type == "data" and bool(blobs)
    if blob_cart:
        a.files = [None, a.files[0]]               # a data cart of blobs has no input file: the blobs are the body
    raw = b"" if blob_cart else read_file(a.files[0])
    try:
        cover = pack_cover.from_picture(a.cover, a.cover_size, a.cover_method, a.cover_crop) if a.cover else b""
    except ValueError as e:
        raise CartError(str(e))
    if a.type == "lua":                            # `-- id:` / `-- name:` at the top of the source (as tiny9 pack reads them), a flag overrides its line
        top = head_fields(raw)
        a.id, a.name = a.id or top.get("id", ""), a.name if a.name is not None else top.get("name")
    if a.name is None:
        ap.error("need --name or a `-- name:` line at the top of the Lua source")
    head, body = build(a.type, a.id or "", a.name, a.target, a.min_engine, not a.no_compress, raw, a.version, blobs, needs, {k: getattr(a, k.replace("-", "_")) for k in TLV_HELP}, not a.no_dict, a.shelf, a.opens, a.file_ext, a.hints, cover, screen_min=bool(a.screen_min), compiled=a.compiled, ranged=a.ranged, block_log2=a.block_kb.bit_length() + 9)
    try:
        with open(a.files[1], "wb") as f:
            f.write(head + body)
    except OSError as e:
        raise CartError(f"cannot write {a.files[1]}: {e.strerror}")
    raw = pack_body(blobs) if packs else raw if not blobs else blob_body(raw, blobs)
    note = "" if packs or len(body) < len(raw) or a.no_compress else "  (stored: deflate did not shrink it)"
    print(f"raw {len(raw)}  body {len(body)}  header {len(head)}  total {len(head) + len(body)} bytes{note}",
          file=sys.stderr)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except CartError as e:
        sys.exit(f"pack.py: {e}")
