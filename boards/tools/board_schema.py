import re

from board_model_base import BoardError

ID = re.compile(r"^[a-z0-9][a-z0-9-]*$")
COLOR = re.compile(r"^0x[0-9a-fA-F]{6}$")
SDK = re.compile(r"^CONFIG_[A-Z0-9_]+=[A-Za-z0-9_\"./-]+$")
TOP = {"id", "name", "status", "note", "chip", "emulates", "limits", "hardware", "default"}
HW = {"flash_mb", "psram", "panels", "panel_select", "buttons", "audio", "power", "reserved", "allow_strapping", "sdkconfig", "wake", "i2c", "expander", "pmic", "sd"}
BTN_COMMON = ("active", "map")
BTN_OPTIONAL = ("pull", "external_pull", "source")
MCP_KEYS = ("addr", "sda", "scl", "int", "int_shared_with", "hz")
MCP_PIN = re.compile(r"^GP[AB][0-7]$")
EXIO_PIN = re.compile(r"^EXIO[0-7]$")        # The TCA9554 pin names are those of the Waveshare schematic.
I2C_ADDR = (0x08, 0x77)
I2C_HZ = (10_000, 1_000_000)
EXPANDERS = ("tca9554",)
PMICS = ("axp2101",)
MCP_ADDR = (0x20, 0x27)
MCP_HZ = (100_000, 1_700_000)            # The range from standard mode to high-speed mode is from the datasheet.
BUS = {"host", "hz", "max_refresh_hz", "mode", "addr", "cs_active", "sclk", "mosi", "cs", "dc", "reset", "disp", "te", "sda", "scl", "d0", "d1", "d2", "d3", "bl", "bl_hz", "bl_min", "rotate", "init"}
BUS_HZ_MAX, REFRESH_MAX = 80_000_000, 1000
LIMITS = ("heap_kb", "pool_kb", "file_max_kb", "body_kb", "store_kb", "save_kb")


def keys(d, where, required, optional=()):
    if not isinstance(d, dict):
        raise BoardError(f"{where}: must be an object")
    for k in required:
        if k not in d:
            raise BoardError(f"{where}: missing key {k!r}")
    for k in d:
        if k not in required and k not in optional:
            raise BoardError(f"{where}: unknown key {k!r}")


def integer(v, where, lo=0, hi=None):
    if type(v) is not int or v < lo or (hi is not None and v > hi):
        raise BoardError(f"{where}: must be an integer >= {lo}" + (f" and <= {hi}" if hi is not None else ""))


def text(v, where, pattern=None):
    if not isinstance(v, str) or not v or "\n" in v or (pattern and not pattern.match(v)):
        raise BoardError(f"{where}: must be a non-empty one-line string" + (f" matching {pattern.pattern}" if pattern else ""))


AUDIO_DEVICES = ("max98357a", "es8311")
ES8311_RATES = (8000, 48000)             # The sample rate range of the codec clock table at MCLK = 256 x rate (firmware/t9/main/es8311.c).


def check_audio_device(a, hw, where):
    """max98357a is a plain I2S amplifier. es8311 is a codec that needs MCLK and I2C setup.
codec_addr: 0x18 with CE low, 0x19 with CE high."""
    dev = a.get("device", "max98357a")
    if dev not in AUDIO_DEVICES:
        raise BoardError(f"{where}.device: one of {', '.join(AUDIO_DEVICES)}")
    if "mic_slot" in a and a["mic_slot"] not in ("left", "right"):
        raise BoardError(f"{where}.mic_slot: left or right")
    if "amp" in a:
        keys(a["amp"], f"{where}.amp", (), ("gpio", "expander"))
        if len(a["amp"]) != 1:
            raise BoardError(f"{where}.amp: exactly one of gpio, expander")
        if "gpio" in a["amp"]:
            integer(a["amp"]["gpio"], f"{where}.amp.gpio", 0, 255)
        else:
            exio(a["amp"]["expander"], f"{where}.amp.expander")
            if "expander" not in hw:
                raise BoardError(f"{where}.amp.expander: the board has no expander")
    if dev == "max98357a":
        for k in ("mclk", "codec_addr"):
            if k in a:
                raise BoardError(f"{where}.{k}: only for device es8311")
        return
    if "mclk" not in a:
        raise BoardError(f"{where}: device es8311 needs mclk")
    if "i2c" not in hw:
        raise BoardError(f"{where}: device es8311 needs hardware.i2c (the bus of its registers)")
    if not ES8311_RATES[0] <= a["rate"] <= ES8311_RATES[1]:
        raise BoardError(f"{where}.rate: {ES8311_RATES[0]}..{ES8311_RATES[1]} for device es8311")
    integer(a.get("codec_addr", 24), f"{where}.codec_addr", 24, 25)


