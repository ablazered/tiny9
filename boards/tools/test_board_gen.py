#!/usr/bin/env python3
import copy
import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import board_emit
import board_gen
import board_memory
from board_model import ROOT, BoardError

SCRATCH = ROOT / "boards" / "tools" / "tests" / "build"
FIXTURES = ROOT / "boards" / "tools" / "tests" / "boards"
_fx = {}


def fixture_out():
    if not _fx:
        _fx["tmp"] = Path(tempfile.mkdtemp(dir=SCRATCH if SCRATCH.exists() else None, prefix="bg-fx-"))
        t = Tree().__enter__()
        board_gen.main(["--root", str(t.dir), "--out", str(_fx["tmp"])])
        _fx["tree"] = t
    return _fx["tmp"]

def _zig_python():
    venv = Path(__file__).resolve().parents[2] / ".venv/bin/python"
    return os.environ.get("PY") or (str(venv) if venv.exists() else sys.executable)


_host_cc = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
CC = [_host_cc] if _host_cc else [_zig_python(), "-m", "ziglang", "cc"]


class Tree:
    def __enter__(self):
        SCRATCH.mkdir(exist_ok=True)
        self.dir = Path(tempfile.mkdtemp(dir=SCRATCH, prefix="bg-"))
        shutil.copytree(FIXTURES, self.dir / "boards", ignore=shutil.ignore_patterns("generated"))
        shutil.copytree(ROOT / "boards" / "chips", self.dir / "boards" / "chips")
        for name in ("panels.json", "colors.json"):
            shutil.copy(ROOT / "boards" / name, self.dir / "boards" / name)
        return self

    def __exit__(self, *a):
        shutil.rmtree(self.dir)

    def edit(self, board, fn):
        p = self.dir / "boards" / f"{board}.json"
        d = json.loads(p.read_text())
        fn(d)
        p.write_text(json.dumps(d))
        return self


def rejects(case, board, fn, text):
    with Tree() as t:
        t.edit(board, fn)
        with case.assertRaises(BoardError) as cm:
            board_gen.generate(t.dir)
        case.assertIn(text, str(cm.exception))


