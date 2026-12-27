#!/usr/bin/env python3
import binascii
import csv
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(HERE))
import carts


def cart(body=b"body", extra=b""):
    hl = 27 + len(extra)
    head = b"TCRT" + bytes([1, 2]) + bytes(4) + struct.pack("<H", hl) + bytes(hl - 12)
    return head[:10] + struct.pack("<H", hl) + head[12:] + extra + body


def read_image(img):
    assert img[:8] == b"T9CARTS1"
    count, dcrc = struct.unpack_from("<II", img, 8)
    ent = img[16:16 + 56 * count]
    assert binascii.crc32(ent) & 0xFFFFFFFF == dcrc
    out = {}
    for i in range(count):
        key, off, n, crc, zero = struct.unpack_from("<40sIIII", ent, i * 56)
        data = img[off:off + n]
        assert off % 4 == 0 and off >= 16384 and binascii.crc32(data) & 0xFFFFFFFF == crc and zero == 0
        out[key.rstrip(b"\0").decode()] = data
    return out


class Image(unittest.TestCase):
    def test_round_trip(self):
        items = [("launcher", cart(b"x" * 1001)), ("snake", cart(b"y")), ("a-b_c.1", cart(b"", b"\x01\x02\x00\xff\xfe"))]
        img = carts.build_image(items)
        self.assertEqual(read_image(img), dict(items))
        self.assertEqual(len(img) % 4, 0)

    def test_directory_is_a_fixed_size(self):
        self.assertEqual(len(carts.build_image([])), 16384)
        self.assertEqual(carts.build_image([("k", cart())])[16384:16384 + 4], b"TCRT")

    def test_refusals(self):
        bad = [([("a", cart()), ("a", cart())], "twice"), ([("a", b"nope" * 20)], "not a cartridge"), ([("a b", cart())], "key"), ([("", cart())], "key"),
               ([("k" * 40, cart())], "key"), ([("é", cart())], "key"), ([("a", cart()[:10] + struct.pack("<H", 5000) + cart()[12:])], "header length"),
               ([(f"k{i}", cart()) for i in range(carts.MAX_ENTRIES + 1)], "at most")]
        for items, text in bad:
            with self.assertRaises(ValueError) as cm:
                carts.build_image(items)
            self.assertIn(text, str(cm.exception))
        carts.build_image([("k" * 39, cart())])
        carts.build_image([(f"k{i}", cart()) for i in range(carts.MAX_ENTRIES)])

    def test_flipped_bit_is_found_by_the_crc(self):
        img = bytearray(carts.build_image([("k", cart(b"abc"))]))
        img[16384 + 29] ^= 1
        with self.assertRaises(AssertionError):
            read_image(bytes(img))


def program(opens):
    extra = struct.pack("<BH", 9, len(opens)) + opens.encode()
    strings = b"\x04Emu!" + b"\x00" + b"\x03emu"
    hl = 24 + len(strings) + len(extra)
    return b"TCRT" + bytes([1, 1, 0, 0, 1, 0]) + struct.pack("<HIII", hl, 4, 4, 0) + strings + extra + b"body"


class UserFiles(unittest.TestCase):
    def test_opens_record_is_read(self):
        self.assertEqual(carts.opens_of(program("gb gbc")), ("emu", ["gb", "gbc"]))
        self.assertIsNone(carts.opens_of(cart()))
        self.assertIsNone(carts.opens_of(b"not a cart"))

    def test_a_file_becomes_a_data_cart_for_the_program_that_opens_it(self):
        out = carts.wrap_file("dir/My Game.GBC", b"ROMBYTES", [("other", ["tap"]), ("emu", ["gb", "gbc"])])
        sys.path.insert(0, str(HERE.parent.parent / "engine" / "tools"))
        import pack
        h = pack.parse(out)
        self.assertEqual((h["type"], h["strings"][0], h["strings"][1], h["files"]), (3, b"My Game", b"emu", [b"gbc"]))
        self.assertEqual(pack.problems(h), [])

    def test_no_program_opens_it(self):
        with self.assertRaises(ValueError):
            carts.wrap_file("x.zzz", b"1", [("emu", ["gb"])])

    def test_command_line_wraps_files_next_to_their_program(self):
        with tempfile.TemporaryDirectory() as d:
            (Path(d) / "emu.t9").write_bytes(program("gb"))
            (Path(d) / "tetris.gb").write_bytes(b"ROM" * 100)
            img = Path(d) / "c.img"
            r = subprocess.run([sys.executable, str(HERE / "carts.py"), "--offset", "0x1000", "--size", "0x100000", "--image-only", str(img), f"emu={d}/emu.t9", f"tetris={d}/tetris.gb"], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr)
            self.assertEqual(sorted(read_image(img.read_bytes())), ["emu", "tetris"])
            r = subprocess.run([sys.executable, str(HERE / "carts.py"), "--offset", "0x1000", "--size", "0x100000", "--image-only", str(img), f"tetris={d}/tetris.gb"], capture_output=True, text=True)
            self.assertEqual(r.returncode, 2)
            self.assertIn("opens", r.stderr)