def check_panels(hw, where):
    if not isinstance(hw["panels"], list) or not hw["panels"]:
        raise BoardError(f"{where}.hardware.panels: must be a non-empty list")
    for i, v in enumerate(hw["panels"]):
        w = f"{where}.hardware.panels[{i}]"
        keys(v, w, ("variant", "name", "panel", "bus"), ("w", "h", "ink", "paper"))
        text(v["variant"], f"{w}.variant", ID)
        text(v["panel"], f"{w}.panel", ID)
        text(v["name"], f"{w}.name")
        for k in ("w", "h"):
            if k in v:
                integer(v[k], f"{w}.{k}", 1, 4096)
        for k in ("ink", "paper"):
            if k in v:
                text(v[k], f"{w}.{k}", COLOR)
        keys(v["bus"], f"{w}.bus", (), BUS)
        for k, x in v["bus"].items():
            if k == "cs_active":
                if x not in ("low", "high"):
                    raise BoardError(f"{w}.bus.cs_active: low or high")
            elif k == "reset" and isinstance(x, str):
                if not (MCP_PIN.match(x) or EXIO_PIN.match(x)):
                    raise BoardError(f"{w}.bus.reset: a GPIO number, GPA0..GPB7 or EXIO0..EXIO7")
            else:
                integer(x, f"{w}.bus.{k}", {"hz": 1000, "bl_hz": 100, "bl_min": 1}.get(k, 0), {"hz": BUS_HZ_MAX, "max_refresh_hz": REFRESH_MAX, "bl_hz": 40000, "bl_min": 100}.get(k, 255))   # bl_min is the lowest backlight step in percent.


def check_buttons(b, where):
    keys(b, where, BTN_COMMON, BTN_OPTIONAL + MCP_KEYS)
    if b.get("source", "gpio") not in ("gpio", "mcp23017"):
        raise BoardError(f"{where}.source: gpio or mcp23017")
    expander = b.get("source", "gpio") == "mcp23017"
    for k in MCP_KEYS:
        if expander and k in ("addr", "sda", "scl") and k not in b:
            raise BoardError(f"{where}: missing key {k!r} (source is mcp23017)")
        if not expander and k in b:
            raise BoardError(f"{where}: key {k!r} needs source mcp23017")
    if b.get("pull", "internal") != "internal":
        raise BoardError(f"{where}.pull: only 'internal' is supported")
    if not isinstance(b["map"], dict):
        raise BoardError(f"{where}.map: must be an object")
    for k, p in b["map"].items():
        if expander:
            text(p, f"{where}.map.{k}", MCP_PIN)
        else:
            integer(p, f"{where}.map.{k}", 0, 255)
    for p in b.get("external_pull", []):
        integer(p, f"{where}.external_pull", 0, 255)
    if expander:
        integer(b["addr"], f"{where}.addr", *MCP_ADDR)
        integer(b.get("hz", MCP_HZ[0]), f"{where}.hz", *MCP_HZ)
        for k in ("sda", "scl", "int"):
            if k in b:
                integer(b[k], f"{where}.{k}", 0, 255)
        if "int_shared_with" in b:
            text(b["int_shared_with"], f"{where}.int_shared_with")
            if "int" not in b:
                raise BoardError(f"{where}.int_shared_with: needs int")


def exio(v, where):
    if not isinstance(v, str) or not EXIO_PIN.match(v):
        raise BoardError(f"{where}: EXIO0..EXIO7")


def check_sd(hw, where):
    """host 1 or 2 selects SPI2 or SPI3 of the chip.
khz is the clock, default 20000."""
    sd = hw["sd"]
    keys(sd, f"{where}.sd", ("host", "miso", "mosi", "sclk", "cs"), ("khz",))
    integer(sd["host"], f"{where}.sd.host", 1, 2)
    for k in ("miso", "mosi", "sclk"):
        integer(sd[k], f"{where}.sd.{k}", 0, 255)
    integer(sd.get("khz", 20000), f"{where}.sd.khz", 400, 40000)
    keys(sd["cs"], f"{where}.sd.cs", (), ("gpio", "expander"))
    if len(sd["cs"]) != 1:
        raise BoardError(f"{where}.sd.cs: exactly one of gpio, expander")
    if "gpio" in sd["cs"]:
        integer(sd["cs"]["gpio"], f"{where}.sd.cs.gpio", 0, 255)
    else:
        exio(sd["cs"]["expander"], f"{where}.sd.cs.expander")
        if "expander" not in hw:
            raise BoardError(f"{where}.sd.cs.expander: the board has no expander")
    if any(isinstance(p.get("bus", {}).get("host"), int) and p["bus"]["host"] == sd["host"] for p in hw.get("panels", [])):
        raise BoardError(f"{where}.sd.host: the panel uses SPI host {sd['host']}")


