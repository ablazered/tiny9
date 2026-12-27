#!/usr/bin/env python3
import json
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import board_memory
from board_model import ROOT, BoardError, load_all, load_json
from test_board_gen import Tree, board_gen, rejects


def limits(name):
    return json.loads((ROOT / "boards" / f"{name}.json").read_text())["limits"]


class Arithmetic(unittest.TestCase):
    def test_arena_numbers_are_the_cores(self):
        self.assertEqual(board_memory.arena_need(limits("esp32s3-ls027b7dh01"), 400), 3801088)
        self.assertEqual(board_memory.arena_need(limits("esp32c3-st7567"), 128), 32768)
        self.assertEqual(board_memory.arena_need(limits("esp32-ssd1306"), 128), 29696)

    def test_screen_numbers_are_the_cores(self):
        self.assertEqual(board_memory.screen_need(400, 240), 63808)
        self.assertEqual(board_memory.screen_need(128, 64), 6336)

    def test_every_example_fits_its_chip(self):
        boards, _, _, _ = load_all(ROOT)
        self.assertGreaterEqual(len(boards), 5)


class Memory(unittest.TestCase):
    def test_s3_heap_over_the_psram_is_refused_with_the_numbers(self):
        with Tree() as t:
            t.edit("fx-s3-bare", lambda d: d["limits"].update(heap_kb=1900))
            with self.assertRaises(BoardError) as cm:
                board_gen.generate(t.dir)
        m = str(cm.exception)
        self.assertIn("8 MB of PSRAM", m)
        self.assertIn("heap_kb 1900 is over what a program can get, 1632 KB", m)
        self.assertIn("the engine's area is 1728 KB", m)
        self.assertIn("windows of 4849664 B", m)
        self.assertIn("256 KB reserve", m)

    def test_the_psram_layout_adds_up(self):
        chip = json.loads((ROOT / "boards" / "chips" / "esp32s3.json").read_text())
        board = json.loads((ROOT / "boards" / "esp32s3-ls027b7dh01.json").read_text())
        area, heap = board_memory.psram_heap_max(board, chip, 400)
        self.assertEqual(area, (8 * 1024 - 1408 - 64 - 3712 - 256) * 1024)
        self.assertEqual(heap, area - 64 * 1024 - 16 * 1024 - 16 * 1024)
        self.assertEqual(board_memory.psram_reserve(board["limits"], chip), 256 * 1024)       # Must match T9_PSRAM_RESERVE_KB in firmware/t9/main/t9mem.c.

    def test_every_psram_board_promises_the_same_heap_within_a_page_of_the_model(self):
        """The promised heap_kb leaves room for one more 64 KB page of firmware image, because a release never lowers heap_kb."""
        boards, chips, panels, _ = load_all(ROOT)
        s3 = [b for b in boards if b["hardware"].get("psram")]
        self.assertGreaterEqual(len(s3), 4)
        self.assertEqual({b["limits"]["heap_kb"] for b in s3}, {2624})
        for b in s3:
            w = max(v.get("w", panels[v["panel"]]["w"]) for v in b["hardware"]["panels"])
            most = board_memory.psram_heap_max(b, chips[b["chip"]], w)[1] // 1024
            self.assertLessEqual(b["limits"]["heap_kb"], most, b["id"])
            self.assertGreater(b["limits"]["heap_kb"], most - 64, b["id"])

    def test_s3_heap_that_fits(self):
        with Tree() as t:
            t.edit("fx-s3-bare", lambda d: d["limits"].update(heap_kb=1600))
            board_gen.generate(t.dir)

    def test_a_lease_that_leaves_no_room_in_the_heap_is_refused(self):
        rejects(self, "fx-c3", lambda d: d["limits"].update(heap_kb=46), "gridview leases")

    def test_the_leases_of_a_psram_board(self):
        boards, chips, panels, _ = load_all(ROOT)
        for b in boards:
            if not b["hardware"].get("psram"):
                continue
            w = max(v.get("w", panels[v["panel"]]["w"]) for v in b["hardware"]["panels"])
            lim = b["limits"]
            leases = board_memory.leases(lim, w)
            self.assertEqual(leases["particles"], 1024 * 36, b["id"])
        self.assertEqual(board_memory.leases(dict(boards[0]["limits"], heap_kb=56), 400)["particles"], 64 * 36)

    def test_classic_esp32_arena_over_the_free_heap(self):
        rejects(self, "fx-esp32", lambda d: d["limits"].update(body_kb=60), "free internal heap of esp32")

    def test_c3_over_the_free_heap(self):
        rejects(self, "fx-c3", lambda d: d["limits"].update(heap_kb=196, body_kb=1024), "free internal heap of esp32c3")

    def test_chip_without_free_kb(self):
        with Tree() as t:
            p = t.dir / "boards" / "chips" / "esp32.json"
            c = json.loads(p.read_text())
            del c["free_kb"]
            p.write_text(json.dumps(c))
            with self.assertRaises(BoardError) as cm:
                board_gen.generate(t.dir)
        self.assertIn("free_kb", str(cm.exception))


