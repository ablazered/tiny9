#!/usr/bin/env python3
"""Pack the test carts for tests/test_cover.c.

Usage: gen_cover.py OUTDIR"""
import pathlib
import struct
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent / "tools"))
import pack
import pack_cover

out = pathlib.Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)
IDLE = b"function _update() end function _draw() cls() end\n"
PROBE = b"""function _init()
  local rows = {}
  for i = 0, sys_count() - 1 do
    local w, h = sys_cover(i, 2)
    local ink, clear = 0, 0
    if w then for y = 0, h - 1 do for x = 0, w - 1 do local v = sget(x, y) if v == 7 then ink = ink + 1 elseif v == 0 then clear = clear + 1 end end end end
    rows[#rows + 1] = string.pack("<s1i4i4i4i4", sys_text(i, SYS_KEY), w or -1, h or -1, ink, clear)
  end
  save_put(0, string.pack("<I2", #rows) .. table.concat(rows))
  -- scaling: the 8x8 test picture at several sizes (w, h asked, w, h got, ink), what sys_text says of the shelf and the extensions, the language
  local extra = {}
  for i = 0, sys_count() - 1 do
    if sys_text(i, SYS_ID) == "covblocks" then
      for _, s in ipairs({ {4, 4}, {2, 2}, {1, 1}, {16, 16}, {4, 0}, {0, 4}, {3, 5}, {401, 10}, {0, 0}, {10, 241}, {-1, 4} }) do
        local w, h = sys_cover(i, 2, s[1], s[2])
        local ink = 0
        if w then for y = 0, h - 1 do for x = 0, w - 1 do if sget(x, y) == 7 then ink = ink + 1 end end end end
        extra[#extra + 1] = string.pack("<i4i4i4i4i4", s[1], s[2], w or -1, h or -1, ink)
      end
      local bad_slot = sys_cover(i, 4)
      extra[#extra + 1] = string.pack("<i4", bad_slot == nil and 1 or 0)
    end
  end
  local shelf, opens, none = "?", "?", "?"
  for i = 0, sys_count() - 1 do
    local id = sys_text(i, SYS_ID)
    if id == "covshelf" then shelf = sys_text(i, SYS_SHELF) elseif id == "covwasm" then opens = sys_text(i, SYS_OPENS) elseif id == "covnone" then none = sys_text(i, SYS_SHELF) .. "|" .. sys_text(i, SYS_OPENS) end
  end
  save_put(4096, string.pack("<s1s1s1s1", lang(), shelf, opens, none) .. table.concat(extra))
end
function _update() end function _draw() end
"""


def bits(w, h):          # The formula must match the one in test_cover.c.
    stride = (w + 7) // 8
    rows = bytearray(stride * h)
    for y in range(h):
        for x in range(w):
            if (x * 7 + y * 13) % 5 < 2:
                rows[y * stride + x // 8] |= 0x80 >> (x % 8)
    return bytes(rows)


# One byte per row, the top bit is the leftmost pixel. Ink pixels per quadrant: 16, 4, 8, 0.
BLOCKS = bytes([0xFA, 0xF0, 0xFA, 0xF0, 0xA0, 0xA0, 0xA0, 0xA0])


def cart(name, kind, ident, raw, cover=b"", shelf="", opens=""):
    head, body = pack.build(kind, "" if kind == "data" else ident, name, ident if kind == "data" else "", 1, True, raw, cover=cover, shelf=shelf, opens=opens)
    (out / f"{name}.t9").write_bytes(head + body)


def record(w, h, payload_len=None):
    n = 4 + (w + 7) // 8 * h if payload_len is None else payload_len
    return struct.pack("<BHHH", pack_cover.TLV_COVER, n, w, h) + bytes(max(0, n - 4))


cart("cov_prog", "lua", "covprog", IDLE, pack_cover.record(232, 139, bits(232, 139)))
cart("cov_max", "lua", "covmax", IDLE, pack_cover.record(400, 240, bits(400, 240)))
cart("cov_tiny", "lua", "covtiny", IDLE, pack_cover.record(1, 1, b"\x80"))
cart("cov_data", "data", "covprog", b"D", pack_cover.record(13, 5, bits(13, 5)))
cart("cov_none", "lua", "covnone", IDLE)
cart("cov_blocks", "lua", "covblocks", IDLE, pack_cover.record(8, 8, BLOCKS))
cart("cov_shelf", "lua", "covshelf", IDLE, shelf="\u041a\u043b\u0430\u0441\u0441\u0438\u043a\u0430 DOS")
cart("cov_wasm", "wasm", "covwasm", b"\0asm\1\0\0\0", opens="gb gbc")
cart("cov_probe", "lua", "launcher", PROBE)
good = pack_cover.record(8, 8, bits(8, 8))
for name, rec in (("w401", record(401, 10)), ("h241", record(10, 241)), ("w0", record(0, 10, 4)), ("h0", record(10, 0, 4)), ("short", record(16, 16, 4 + 31)), ("long", record(16, 16, 4 + 33)),
                  ("tiny_payload", struct.pack("<BHH", pack_cover.TLV_COVER, 2, 5)), ("twice", good + good)):
    cart("cov_bad_" + name, "lua", "covbad", IDLE, rec)
