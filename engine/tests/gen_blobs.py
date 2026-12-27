#!/usr/bin/env python3
"""Usage: gen_blobs.py OUTDIR
Writes test cartridges for tests/test_blobs.c, including broken blob tables that tc_cart_blobs must refuse."""
import os
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tools"))
import pack  # noqa: E402

out = sys.argv[1]
os.makedirs(out, exist_ok=True)


def read(path):
    with open(path, "rb") as f:
        return f.read()


def write(name, data):
    with open(os.path.join(out, name), "wb") as f:
        f.write(data)


def cart(name, code, blobs, cart_id="blob"):
    head, body = pack.build("lua", cart_id, "Blob test", "", 1, True, code, None, blobs)
    write(name, head + body)


seq = bytes(i % 256 for i in range(1024))
ints = struct.pack("<iHf", -123456, 65535, 1.5) + b"abc\0" + struct.pack(">h", -2)
blobs = [("seq", seq), ("ints", ints), ("za", b"abc"), ("zb", b"xy\0z")]
write("blob_seq.bin", seq)
checks = read(os.path.join(HERE, "blob_checks.lua"))
cart("blob_v2.t9", checks + b"\nfunction _init() blob_checks() ok = true end function _draw() if ok then pset(0, 0, 7) end end\n", blobs)

parts = [("util.lua", b"counter = (counter or 0) + 1\nreturn {add = function(a, b) return a + b end, name = ...}\n"),
         ("sub.mod.lua", b"local u = require('util')\nreturn {x = u.add(3, 4)}\n"),
         ("noret.lua", b"loaded_noret = (loaded_noret or 0) + 1\n")]
main = (b"function _init()\n  local u = require('util')\n  local m = require('sub.mod')\n  local ok = u.add(2, 3) == 5 and u.name == 'util' and require('util') == u and counter == 1\n"
        b"  ok = ok and m.x == 7 and require('noret') == true and require('noret') == true and loaded_noret == 1\n"
        b"  ok = ok and type(require('nosuch')) == 'table' and require('math') == math\n  good = ok\nend\nfunction _update() end function _draw() if good then pset(0, 0, 7) end end\n")
cart("parts.t9", main, parts, cart_id="parts")

song = struct.pack("<HBBBBH", 100, 0, 255, 0, 0, 1760) + struct.pack("<HBBBBH", 2000, 16, 0, 0, 0, 0)
cart("stream.t9", b"function _init() music_begin(120, 0) local r = music_stream(data('song')) music_go() good = r == 0 and music_playing() end\n"
     b"function _update() end function _draw() if good then pset(0, 0, 7) end end\n", [("song", song)], cart_id="stream")

big = bytes((i * 31 + i // 251) % 256 for i in range(1 << 20))
cart("blob_big.t9", read(os.path.join(HERE, "blob_big.lua")), [("big", big), ("small", b"tail")], cart_id="blobbig")

many = [("m%03d" % i, bytes([i % 256, 1])) for i in range(254)] + [("n" * 255, b"long")]
cart("blob_many.t9", b"x = 1\n", many, cart_id="blobmany")

def table(entries, code=b"x=1", count=None, version=1, code_len=None):
    t = struct.pack("<BBI", version, len(entries) if count is None else count, len(code) if code_len is None else code_len)
    for n, off, ln in entries:
        t += bytes([len(n)]) + n + struct.pack("<II", off, ln)
    return t


def bad(name, raw):
    head, body = pack.build("lua", "bad", "Bad table", "", 1, True, raw)
    head = bytearray(head)
    head[6] |= pack.FLAG_BLOBS
    head[pack.CRC_OFFSET:pack.CRC_OFFSET + 4] = bytes(4)
    head[pack.CRC_OFFSET:pack.CRC_OFFSET + 4] = struct.pack("<I", zlib.crc32(raw, zlib.crc32(bytes(head))))
    write(name, bytes(head) + body)


def good(entries, data=b"A" * 40, code=b"x=1", **kw):
    t = table([(n, o + 0, l) for n, o, l in entries], code, **kw)
    return t + code + data


base = len(table([(b"a", 0, 0), (b"b", 0, 0)])) + 3
bad("blob_bad_overlap.t9", good([(b"a", base, 10), (b"b", base + 9, 10)]))
bad("blob_bad_range.t9", good([(b"a", base, 41)]))
bad("blob_bad_in_code.t9", good([(b"a", base - 1, 4), (b"b", base + 4, 4)]))
bad("blob_bad_same_name.t9", good([(b"a", base, 4), (b"a", base + 4, 4)]))
bad("blob_bad_count0.t9", table([]) + b"x=1" + b"A" * 8)
bad("blob_bad_count.t9", good([(b"a", base, 4), (b"b", base + 4, 4)], count=3))
bad("blob_bad_name.t9", good([(b"a b", base + 1, 4), (b"b", base + 5, 4)]))
bad("blob_bad_empty.t9", good([(b"a", base, 0), (b"b", base, 4)]))
bad("blob_bad_code.t9", good([(b"a", base, 4), (b"b", base + 4, 4)], code_len=1000))
bad("blob_bad_version.t9", good([(b"a", base, 4), (b"b", base + 4, 4)], version=2))
bad("blob_bad_entry_cut.t9", table([(b"a", base, 4)])[:-3])
good_two = good([(b"a", base, 4), (b"b", base + 4, 4)])
head, body = pack.build("wasm", "w", "Wasm blobs", "", 1, False, b"\0asm\1\0\0\0")
head = bytearray(head)
head[6] |= pack.FLAG_BLOBS
head[pack.CRC_OFFSET:pack.CRC_OFFSET + 4] = bytes(4)
head[pack.CRC_OFFSET:pack.CRC_OFFSET + 4] = struct.pack("<I", zlib.crc32(body, zlib.crc32(bytes(head))))
write("blob_flag_wasm.t9", bytes(head) + body)
bad("blob_ok_two.t9", good_two)
cart("blob_huge.t9", b"x = 1\n", [("huge", bytes(5 << 20))], cart_id="blobhuge")
