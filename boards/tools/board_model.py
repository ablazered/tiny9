import json
from pathlib import Path

from board_model_base import BoardError
import board_colors as K
from board_colors import check_pair
from board_memory import check_memory
from board_schema import check_shape

ROOT = Path(__file__).resolve().parents[2]
BUTTONS = ("up", "down", "left", "right", "a", "b", "x", "y", "start", "select", "menu")
MIN_BUTTONS = 6
USB_CONSOLE = "CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y"      # With this setting the console is not on UART0, so the UART0 pins are free for the board. The ROM loader writes its boot log on TX.
STATUS = ("verified", "documented", "unverified")
PSRAM = {"octal": ("esp32s3",), "quad": ("esp32s3", "esp32")}


def _object(pairs):
    keys = [k for k, _ in pairs]
    dup = sorted({k for k in keys if keys.count(k) > 1})
    if dup:
        raise ValueError(f"duplicate key {dup[0]!r}")
    return dict(pairs)


def _constant(name):
    raise ValueError(f"{name} is not a number a board file may hold")


def load_json(path):
    try:
        return json.loads(Path(path).read_text(), object_pairs_hook=_object, parse_constant=_constant)
    except (OSError, ValueError) as e:
        raise BoardError(f"{path}: {e}") from e


def need(cond, where, msg):
    if not cond:
        raise BoardError(f"{where}: {msg}")


def load_chips(root=ROOT):
    chips = {}
    for f in sorted((root / "boards" / "chips").glob("*.json")):
        c = load_json(f)
        need(c.get("id") == f.stem, f, "id must equal the file name")
        need(len(c.get("ns", [])) == 9, f, "ns must hold 9 cost coefficients")
        need(type(c.get("free_kb")) is int and c["free_kb"] > 0, f, "free_kb: the internal heap the engine may use when the board has no PSRAM")
        for k, what in (("xip_psram_kb", "the PSRAM copy of the firmware's code and read-only data"), ("psram_boot_kb", "what the IDF takes of the PSRAM before app_main"),
                        ("psram_after_kb", "what the image takes of the PSRAM after the engine's area, apart from the save buffers")):
            need(k not in c or (type(c[k]) is int and c[k] > 0), f, f"{k}: {what}, in KB")
        need(all(k in c for k in ("xip_psram_kb", "psram_boot_kb", "psram_after_kb")) or not any(k in c for k in ("xip_psram_kb", "psram_boot_kb", "psram_after_kb")), f, "xip_psram_kb, psram_boot_kb and psram_after_kb come together (boards/tools/board_memory.py)")
        need(c.get("cores") in (1, 2), f, "cores must be 1 or 2")
        chips[c["id"]] = c
    return chips


def is_expander(buttons):
    return buttons.get("source", "gpio") == "mcp23017"


def pin_list(board, panel, panels):
    h, spec, out = board["hardware"], panels[panel["panel"]], []
    for role, d in spec["pins"].items():
        if role in panel["bus"] and not isinstance(panel["bus"][role], str):      # A string is an expander pin, which check_expander checks.
            out.append((panel["bus"][role], f"panel.{role}", d))
    sel = h.get("panel_select")
    if sel:
        out.append((sel["gpio"], "panel_select", "in"))
    bt = h["buttons"]
    if is_expander(bt):
        out += [(bt["sda"], "expander.sda", "io"), (bt["scl"], "expander.scl", "io")]
        if "int" in bt and "int_shared_with" not in bt:
            out.append((bt["int"], "expander.int", "in"))
    else:
        for name, pin in bt["map"].items():
            out.append((pin, f"button.{name}", "in"))
    if "i2c" in h:
        out += [(h["i2c"]["sda"], "i2c.sda", "io"), (h["i2c"]["scl"], "i2c.scl", "io")]
    a = h.get("audio")
    if a:
        for role, d in (("bclk", "out"), ("ws", "out"), ("dout", "out"), ("din", "in"), ("mclk", "out")):
            if role in a:
                out.append((a[role], f"audio.{role}", d))
        if "gpio" in a.get("amp", {}):
            out.append((a["amp"]["gpio"], "audio.amp", "out"))
    sd = h.get("sd")
    if sd:
        out += [(sd["miso"], "sd.miso", "in"), (sd["mosi"], "sd.mosi", "out"), (sd["sclk"], "sd.sclk", "out")]
        if "gpio" in sd["cs"]:
            out.append((sd["cs"]["gpio"], "sd.cs", "out"))
    p = h.get("power", {})
    if "battery_adc" in p:
        out.append((p["battery_adc"], "power.battery_adc", "in"))
    return out


