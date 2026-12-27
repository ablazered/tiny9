#!/usr/bin/env python3
import json
import subprocess
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from test_board_gen import FIXTURES, ROOT, fixture_out


class Wire(unittest.TestCase):
    def test_wire_numbers(self):
        cat = {v["variant"]: v for v in json.loads((fixture_out() / "catalog.json").read_text())["variants"]}
        us = lambda v: v["panel_frame_bytes"] * v["bus_bits"] * 1_000_000 / v["bus_hz"]
        self.assertEqual(cat["fx-ls027b7dh01"]["panel_frame_bytes"], 12482)
        self.assertEqual(cat["fx-ls027b7dh01"]["panel_row_bytes"], 52)
        self.assertAlmostEqual(us(cat["fx-ls027b7dh01"]) / 1000, 24.964, places=3)
        self.assertEqual(cat["fx-ls027b7dh01"]["max_refresh_hz"], 30)
        self.assertEqual(cat["fx-st7305"]["panel_frame_bytes"], 8071)
        self.assertAlmostEqual(us(cat["fx-st7305"]) / 1000, 1.957, places=3)
        self.assertEqual(cat["fx-st7305"]["max_refresh_hz"], 51)
        self.assertEqual(cat["fx-st7305"]["panel_row_bytes"], 0)
        self.assertEqual(cat["fx-c3"]["panel_frame_bytes"], 1024)
        self.assertAlmostEqual(us(cat["fx-c3"]) / 1000, 2.048, places=3)
        self.assertEqual(cat["fx-esp32"]["bus_bits"], 9)
        self.assertAlmostEqual(us(cat["fx-esp32"]) / 1000, 23.04, places=2)
        self.assertEqual(cat["fx-esp32"]["panel_dma"], 0)
        self.assertEqual(cat["fx-s3-bare"]["bus_hz"], 0)
        self.assertEqual(cat["fx-s3-bare"]["max_refresh_hz"], 0)

    def test_color_panel_numbers(self):
        cat = {v["variant"]: v for v in json.loads((ROOT / "boards" / "generated" / "catalog.json").read_text())["variants"]}
        v = cat["esp32s3-axs15231b-480x320"]
        self.assertEqual((v["w"], v["h"], v["color"], v["bus_bits"], v["panel_dma"]), (480, 320, 1, 2, 1))
        self.assertEqual(v["panel_frame_bytes"], 480 * 320 * 2 + 31 * 16)
        self.assertAlmostEqual(v["panel_frame_bytes"] * v["bus_bits"] * 1000 / v["bus_hz"], 15.385, places=3)
        self.assertEqual((v["conv_us"], v["max_refresh_hz"]), (19200 * 180 // 1000, 60))
        self.assertTrue(all(o["conv_us"] == 0 and o["color"] == 0 for k, o in cat.items() if o["panel"] != "axs15231b-35"))

    def test_variants_of_one_board_file(self):
        r = subprocess.run([sys.executable, str(ROOT / "boards/tools/board_gen.py"), "--variants", str(FIXTURES / "fx-two-panels.json")], capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stderr)
        got = json.loads(r.stdout)["variants"]
        every = json.loads((fixture_out() / "catalog.json").read_text())["variants"]
        self.assertEqual(got, [v for v in every if v["board"] == "fx-two-panels"])
        bad = subprocess.run([sys.executable, str(ROOT / "boards/tools/board_gen.py"), "--variants", str(ROOT / "boards/chips/esp32.json")], capture_output=True, text=True)
        self.assertNotEqual(bad.returncode, 0)

    def test_build_limits_and_arena_mode(self):
        out = fixture_out()
        pro = (out / "fx-two-panels" / "t9_board.h").read_text()
        self.assertIn("#define TC_BOARD_MAX_SCREEN 63808u", pro)
        self.assertNotIn("TC_BOARD_MAX_W", pro)
        self.assertNotIn("TC_ARENA_HOST", pro)
        t3 = (out / "fx-esp32" / "t9_board.h").read_text()
        self.assertIn("#define TC_ARENA_HOST 1", t3)
        self.assertIn("#define TC_BOARD_MAX_POOL 8192u", t3)
        self.assertIn("#define TC_BOARD_MAX_FILE 4096u", t3)
        self.assertIn("#define T9_RECEIVER 1", pro)
        self.assertNotIn("#define T9_RECEIVER", t3)
        self.assertIn("no Wi-Fi receive on this board", t3)
        cat = (ROOT / "boards" / "generated" / "t9_catalog.h").read_text()
        self.assertNotIn("TC_ARENA_HOST", cat)
        self.assertRegex(cat, r'tc_catalog\[\] __attribute__\(\(unused\)\) = \{\n    \{ "esp32s3-ls027b7dh01-400x240"')
        self.assertIn("#define TC_ARENA_HOST", (ROOT / "boards" / "generated" / "esp32-ssd1306" / "t9_board.h").read_text())


if __name__ == "__main__":
    unittest.main()