class Generated(unittest.TestCase):
    def test_checked_in_files_are_current(self):
        self.assertEqual(board_gen.main(["--check"]), 0)

    def test_stale_file_is_found(self):
        with Tree() as t:
            files, _ = board_gen.generate(t.dir)
            out = t.dir / "out"
            self.assertEqual(board_gen.main(["--root", str(t.dir), "--out", str(out)]), 0)
            self.assertEqual(board_gen.main(["--root", str(t.dir), "--out", str(out), "--check"]), 0)
            (out / "fx-two-panels" / "t9_pins.h").write_text("edited\n")
            self.assertEqual(board_gen.main(["--root", str(t.dir), "--out", str(out), "--check"]), 1)

    def test_headers_compile(self):
        for out in (ROOT / "boards" / "generated", fixture_out()):
            for b in sorted(p.name for p in out.iterdir() if p.is_dir()):
                self.compiles(out, b)

    def compiles(self, out, b):
        if True:
            src = f'#include "{b}/t9_board.h"\n#include "{b}/t9_pins.h"\n#define X(n, p) {{ #n, p }},\nstatic const struct {{ const char *n; int p; }} btn[] = {{ T9_BTN_LIST(X) }};\nint main(void) {{ return T9_NPANELS + btn[0].p + t9_panels[0].w + t9_boards_{b.replace('-', '_')}[0].w; }}\n'
            with tempfile.TemporaryDirectory() as tmp:   # Use a real output file: with -o /dev/null, zig cc writes "-.o" into the current directory
                r = subprocess.run([*CC, "-std=c11", "-Wall", "-Wextra", "-Werror", "-I", str(out), "-x", "c", "-", "-c", "-o", f"{tmp}/board.o"], input=src, text=True, capture_output=True)
            self.assertEqual(r.returncode, 0, f"{b}: {r.stderr}")

    def test_panel_pins_come_through(self):
        pins = (fixture_out() / "fx-two-panels" / "t9_pins.h").read_text()
        self.assertIn('{ "fx-ls027b7dh01", "ls027b7dh01", 400, 240, 1, 4000000, 0, 1, 0, 0, 12, 11, 10, -1, -1, 9, -1, -1, -1, -1, -1, -1, -1, -1, -1, 5000, 10 }', pins)
        self.assertIn("#define T9_PANEL_SELECT_GPIO 21", pins)


    def test_an_emulated_chip_gives_the_model_and_the_free_heap(self):
        def as_c3(d):
            d["emulates"], d["hardware"]["psram"] = "esp32c3", None
            d["limits"].update(heap_kb=98, pool_kb=16, file_max_kb=4, body_kb=4, save_kb=4, wasm=False, modem=False)
            d["hardware"]["panels"][0].update(w=128, h=64)
        with Tree() as t:
            t.edit("fx-s3-bare", as_c3)
            files, _ = board_gen.generate(t.dir)
        c3 = json.loads((ROOT / "boards/chips/esp32c3.json").read_text())
        sdk, hdr = files["fx-s3-bare/sdkconfig.board"], files["fx-s3-bare/t9_board.h"]
        self.assertIn('CONFIG_IDF_TARGET="esp32s3"', sdk)
        self.assertIn("CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ_160=y", sdk)
        self.assertIn("CONFIG_FREERTOS_UNICORE=y", sdk)
        self.assertIn(f"#define T9_EMULATE_FREE_KB {board_memory.free_at_block(dict(save_kb=4), c3) // 1024} ", hdr)
        self.assertIn('"esp32c3", "null"', hdr)
        self.assertIn("0, 0, 0, 1, { " + ", ".join(str(n) for n in c3["ns"]) + " }", hdr)

    def test_an_emulated_chip_needs_a_board_without_psram(self):
        rejects(self, "fx-s3-bare", lambda d: d.update(emulates="esp32c3"), "only a chip without PSRAM")
        rejects(self, "fx-s3-bare", lambda d: d.update(emulates="esp32c9"), "emulates: unknown chip")

    def test_names_are_escaped_in_c_strings(self):
        with Tree() as t:
            t.edit("fx-two-panels", lambda d: d["hardware"]["panels"][0].update(name='Wide "Panel" \\'))
            files, _ = board_gen.generate(t.dir)
        self.assertIn(r'"Wide \"Panel\" \\"', files["fx-two-panels/t9_board.h"])

    def test_the_shell_follows_the_heap_against_the_launcher_need(self):
        with Tree() as t:
            files, _ = board_gen.generate(t.dir)
        vs = json.loads(files["catalog.json"])["variants"]
        self.assertEqual({v["shell"] for v in vs}, {0, 1})
        for v in vs:
            self.assertEqual(v["shell"], int(v["heap"] < board_emit.LUA_LAUNCHER_HEAP_KB * 1024), v["variant"])

    def test_allowed_strapping_pin_warns(self):
        with Tree() as t:
            _, warn = board_gen.generate(t.dir)
        self.assertTrue(any("GPIO15 is a strapping pin, allowed" in w for w in warn))

    def test_console_and_power_data_come_through(self):
        pins = (fixture_out() / "fx-two-panels" / "t9_pins.h").read_text()
        self.assertIn("#define T9_POWER_DIVIDER 2.0", pins)
        self.assertIn("#define T9_POWER_ATTEN_DB 12", pins)
        self.assertNotIn("POWER_KEY", pins)
        self.assertIn("#define T9_POWER_FULL_MV 4200", pins)
        self.assertIn("#define T9_POWER_LOW_MV 3500", pins)
        self.assertIn("CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y", (fixture_out() / "fx-two-panels" / "sdkconfig.board").read_text())

    def test_expander_buttons_and_wake_come_through(self):
        pins = (fixture_out() / "fx-expander" / "t9_pins.h").read_text()
        for line in ("#define T9_BTN_MCP23017 1", "#define T9_BTN_MCP_ADDR 32", "#define T9_BTN_MCP_SDA 5", "#define T9_BTN_MCP_SCL 6", "#define T9_BTN_MCP_INT 4", "X(up, 0)", "X(y, 8)", "X(menu, 11)", "#define T9_WAKE_GPIO 4", "#define T9_WAKE_LEVEL 0",
                     '{ "fx-expander", "st7305-29", 384, 168, 1, 8000000, 0, 0, 0, 0, 7, 9, 8, 43, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 7, 5000, 10 }'):
            self.assertIn(line, pins)

    def test_gpio_board_may_wake_on_a_button(self):
        with Tree() as t:
            t.edit("fx-s3-bare", lambda d: d["hardware"].update(wake={"gpio": 4, "level": "low"}))
            files, _ = board_gen.generate(t.dir)
        self.assertIn("#define T9_WAKE_GPIO 4", files["fx-s3-bare/t9_pins.h"])
        self.assertNotIn("MCP23017", files["fx-s3-bare/t9_pins.h"])