def check_expander(board, panel, where):
    """Checks the I2C expander pins of one variant. GPA7 and GPB7 cannot be used as inputs."""
    bt = board["hardware"]["buttons"]
    reset = panel["bus"].get("reset")
    need(not isinstance(reset, str) or reset.startswith("EXIO") or is_expander(bt), where, f"panel reset {reset!r} is a pin of the expander: buttons.source must be mcp23017")
    if not is_expander(bt):
        return
    need(bt["active"] == "low", where, "buttons.active must be low: the MCP23017 has pull-ups only")
    names = list(bt["map"].values())
    dup = sorted({n for n in names if names.count(n) > 1})
    need(not dup, where, f"expander pin used by two buttons: {dup}")
    clash = isinstance(reset, str) and reset in names
    need(not clash, where, f"expander pin {reset} is both a button and the panel reset")
    inputs = [n for n in names if n.endswith("7")]
    need(not inputs, where, f"GPA7 and GPB7 of the MCP23017 are outputs only: not buttons ({inputs})")


def check_parts(board, panel, where):
    h = board["hardware"]
    reset = panel["bus"].get("reset")
    ex, pm = h.get("expander"), h.get("pmic")
    if isinstance(reset, str) and reset.startswith("EXIO"):
        need(ex is not None, where, f"panel reset {reset} is a pin of the TCA9554: the board file needs an expander")
        need(reset not in ex.get("pins", {}), where, f"panel reset {reset} is taken: {ex.get('pins', {}).get(reset)}")
        need(not pm or pm.get("irq") != reset, where, f"panel reset {reset} is also the PMIC IRQ")
    if pm and "irq" in pm:
        need(pm["irq"] not in ex.get("pins", {}), where, f"pmic.irq {pm['irq']} is taken: {ex['pins'].get(pm['irq'])}")
    addrs = [("expander", ex["addr"])] if ex else []
    addrs += [("pmic", pm["addr"])] if pm else []
    addrs += list(h.get("i2c", {}).get("devices", {}).items())
    seen = {}
    for name, a in addrs:
        need(a not in seen, where, f"I2C address 0x{a:02x} is used by {seen.get(a)} and {name}")
        seen[a] = name


def check_wake(board, chip, where):
    """wake {gpio, level}: an RTC GPIO of a button (level is the pressed level) or of the expander INT line (open drain, level low)."""
    h = board["hardware"]
    w = h.get("wake")
    if not w:
        return
    gp, bt = chip["gpio"], h["buttons"]
    need("rtc" in gp, where, f"chip {chip['id']} lists no rtc GPIOs")
    need(w["gpio"] in gp["rtc"], where, f"wake.gpio {w['gpio']} is not an RTC GPIO of {chip['id']} (deep-sleep wake needs one: {gp['rtc']})")
    if is_expander(bt):
        need(bt.get("int") == w["gpio"], where, f"wake.gpio {w['gpio']} must be buttons.int ({bt.get('int')}): the expander INT line wakes the chip")
        need(w["level"] == "low", where, "wake.level must be low: INT of the expander is open drain, active low")
    else:
        need(w["gpio"] in bt["map"].values(), where, f"wake.gpio {w['gpio']} is not a button pin")
        need(w["level"] == bt["active"], where, f"wake.level must be the pressed level of the buttons ({bt['active']})")