def check_i2c_parts(hw, where):
    if "i2c" in hw:
        keys(hw["i2c"], f"{where}.i2c", ("sda", "scl"), ("hz", "devices"))
        for k in ("sda", "scl"):
            integer(hw["i2c"][k], f"{where}.i2c.{k}", 0, 255)
        integer(hw["i2c"].get("hz", I2C_HZ[0]), f"{where}.i2c.hz", *I2C_HZ)
        if not isinstance(hw["i2c"].get("devices", {}), dict):
            raise BoardError(f"{where}.i2c.devices: must be an object (name -> 7-bit address)")
        for k, a in hw["i2c"].get("devices", {}).items():
            text(k, f"{where}.i2c.devices key", ID)
            integer(a, f"{where}.i2c.devices.{k}", *I2C_ADDR)
    for part, chips, extra in (("expander", EXPANDERS, ("pins",)), ("pmic", PMICS, ("irq",))):
        if part not in hw:
            continue
        if "i2c" not in hw:
            raise BoardError(f"{where}.{part}: needs hardware.i2c (the bus it sits on)")
        keys(hw[part], f"{where}.{part}", ("chip", "addr"), extra)
        if hw[part]["chip"] not in chips:
            raise BoardError(f"{where}.{part}.chip: one of {chips}")
        integer(hw[part]["addr"], f"{where}.{part}.addr", *I2C_ADDR)
    for k, why in hw.get("expander", {}).get("pins", {}).items():
        exio(k, f"{where}.expander.pins key {k!r}")
        text(why, f"{where}.expander.pins.{k}")
    if "irq" in hw.get("pmic", {}):
        exio(hw["pmic"]["irq"], f"{where}.pmic.irq")
        if "expander" not in hw:
            raise BoardError(f"{where}.pmic.irq: names a pin of the expander, the board has none")