class AudioDevice(unittest.TestCase):
    def codec(self, d):
        for k in ("38", "44", "48"):
            d["hardware"]["reserved"].pop(k)
        d["hardware"]["i2c"] = {"sda": 39, "scl": 40}
        d["hardware"]["expander"] = {"chip": "tca9554", "addr": 32}
        d["hardware"]["audio"].update(device="es8311", mclk=44, bclk=41, ws=42, dout=38, din=48, rate=48000, codec_addr=24, amp={"expander": "EXIO7"}, mic_slot="right")

    def test_plain_amplifier_is_the_default(self):
        pins = (fixture_out() / "fx-two-panels" / "t9_pins.h").read_text()
        for line in ("#define T9_AUDIO_ES8311 0", "#define T9_AUDIO_MCLK -1", "#define T9_AUDIO_AMP_GPIO -1", "#define T9_AUDIO_AMP_EXPANDER -1", "#define T9_AUDIO_MIC_RIGHT 0"):
            self.assertIn(line, pins)

    def test_codec_board_comes_through(self):
        with Tree() as t:
            t.edit("fx-two-panels", self.codec)
            files, _ = board_gen.generate(t.dir)
        pins = files["fx-two-panels/t9_pins.h"]
        for line in ("#define T9_AUDIO_ES8311 1", "#define T9_AUDIO_MCLK 44", "#define T9_AUDIO_BCLK 41", "#define T9_AUDIO_DIN 48", "#define T9_AUDIO_AMP_EXPANDER 7", "#define T9_AUDIO_AMP_GPIO -1",
                     "#define T9_AUDIO_CODEC_ADDR 24", "#define T9_AUDIO_MIC_RIGHT 1", "#define T9_I2C_SDA 39"):
            self.assertIn(line, pins)

    def test_amplifier_on_a_gpio(self):
        with Tree() as t:
            t.edit("fx-two-panels", lambda d: (d["hardware"]["reserved"].pop("48"), d["hardware"]["audio"].update(amp={"gpio": 48})))
            files, _ = board_gen.generate(t.dir)
        self.assertIn("#define T9_AUDIO_AMP_GPIO 48", files["fx-two-panels/t9_pins.h"])

    def test_refused(self):
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["audio"].update(device="tas5805"), "audio.device")
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["audio"].update(mclk=44), "only for device es8311")
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["audio"].update(device="es8311"), "needs mclk")
        rejects(self, "fx-two-panels", lambda d: (self.codec(d), d["hardware"].pop("i2c")), "needs hardware.i2c")
        rejects(self, "fx-two-panels", lambda d: (self.codec(d), d["hardware"]["audio"].update(rate=96000)), "audio.rate")
        rejects(self, "fx-two-panels", lambda d: (self.codec(d), d["hardware"]["audio"].update(codec_addr=26)), "codec_addr")
        rejects(self, "fx-two-panels", lambda d: (self.codec(d), d["hardware"].pop("expander")), "has no expander")
        rejects(self, "fx-two-panels", lambda d: (self.codec(d), d["hardware"]["audio"].update(amp={"expander": "EXIO9"})), "EXIO0..EXIO7")
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["audio"].update(amp={"gpio": 48, "expander": "EXIO1"}), "exactly one")
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["audio"].update(mic_slot="middle"), "mic_slot")
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["audio"].update(amp={"gpio": d["hardware"]["audio"]["bclk"]}), "audio.amp")