def table_row(csv_name, name):
    with open(HERE / csv_name, newline="") as f:
        rows = [[c.strip() for c in r] for r in csv.reader(line for line in f if not line.startswith("#"))]
    row = next(r for r in rows if r and r[0] == name)
    return int(row[3], 16), int(row[4], 16)


class Partitions(unittest.TestCase):
    def test_csv(self):
        for table, name in (("partitions-16mb.csv", "carts"), ("partitions-16mb.csv", "hib"), ("partitions-16mb.csv", "rx"), ("partitions-4mb.csv", "settings"), ("partitions-8mb.csv", "carts")):
            self.assertEqual(carts.partition_of(HERE / table, name), table_row(table, name), f"{table} {name}")
        with self.assertRaises(ValueError):
            carts.partition_of(HERE / "partitions-4mb.csv", "missing")
        with self.assertRaises(ValueError):
            carts.partition_of(HERE / "partitions-4mb.csv", "rx")

    def test_binary_table(self):
        entry = lambda name, off, size: b"\xaa\x50" + struct.pack("<BBII", 1, 0x42, off, size) + name.encode().ljust(16, b"\0") + bytes(4)
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / "pt.bin"
            p.write_bytes(entry("nvs", 0x9000, 0x6000) + entry("carts", 0x123000, 0x45000) + b"\xff" * 32)
            self.assertEqual(carts.partition_of(p, "carts"), (0x123000, 0x45000))

    def test_size_units(self):
        self.assertEqual(carts.size_of("1M"), 1048576)
        self.assertEqual(carts.size_of("24K"), 24576)
        self.assertEqual(carts.size_of("0x8000"), 0x8000)


class Command(unittest.TestCase):
    def run_cli(self, *args, cwd):
        return subprocess.run([sys.executable, str(HERE / "carts.py"), *args], capture_output=True, text=True, cwd=cwd)

    def test_dry_run_prints_the_esptool_command_for_the_partition_offset(self):
        with tempfile.TemporaryDirectory() as d:
            (Path(d) / "a.t9").write_bytes(cart())
            r = self.run_cli("--partition-table", str(HERE / "partitions-16mb.csv"), "--port", "/dev/null", "--dry-run", "launcher=a.t9", cwd=d)
            self.assertEqual(r.returncode, 0, r.stderr)
            off = table_row("partitions-16mb.csv", "carts")[0]
            self.assertIn(f"write_flash {off:#x} carts-{off:x}.img", r.stdout)
            self.assertIn("--port /dev/null", r.stdout)

    def test_image_too_big_for_the_partition_is_refused(self):
        with tempfile.TemporaryDirectory() as d:
            (Path(d) / "a.t9").write_bytes(cart(b"z" * 40000))
            r = self.run_cli("--offset", "0x1000", "--size", "0x8000", "--dry-run", "launcher=a.t9", cwd=d)
            self.assertEqual(r.returncode, 2)
            self.assertIn("holds", r.stderr)

    def test_image_only_writes_a_file_and_no_command(self):
        with tempfile.TemporaryDirectory() as d:
            (Path(d) / "a.t9").write_bytes(cart())
            r = self.run_cli("--image-only", "out.img", "launcher=a.t9", cwd=d)
            self.assertEqual(r.returncode, 0, r.stderr)
            self.assertEqual(read_image((Path(d) / "out.img").read_bytes())["launcher"], cart())

    def test_missing_target_is_refused(self):
        with tempfile.TemporaryDirectory() as d:
            (Path(d) / "a.t9").write_bytes(cart())
            r = self.run_cli("launcher=a.t9", cwd=d)
            self.assertEqual(r.returncode, 2)
            self.assertIn("--partition-table", r.stderr)


if __name__ == "__main__":
    unittest.main()