def check_hardware(hw, where):
    keys(hw, f"{where}.hardware", ("panels", "buttons", "flash_mb"), HW)
    integer(hw["flash_mb"], f"{where}.flash_mb", 1)
    if hw["flash_mb"] not in (1, 2, 4, 8, 16, 32, 64, 128):
        raise BoardError(f"{where}.flash_mb: not a flash size")
    if hw.get("psram") is not None:
        keys(hw["psram"], f"{where}.psram", ("mode", "mhz", "mb"))
        if hw["psram"]["mode"] not in ("octal", "quad"):
            raise BoardError(f"{where}.psram.mode: octal or quad")
        integer(hw["psram"]["mhz"], f"{where}.psram.mhz", 1)
        integer(hw["psram"]["mb"], f"{where}.psram.mb", 1)
    check_panels(hw, where)
    check_i2c_parts(hw, where)
    if "panel_select" in hw:
        s = hw["panel_select"]
        keys(s, f"{where}.panel_select", ("gpio", "pull", "low", "high"))
        integer(s["gpio"], f"{where}.panel_select.gpio", 0, 255)
        if s["pull"] not in ("up", "none"):
            raise BoardError(f"{where}.panel_select.pull: up or none")
    check_buttons(hw["buttons"], f"{where}.buttons")
    if "wake" in hw:
        keys(hw["wake"], f"{where}.wake", ("gpio", "level"))
        integer(hw["wake"]["gpio"], f"{where}.wake.gpio", 0, 255)
        if hw["wake"]["level"] not in ("low", "high"):
            raise BoardError(f"{where}.wake.level: low or high")
    if "sd" in hw:
        check_sd(hw, where)
    if "audio" in hw:
        keys(hw["audio"], f"{where}.audio", ("i2s", "bclk", "ws", "dout", "rate"), ("din", "max_db", "device", "mclk", "amp", "codec_addr", "mic_slot"))
        integer(hw["audio"]["i2s"], f"{where}.audio.i2s", 0, 1)
        integer(hw["audio"]["rate"], f"{where}.audio.rate", 8000, 192000)
        for k in ("bclk", "ws", "dout", "din", "mclk"):
            if k in hw["audio"]:
                integer(hw["audio"][k], f"{where}.audio.{k}", 0, 255)
        check_audio_device(hw["audio"], hw, f"{where}.audio")
        if "max_db" in hw["audio"]:
            db = hw["audio"]["max_db"]
            if type(db) not in (int, float) or not -40 <= db <= 0:
                raise BoardError(f"{where}.audio.max_db: a number from -40 to 0 (dB below the full scale of the output)")
    if "power" in hw:
        keys(hw["power"], f"{where}.power", (), ("battery_adc", "divider", "atten_db", "full_mv", "empty_mv", "low_mv", "charging_mv", "source"))
        if hw["power"].get("source", "adc") not in ("adc", "axp2101"):
            raise BoardError(f"{where}.power.source: adc or axp2101")
        if hw["power"].get("source") == "axp2101":      # The PMIC measures the battery and reports the charging state.
            if "pmic" not in hw or hw["pmic"]["chip"] != "axp2101":
                raise BoardError(f"{where}.power.source axp2101: the board needs a pmic of chip axp2101")
            for k in ("battery_adc", "divider", "atten_db", "charging_mv"):
                if k in hw["power"]:
                    raise BoardError(f"{where}.power: key {k!r} does not apply with source axp2101")
            for k in ("full_mv", "empty_mv", "low_mv"):
                if k not in hw["power"]:
                    raise BoardError(f"{where}.power: missing key {k!r}")
                integer(hw["power"][k], f"{where}.power.{k}", 1, 65535)
            if not hw["power"]["empty_mv"] < hw["power"]["low_mv"] < hw["power"]["full_mv"]:
                raise BoardError(f"{where}.power: empty_mv < low_mv < full_mv is required")
        elif "battery_adc" in hw["power"]:
            integer(hw["power"]["battery_adc"], f"{where}.power.battery_adc", 0, 255)
            for k in ("full_mv", "empty_mv", "low_mv"):
                if k not in hw["power"]:
                    raise BoardError(f"{where}.power: missing key {k!r} (battery_adc is set)")
                integer(hw["power"][k], f"{where}.power.{k}", 1, 65535)
            p = hw["power"]
            if not p["empty_mv"] < p["low_mv"] < p["full_mv"]:
                raise BoardError(f"{where}.power: empty_mv < low_mv < full_mv is required")
            if "charging_mv" in p:
                integer(p["charging_mv"], f"{where}.power.charging_mv", 1, 65535)
                if p["charging_mv"] <= p["low_mv"]:
                    raise BoardError(f"{where}.power: charging_mv must be above low_mv")
        elif any(k in hw["power"] for k in ("full_mv", "empty_mv", "low_mv", "charging_mv")):
            raise BoardError(f"{where}.power: full_mv, empty_mv, low_mv and charging_mv need battery_adc (or source axp2101)")
        if "divider" in hw["power"] and (type(hw["power"]["divider"]) not in (int, float) or hw["power"]["divider"] < 1):
            raise BoardError(f"{where}.power.divider: a number >= 1")
        if hw["power"].get("atten_db", 12) not in (0, 2.5, 6, 12):
            raise BoardError(f"{where}.power.atten_db: 0, 2.5, 6 or 12")
    for name in ("reserved", "allow_strapping"):
        for k, why in hw.get(name, {}).items():
            integer(int(k) if k.isdigit() else -1, f"{where}.{name} key {k!r}", 0, 255)
            text(why, f"{where}.{name}.{k}")
    for line in hw.get("sdkconfig", []):
        text(line, f"{where}.sdkconfig", SDK)


def check_shape(b, where):
    keys(b, where, ("id", "name", "status", "chip", "limits", "hardware"), TOP)
    text(b["id"], f"{where}.id", ID)
    text(b["name"], f"{where}.name")
    text(b["chip"], f"{where}.chip", ID)
    if "emulates" in b:
        text(b["emulates"], f"{where}.emulates", ID)
    keys(b["limits"], f"{where}.limits", LIMITS + ("wasm", "modem"))
    for k in LIMITS:
        integer(b["limits"][k], f"{where}.limits.{k}", 1)
    for k in ("wasm", "modem"):
        if type(b["limits"][k]) is not bool:
            raise BoardError(f"{where}.limits.{k}: must be true or false")
    check_hardware(b["hardware"], where)