class MemoryCard(unittest.TestCase):
    @staticmethod
    def card(d, cs):
        h = d["hardware"]
        h.pop("audio"); h.pop("power")
        h["sd"] = {"host": 2, "miso": 1, "mosi": 41, "sclk": 42, "cs": cs}

    def test_card_with_cs_on_the_expander_comes_through(self):
        with Tree() as t:
            t.edit("fx-two-panels", lambda d: (d["hardware"].update(i2c={"sda": 39, "scl": 40}, expander={"chip": "tca9554", "addr": 32}), self.card(d, {"expander": "EXIO3"})))
            files, _ = board_gen.generate(t.dir)
        pins = files["fx-two-panels/t9_pins.h"]
        for line in ("#define T9_SD 1", "#define T9_SD_HOST 2", "#define T9_SD_MISO 1", "#define T9_SD_CS_EXPANDER 3", "#define T9_SD_CS_GPIO -1", "#define T9_SD_KHZ 20000"):
            self.assertIn(line, pins)

    def test_board_without_a_card_has_none(self):
        self.assertNotIn("T9_SD", (fixture_out() / "fx-two-panels" / "t9_pins.h").read_text())

    def test_refused(self):
        rejects(self, "fx-two-panels", lambda d: self.card(d, {"expander": "EXIO3"}), "has no expander")
        rejects(self, "fx-two-panels", lambda d: (self.card(d, {"gpio": 12}), d["hardware"]["sd"].update(host=1)), "the panel uses SPI host 1")
        rejects(self, "fx-two-panels", lambda d: self.card(d, {"gpio": 12, "expander": "EXIO3"}), "exactly one")
        rejects(self, "fx-two-panels", lambda d: self.card(d, {"gpio": 48}), "reserved")