class Measured(unittest.TestCase):
    QEMU = {   # Free heap: at app_main, after t9_saves_init, at engine block allocation, with shell running. Last: IDF heap use above core count (per mille).
        "esp32c3-st7567": (224552, 198744, 181208, 128976, 12),
        "esp32-ssd1306": (207400, 187704, 170168, 118392, 9),
    }
    POOL_KB = {"esp32c3-st7567": 16, "esp32-ssd1306": 16}

    def board(self, name):
        b = json.loads((ROOT / "boards" / f"{name}.json").read_text())
        return b, json.loads((ROOT / "boards" / "chips" / f"{b['chip']}.json").read_text())

    def test_each_part_covers_what_the_firmware_took(self):
        for name, (start, saved, block_at, shell, overhead_pm) in self.QEMU.items():
            b, chip = self.board(name)
            lim = b["limits"]
            self.assertLessEqual(chip["free_kb"] * 1024, start, name)
            self.assertGreaterEqual(board_memory.saves_need(lim), start - saved, name)
            self.assertLess(board_memory.saves_need(lim) - (start - saved), 512, name)
            self.assertGreaterEqual(board_memory.CARTS_BYTES, saved - block_at, name)
            self.assertLessEqual(board_memory.free_at_block(lim, chip), block_at, name)
            after = block_at - board_memory.arena_need(limits(name) | {"pool_kb": self.POOL_KB[name]}, 128) - 4 - shell
            kept = board_memory.after_block(lim, chip) + board_memory.CATALOG_BYTES
            self.assertGreaterEqual(kept, after, name)
            self.assertLess(kept - after, board_memory.DRIVERS, name)
            self.assertGreaterEqual(board_memory.HEAP_OVERHEAD_PM, overhead_pm, name)

    def test_the_promise_holds_on_the_measured_heap(self):
        for name, (_, _, _, shell, overhead_pm) in self.QEMU.items():
            b, chip = self.board(name)
            grown = (b["limits"]["pool_kb"] - self.POOL_KB[name]) * 1024
            cost = b["limits"]["heap_kb"] * 1024 * (1000 + overhead_pm) // 1000
            self.assertGreaterEqual(shell + board_memory.CATALOG_BYTES - grown - cost, board_memory.RESERVE, name)
            self.assertLessEqual(b["limits"]["heap_kb"], internal_max_kb(b, chip), name)

    def test_the_column_worker_follows_board_emit(self):
        import board_emit
        self.assertEqual(board_memory.COLS_MIN_HEAP_KB, board_emit.COLS_MIN_HEAP_KB)


def internal_max_kb(b, chip):
    return board_memory.internal_heap_max(b["limits"], chip, 128) // 1024


class Hostile(unittest.TestCase):
    def read(self, text):
        with tempfile.NamedTemporaryFile("w", suffix=".json", delete=False) as f:
            f.write(text)
        try:
            return load_json(f.name)
        finally:
            Path(f.name).unlink()

    def test_nan_and_infinity(self):
        for bad in ("NaN", "Infinity", "-Infinity"):
            with self.assertRaises(BoardError):
                self.read('{"limits": {"heap_kb": %s}}' % bad)

    def test_duplicate_key(self):
        with self.assertRaises(BoardError) as cm:
            self.read('{"id": "a", "id": "b"}')
        self.assertIn("duplicate key", str(cm.exception))

    def test_bus_clock_out_of_range(self):
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["panels"][0]["bus"].update(hz=1), "bus.hz")
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["panels"][0]["bus"].update(hz=900_000_000), "bus.hz")

    def test_refresh_cap_out_of_range(self):
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["panels"][0]["bus"].update(max_refresh_hz=100000), "max_refresh_hz")


if __name__ == "__main__":
    unittest.main()