def check_board(board, chips, panels, where):
    check_shape(board, where)
    need(board.get("status") in STATUS, where, f"status must be one of {STATUS}")
    chip = chips.get(board.get("chip"))
    need(chip, where, f"unknown chip {board.get('chip')!r} (boards/chips/)")
    h = board["hardware"]
    gp = chip["gpio"]
    ps = h.get("psram")
    if ps:
        need(chip["id"] in PSRAM.get(ps["mode"], ()), where, f"psram {ps['mode']} is not available on {chip['id']}")
        need("xip_psram_kb" in chip, where, f"boards/chips/{chip['id']}.json has no PSRAM layout (xip_psram_kb, psram_boot_kb, psram_after_kb), so the memory of a board with PSRAM cannot be checked")
    reserved = {int(k) for k in h.get("reserved", {})}
    allow = {int(k): why for k, why in h.get("allow_strapping", {}).items()}
    stale = [p for p in allow if p not in gp["strapping"]]
    need(not stale, where, f"allow_strapping lists pins that are not strapping pins of {chip['id']}: {stale}")
    check_wake(board, chip, where)
    need(h.get("power", {}).get("source") != "axp2101" or "pmic" in h, where, "power.source axp2101 needs a pmic")
    need(len(h["buttons"]["map"]) >= MIN_BUTTONS, where, f"at least {MIN_BUTTONS} buttons are required")
    need(set(h["buttons"]["map"]) <= set(BUTTONS), where, f"unknown button name; names: {BUTTONS}")
    need(h["buttons"]["active"] in ("low", "high"), where, "buttons.active must be low or high")
    need(h["panels"], where, "at least one panel variant")
    sel = h.get("panel_select")
    names = [p["variant"] for p in h["panels"]]
    need(len(set(names)) == len(names), where, "duplicate variant")
    if sel:
        need(sel["low"] in names and sel["high"] in names and sel["low"] != sel["high"] and len(names) == 2, where, "panel_select.low/high must name the two variants")
    else:
        need(len(names) == 1, where, "several panel variants need panel_select")
    model = chip
    if "emulates" in board:                                 # A debug profile: the board's own chip runs with another chip's limits, speed model and free internal heap (boards/README.md).
        model = chips.get(board["emulates"])
        need(model, where, f"emulates: unknown chip {board['emulates']!r} (boards/chips/)")
        need(ps is None and "xip_psram_kb" not in model, where, "emulates: only a chip without PSRAM can be emulated, on a board with psram null")
    check_memory(board, model, [v.get("w", panels[v["panel"]]["w"]) for v in h["panels"] if v["panel"] in panels], where)
    warn = []
    for v in h["panels"]:
        need(v["panel"] in panels, where, f"unknown panel {v['panel']!r} (boards/panels.json)")
        spec = panels[v["panel"]]
        missing = [r for r in spec["pins"] if r not in spec["optional"] and r not in v["bus"]]
        need(not missing, where, f"variant {v['variant']}: missing panel pins {missing}")
        extra = [r for r in v["bus"] if r not in spec["pins"] and r not in ("host", "hz", "max_refresh_hz", "mode", "addr", "cs_active", "rotate", "init")]
        need(not extra, where, f"variant {v['variant']}: unknown bus keys {extra}")
        enc, h_, w_ = spec.get("encoder"), v.get("h", spec["h"]), v.get("w", spec["w"])
        need(enc != "panel_ls027b7dh01" or h_ <= 255, where, f"variant {v['variant']}: the LS027B7DH01 line address holds 255 rows, not {h_}")
        need(enc != "panel_st7305" or (w_ % 2 == 0 and h_ % 12 == 0), where, f"variant {v['variant']}: the ST7305 RAM takes an even width and a height that is a multiple of 12, not {w_}x{h_}")
        need(enc != "panel_ssd1306" or (w_ <= 256 and h_ <= 256), where, f"variant {v['variant']}: the page encoder takes at most 256x256")
        need(enc != "panel_axs15231b" or v["bus"].get("rotate", spec["defaults"]["rotate"]) in (1, 3), where, f"variant {v['variant']}: rotate is 1 (a quarter turn clockwise) or 3 (counterclockwise)")
        need(enc != "panel_axs15231b" or v["bus"].get("init", spec["defaults"]["init"]) in (0, 1), where, f"variant {v['variant']}: init is 0 (the short table of the 320x480 module) or 1 (the vendor table)")
        if spec.get("color"):          # An RGB panel shows the ink/paper pair of the board as the first entry of the Colors row.
            check_pair(v.get("ink", spec["ink"]), v.get("paper", spec["paper"]), f"{where} variant {v['variant']}")
        check_expander(board, v, f"{where} variant {v['variant']}")
        check_parts(board, v, f"{where} variant {v['variant']}")
        pins, seen = pin_list(board, v, panels), {}
        share = h["buttons"].get("int_shared_with")
        if share:
            need(any(r == share and p == h["buttons"]["int"] for p, r, _ in pins), where, f"variant {v['variant']}: buttons.int_shared_with {share!r}: no such pin role on GPIO{h['buttons']['int']}")
        for pin, role, d in pins:
            w = f"{where} variant {v['variant']} {role} GPIO{pin}"
            need(pin in gp["valid"], w, f"not a usable GPIO on {chip['id']}")
            need(pin not in reserved, w, f"reserved: {board['hardware']['reserved'].get(str(pin))}")
            if d in ("out", "io"):
                need(pin not in gp["input_only"], w, "input-only pin used as output")
            if d == "in" and pin in gp["input_only"] and role.startswith("button."):
                need(pin in h["buttons"].get("external_pull", []), w, "input-only pin has no internal pull: list it in buttons.external_pull")
            need(pin not in seen, w, f"conflicts with {seen.get(pin)}")
            seen[pin] = role
            if ps and ps["mode"] == "octal":
                need(pin not in gp["octal_psram"], w, "used by octal PSRAM")
            need(pin not in gp["usb"], w, "USB pin of the chip")
            need(pin not in gp["uart0"] or USB_CONSOLE in h.get("sdkconfig", []), w, f"UART0 (console) pin of the chip: free only with {USB_CONSOLE} in sdkconfig")
            if pin in gp["strapping"]:
                need(pin in allow, w, "strapping pin: list it in allow_strapping with the reason, or choose another pin")
                warn.append(f"{where} {v['variant']}: {role} GPIO{pin} is a strapping pin, allowed: {allow[pin]}")
    return warn


def load_all(root=ROOT, boards_dir=None):
    chips, panels = load_chips(root), load_json(root / "boards" / "panels.json")
    boards, warn = [], []
    for f in sorted((boards_dir or root / "boards").glob("*.json")):
        if f.name in ("panels.json", "colors.json"):
            continue
        b = load_json(f)
        need(isinstance(b, dict) and b.get("id") == f.stem, f, "id must equal the file name")
        try:
            warn += check_board(b, chips, panels, f.name)
        except (KeyError, TypeError, ValueError) as e:
            raise BoardError(f"{f.name}: malformed ({type(e).__name__}: {e})") from e
        boards.append(b)
    try:
        K.check_colors(load_json(root / "boards" / "colors.json"))
    except (KeyError, TypeError) as e:
        raise BoardError(f"colors.json: malformed ({type(e).__name__}: {e})") from e
    need(sum(1 for b in boards if b.get("default")) <= 1, boards_dir or root / "boards", 'at most one board file may have "default": true')
    return boards, chips, panels, warn