class Rejected(unittest.TestCase):
    def test_string_where_a_number_belongs(self):
        rejects(self, "fx-two-panels", lambda d: d["limits"].update(heap_kb="4096"), "limits.heap_kb")

    def test_float_pin(self):
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["buttons"]["map"].update(menu=47.0), "buttons.map.menu")

    def test_bool_is_not_an_integer(self):
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["buttons"]["map"].update(menu=True), "buttons.map.menu")

    def test_missing_section(self):
        rejects(self, "fx-two-panels", lambda d: d.pop("limits"), "missing key 'limits'")

    def test_misspelled_key(self):
        rejects(self, "fx-two-panels", lambda d: d["hardware"].update(reseved={}), "unknown key 'reseved'")

    def test_bad_bool(self):
        rejects(self, "fx-two-panels", lambda d: d["limits"].update(wasm="false"), "limits.wasm")

    def test_unsupported_pull(self):
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["buttons"].update(pull="banana"), "buttons.pull")

    def test_flash_size(self):
        rejects(self, "fx-two-panels", lambda d: d["hardware"].update(flash_mb=3), "flash size")

    def test_ls027b7dh01_taller_than_the_line_address(self):
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["panels"][0].update(h=300), "255 rows")

    def test_bad_color_would_inject_c(self):
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["panels"][0].update(ink="1; evil()"), "ink")

    def test_bad_sdkconfig_line(self):
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["sdkconfig"].append("rm -rf"), "sdkconfig")

    def test_battery_voltages_are_checked(self):
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["power"].pop("low_mv"), "missing key 'low_mv'")
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["power"].update(low_mv=3200), "empty_mv < low_mv < full_mv")
        rejects(self, "fx-two-panels", lambda d: (d["hardware"]["power"].pop("battery_adc"), d["hardware"]["power"].pop("divider")), "need battery_adc")

    def test_charger_line_and_output_cap_come_through(self):
        def power(d):
            d["hardware"]["power"]["charging_mv"] = 4150
            d["hardware"]["audio"]["max_db"] = -5
        with Tree() as t:
            t.edit("fx-two-panels", power)
            files, _ = board_gen.generate(t.dir)
        v = json.loads(files["catalog.json"])
        v = v if isinstance(v, list) else v.get("variants", v)
        mine = [x for x in v if x["board"] == "fx-two-panels"][0]
        self.assertEqual((mine["batt_charging_mv"], mine["audio_cap_pm"]), (4150, 562))
        self.assertIn("#define T9_POWER_CHARGING_MV 4150", files["fx-two-panels/t9_pins.h"])
        plain = json.loads(fixture_out().joinpath("catalog.json").read_text())
        plain = plain if isinstance(plain, list) else plain.get("variants", plain)
        self.assertEqual([(x["batt_charging_mv"], x["audio_cap_pm"]) for x in plain if x["board"] == "fx-two-panels"], [(0, 1000)] * 2)

    def test_charger_line_and_output_cap_are_checked(self):
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["power"].update(charging_mv=3500), "charging_mv must be above low_mv")
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["audio"].update(max_db=3), "audio.max_db")
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["audio"].update(max_db="quiet"), "audio.max_db")
        rejects(self, "fx-two-panels", lambda d: (d["hardware"]["power"].pop("battery_adc"), d["hardware"]["power"].pop("divider"), d["hardware"]["power"].update(charging_mv=4150)), "need battery_adc")

    def test_old_power_key_is_gone(self):
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["power"].update(key=2), "unknown key 'key'")

    def test_usb_pin_of_the_chip(self):
        rejects(self, "fx-s3-bare", lambda d: (d["hardware"].update(reserved={}), d["hardware"]["buttons"]["map"].update(up=19)), "USB pin")

    def test_uart0_pin_of_the_chip(self):
        rejects(self, "fx-s3-bare", lambda d: (d["hardware"].update(reserved={}), d["hardware"]["buttons"]["map"].update(up=43)), "UART0")

    def test_strapping_pin_must_be_allowed(self):
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["buttons"]["map"].update(menu=45) if d["hardware"]["reserved"].pop("45") else None, "allow_strapping")

    def test_allow_strapping_must_name_a_strapping_pin(self):
        rejects(self, "fx-c3", lambda d: d["hardware"]["allow_strapping"].update({"4": "x"}), "not strapping pins")

    def test_board_reserved_pin_in_the_second_variant(self):
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["panels"][1]["bus"].update(te=38), "reserved")

    def test_led_pin_of_the_t3_is_reserved(self):
        rejects(self, "fx-esp32", lambda d: d["hardware"]["buttons"]["map"].update(menu=25), "board LED")

    def test_pin_conflict(self):
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["buttons"]["map"].update(a=4), "conflicts with")

    def test_panel_pin_conflicts_with_button(self):
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["panels"][0]["bus"].update(disp=15), "conflicts with")

    def test_unknown_panel(self):
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["panels"][0].update(panel="nope"), "unknown panel")

    def test_st7305_height_not_a_multiple_of_12(self):
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["panels"][1].update(h=170), "multiple of 12")

    def test_unknown_chip(self):
        rejects(self, "fx-c3", lambda d: d.update(chip="esp99"), "unknown chip")

    def test_missing_panel_pin(self):
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["panels"][0]["bus"].pop("disp"), "missing panel pins")

    def test_gpio_not_on_chip(self):
        rejects(self, "fx-c3", lambda d: d["hardware"]["buttons"]["map"].update(up=14), "not a usable GPIO")

    def test_too_few_buttons(self):
        rejects(self, "fx-c3", lambda d: d["hardware"]["buttons"]["map"].pop("b"), "at least 6 buttons")

    def test_output_on_input_only_pin(self):
        rejects(self, "fx-esp32", lambda d: d["hardware"].update(audio={"i2s": 0, "bclk": 34, "ws": 4, "dout": 12, "rate": 44100}), "input-only pin used as output")

    def test_input_only_button_needs_external_pull(self):
        rejects(self, "fx-esp32", lambda d: d["hardware"]["buttons"].update(external_pull=[36, 39]), "no internal pull")

    def test_reserved_pin(self):
        rejects(self, "fx-esp32", lambda d: d["hardware"]["buttons"]["map"].update(left=27), "reserved")

    def test_octal_psram_pins(self):
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["buttons"]["map"].update(menu=36), "octal PSRAM")

    def test_psram_not_on_chip(self):
        rejects(self, "fx-c3", lambda d: d["hardware"].update(psram={"mode": "octal", "mhz": 80, "mb": 8}), "not available on esp32c3")

    def test_two_panels_need_a_selector(self):
        rejects(self, "fx-two-panels", lambda d: d["hardware"].pop("panel_select"), "need panel_select")

    def test_expander_pin_on_the_output_only_pins(self):
        rejects(self, "fx-expander", lambda d: d["hardware"]["buttons"]["map"].update(menu="GPB7"), "outputs only")

    def test_expander_pin_used_twice(self):
        rejects(self, "fx-expander", lambda d: d["hardware"]["buttons"]["map"].update(menu="GPA0"), "used by two buttons")

    def test_expander_pin_name(self):
        rejects(self, "fx-expander", lambda d: d["hardware"]["buttons"]["map"].update(menu="GPC0"), "buttons.map.menu")
        rejects(self, "fx-expander", lambda d: d["hardware"]["buttons"]["map"].update(menu=4), "buttons.map.menu")

    def test_expander_address_and_clock(self):
        rejects(self, "fx-expander", lambda d: d["hardware"]["buttons"].update(addr=0x30), "buttons.addr")
        rejects(self, "fx-expander", lambda d: d["hardware"]["buttons"].update(hz=5_000_000), "buttons.hz")

    def test_expander_needs_its_i2c_pins(self):
        rejects(self, "fx-expander", lambda d: d["hardware"]["buttons"].pop("sda"), "missing key 'sda'")

    def test_i2c_pins_are_real_chip_pins(self):
        rejects(self, "fx-expander", lambda d: d["hardware"]["buttons"].update(sda=30), "not a usable GPIO")
        rejects(self, "fx-expander", lambda d: d["hardware"]["buttons"].update(scl=19), "reserved")

    def test_i2c_pin_conflicts(self):
        rejects(self, "fx-expander", lambda d: d["hardware"]["buttons"].update(scl=5), "conflicts with")
        rejects(self, "fx-expander", lambda d: d["hardware"]["panels"][0]["bus"].update(sclk=6), "conflicts with")

    def test_int_pin_may_share_only_what_it_names(self):
        rejects(self, "fx-expander", lambda d: d["hardware"]["buttons"].pop("int_shared_with"), "conflicts with")
        rejects(self, "fx-expander", lambda d: d["hardware"]["buttons"].update(int_shared_with="audio.bclk"), "no such pin role")
        rejects(self, "fx-expander", lambda d: d["hardware"]["buttons"].pop("int"), "int_shared_with: needs int")

    def test_gpio_source_has_no_expander_keys(self):
        rejects(self, "fx-s3-bare", lambda d: d["hardware"]["buttons"].update(addr=32), "needs source mcp23017")

    def test_unknown_source(self):
        rejects(self, "fx-expander", lambda d: d["hardware"]["buttons"].update(source="pcf8574"), "buttons.source")

    def test_expander_buttons_are_active_low(self):
        rejects(self, "fx-expander", lambda d: d["hardware"]["buttons"].update(active="high"), "pull-ups only")

    def test_expander_reset_needs_the_expander(self):
        rejects(self, "fx-two-panels", lambda d: d["hardware"]["panels"][1]["bus"].update(reset="GPA7"), "buttons.source must be mcp23017")

    def test_expander_reset_is_not_a_button(self):
        rejects(self, "fx-expander", lambda d: d["hardware"]["panels"][0]["bus"].update(reset="GPA0"), "both a button and the panel reset")

    def test_uart0_pins_need_the_usb_console(self):
        rejects(self, "fx-expander", lambda d: d["hardware"].update(sdkconfig=["CONFIG_ESP_CONSOLE_UART_DEFAULT=y"]), "UART0")

    def test_wake_pin_must_be_rtc_capable(self):
        rejects(self, "fx-expander", lambda d: (d["hardware"]["buttons"].update(int=39), d["hardware"]["buttons"].pop("int_shared_with"), d["hardware"].update(wake={"gpio": 39, "level": "low"})), "not an RTC GPIO")

    def test_wake_pin_is_the_expander_int(self):
        rejects(self, "fx-expander", lambda d: d["hardware"].update(wake={"gpio": 5, "level": "low"}), "must be buttons.int")

    def test_expander_wake_level_is_low(self):
        rejects(self, "fx-expander", lambda d: d["hardware"].update(wake={"gpio": 4, "level": "high"}), "open drain")

    def test_gpio_wake_pin_is_a_button_with_its_level(self):
        rejects(self, "fx-s3-bare", lambda d: d["hardware"].update(wake={"gpio": 9, "level": "low"}), "not a button pin")
        rejects(self, "fx-s3-bare", lambda d: d["hardware"].update(wake={"gpio": 4, "level": "high"}), "pressed level")

    def test_wake_shape(self):
        rejects(self, "fx-expander", lambda d: d["hardware"]["wake"].update(level="up"), "wake.level")
        rejects(self, "fx-expander", lambda d: d["hardware"]["wake"].update(extra=1), "unknown key 'extra'")


if __name__ == "__main__":
    unittest.main()
