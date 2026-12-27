import random
import struct
import subprocess
import sys
import tempfile
import unittest
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import pack

OUT = ROOT / "build" / "aot"
MODULE = bytes.fromhex("0061736d01000000" "010401600000" "030403000000" "0503010001" "0721" "04" "066d656d6f72790200" "04696e697400" "00" "06757064617465" "0001" "0464726177" "0002" "0a0f03" "02000b" "07000340" "0c000b0b" "02000b")
MODULE = MODULE.replace(bytes.fromhex("0a0f03" "02000b" "07000340" "0c000b0b" "02000b"), bytes.fromhex("0a0a03" "02000b" "02000b" "02000b"))    # init, update and draw of the test module return at once, because the launch tests run the module.
ELF = bytes(range(200)) * 3
BIG_ELF = random.Random(9).randbytes(900 * 1024) + bytes(200 * 1024)    # 1100 KB, more than the code pool (768 KB) and the cart file window (448 KB) of an S3 board. Random bytes keep the cart part about as long.


def cart(kind, name, raw, needs=None):
    head, body = pack.build(kind, name, name, "", 1, True, raw, needs=needs)
    return head + body


def doomlike():
    name = b"\x04fill"
    fill = random.Random(5).randbytes(385 * 1024 - len(MODULE) - 8)
    payload = name + fill
    n, leb = len(payload), b""
    while True:
        b, n = n & 0x7F, n >> 7
        leb += bytes([b | (0x80 if n else 0)])
        if not n:
            break
    module = MODULE + b"\x00" + leb + payload
    return pack.aot_cart(cart("wasm", "cart_aot_doom", module, needs=(0, 0, 2100, 0)), random.Random(6).randbytes(705 * 1024), "esp32s3", 2150 * 1024)


class Part(unittest.TestCase):
    def test_round_trip(self):
        plain = cart("wasm", "p", MODULE)
        d = pack.aot_cart(plain, ELF, "esp32s3", 65536)
        h = pack.parse(d)
        self.assertEqual(pack.problems(h), [])
        self.assertEqual(h["raw"], MODULE)
        self.assertEqual(d[h["header_len"]:h["header_len"] + h["body_len"]], plain[pack.parse(plain)["header_len"]:])
        self.assertEqual(h["aots"], [(1, pack.aot_section.ABI, 65536, len(ELF), len(h["part"]), zlib.crc32(h["part"]))])
        self.assertEqual(pack.blocks_raw(h["part"], len(ELF)), ELF)
        self.assertEqual(h["trailing"], 0)
        again = pack.parse(pack.aot_cart(d, ELF[:50], "esp32s3", 70000))
        self.assertEqual([r[3] for r in again["aots"]], [50])
        self.assertEqual(pack.problems(again), [])

    def test_damaged_part(self):
        d = bytearray(pack.aot_cart(cart("wasm", "p", MODULE), ELF, "esp32s3", 65536))
        d[-3] ^= 1
        self.assertIn("machine code part: crc32 mismatch", pack.problems(pack.parse(bytes(d))))

    def test_lua_refused(self):
        with self.assertRaises(pack.CartError):
            pack.aot_cart(cart("lua", "l", b"function _draw() end\n"), ELF, "esp32s3", 65536)

    def test_fixtures(self):
        OUT.mkdir(parents=True, exist_ok=True)
        plain = cart("wasm", "cart_plain", MODULE)
        good = pack.aot_cart(cart("wasm", "cart_aot", MODULE), ELF, "esp32s3", 65536)
        bad = bytearray(good)
        bad[-3] ^= 1
        big = pack.aot_cart(cart("wasm", "cart_aot_big", MODULE), BIG_ELF, "esp32s3", 65536)
        files = {"cart_aot.t9": good, "cart_aot_bad.t9": bytes(bad), "cart_aot_big.t9": big, "cart_plain.t9": plain, "cart_lua.t9": cart("lua", "cart_lua", b"function _draw() end\n"),
                 "cart_aot_other_abi.t9": pack.aot_cart(plain, ELF, "esp32s3", 65536).replace(struct.pack("<BHBH", pack.TLV_AOT, 19, 1, pack.aot_section.ABI), struct.pack("<BHBH", pack.TLV_AOT, 19, 1, pack.aot_section.ABI + 1)),
                 "cart_aot_doom.t9": doomlike(),
                 "elf.bin": ELF, "elf_big.bin": BIG_ELF}
        self.assertGreater(len(pack.parse(big)["part"]), 768 * 1024)
        for name, data in files.items():
            (OUT / name).write_bytes(data)


class ElfFix(unittest.TestCase):
    def image(self, relocs, dyn_addr_gap=0):
        names = b"\0.rela.dyn\0.dynamic\0.shstrtab\0"
        rela = b"".join(struct.pack("<III", o, t, 0) for o, t in relocs)
        dyn = struct.pack("<II", 8, len(rela)) + bytes(8)
        body = bytearray(52) + rela + dyn + names
        o_rela, o_dyn, o_names = 52, 52 + len(rela), 52 + len(rela) + len(dyn)
        o_sh = (len(body) + 3) & ~3
        body += bytes(o_sh - len(body))
        sh = lambda name, typ, flags, addr, off, size: struct.pack("<IIIIIIIIII", name, typ, flags, addr, off, size, 0, 0, 4, 0)
        body += sh(0, 0, 0, 0, 0, 0) + sh(1, 4, 2, o_rela, o_rela, len(rela)) + sh(11, 6, 3, o_dyn + dyn_addr_gap, o_dyn, len(dyn)) + sh(20, 3, 0, 0, o_names, len(names))
        struct.pack_into("<I", body, 0x20, o_sh)
        struct.pack_into("<HHH", body, 0x2E, 40, 4, 3)
        return bytes(body)

    def run_fix(self, data):
        with tempfile.NamedTemporaryFile(suffix=".elf") as f:
            f.write(data); f.flush()
            r = subprocess.run([sys.executable, str(ROOT / "aot" / "elf_fix.py"), f.name], capture_output=True, text=True)
            return r.returncode, r.stderr, Path(f.name).read_bytes()

    def test_none_relocations_removed(self):
        rc, _, out = self.run_fix(self.image([(0x10, 5), (0x14, 5), (0, 0)]))
        self.assertEqual(rc, 0)
        sec = [struct.unpack_from("<IIIIIIIIII", out, struct.unpack_from("<I", out, 0x20)[0] + i * 40) for i in range(4)]
        self.assertEqual(sec[1][5], 24)
        self.assertEqual(struct.unpack_from("<I", out, sec[2][4] + 4)[0], 24)

    def test_section_at_another_address_refused(self):
        rc, err, _ = self.run_fix(self.image([(0x10, 5)], dyn_addr_gap=0x1000))
        self.assertEqual(rc, 1)
        self.assertIn(".dynamic", err)


if __name__ == "__main__":
    unittest.main()
