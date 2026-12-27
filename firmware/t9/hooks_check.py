#!/usr/bin/env python3
"""Weak host hooks link silently when the firmware definition is missing. This script fails the build in that case."""
import re
import struct
import sys
from pathlib import Path

MAIN = Path(__file__).resolve().parent / "main"
# An image without a feature (see has()) is built without the source files mapped to that feature.
NOT_BUILT = {
    "aot_host.c": "psram", "hibernate.c": "psram", "t9_audio.c": "audio", "battery.c": "battery_adc", "pmic.c": "pmic", "receive_switch.c": "receiver", "receive.c": "receiver_image", "host.c": "no_psram", "sd.c": "sd",
}
REASON = {
    "psram": "machine code and hibernation need PSRAM and are not in the receiver image", "audio": "the board has no audio section, or it is the receiver image", "battery_adc": "the board has no battery pin",
    "pmic": "the board has no power chip", "receiver": "the board has no receiver image, or it is that image", "receiver_image": "only the receiver image has it", "no_psram": "only a board without PSRAM takes the core's block from the heap",
    "sd": "the board has no card slot",
}


def symbols(path):
    """{name: 'weak' | 'strong'} of the global symbols an ELF file defines"""
    d = path.read_bytes()
    if d[:6] != b"\x7fELF\x01\x01":
        raise SystemExit(f"hooks_check.py: {path} is not a 32-bit little endian ELF file")
    shoff, = struct.unpack_from("<I", d, 32)
    shentsize, shnum = struct.unpack_from("<HH", d, 46)
    sec = [struct.unpack_from("<10I", d, shoff + i * shentsize) for i in range(shnum)]
    out = {}
    for s in sec:
        if s[1] != 2:                                                    # SHT_SYMTAB
            continue
        stroff = sec[s[6]][4]
        for o in range(s[4], s[4] + s[5], 16):
            name, _, _, info, _, shndx = struct.unpack_from("<IIIBBH", d, o)
            if shndx and info >> 4 in (1, 2):                            # defined, and global or weak
                out[d[stroff + name:d.index(b"\0", stroff + name)].decode()] = "weak" if info >> 4 == 2 else "strong"
    return out


def has(image, board_header, pins):
    sdk = (image / "sdkconfig").read_text()
    rx = image.name.endswith("-rx")
    psram = "CONFIG_SPIRAM=y" in sdk
    return {"psram": psram and not rx, "audio": "#define T9_AUDIO_" in pins and not rx, "battery_adc": "#define T9_POWER_BATTERY_ADC" in pins, "pmic": "#define T9_PMIC_AXP2101" in pins,
            "receiver": "#define T9_RECEIVER " in board_header and not rx, "receiver_image": rx, "no_psram": "#define TC_ARENA_HOST" in board_header, "sd": "#define T9_SD" in pins}


def check(image, gen, name):
    objs = {p: symbols(p) for p in sorted((image / "esp-idf/main/CMakeFiles/__idf_main.dir").rglob("*.obj"))}
    if not objs:
        raise SystemExit(f"hooks_check.py: no objects of the main component in {image}")
    weak = {n for s in objs.values() for n, b in s.items() if b == "weak" and n.startswith("tc_")}
    strong = {}
    for p, s in objs.items():
        for n in weak & {n for n, b in s.items() if b == "strong"}:
            strong[n] = p.name.removesuffix(".obj")
    elf, bad = symbols(image / "t9.elf"), []
    for n, src in sorted(strong.items()):
        if elf.get(n) == "weak":
            bad.append(f"{n}: the image has the engine's weak default, not the function of {src} (main/CMakeLists.txt, WHOLE_ARCHIVE)")
    feature = has(image, (gen / "t9_board.h").read_text(), (gen / "t9_pins.h").read_text())
    left_out = {}
    for f in sorted(MAIN.glob("*.c")):
        for n in re.findall(r"^[a-z][\w \*]*?\b(tc_\w+)\s*\([^;{}]*\)\s*\{", f.read_text(), re.M):
            if n not in weak or n in strong:
                continue
            why = NOT_BUILT.get(f.name)
            if why is None or feature[why]:
                bad.append(f"{n}: defined in main/{f.name}, but no object of this image has it" + (f" (the image should: {why})" if why else " and NOT_BUILT gives no reason"))
            else:
                left_out.setdefault(why, []).append(n)
    if bad:
        raise SystemExit(f"build.sh: {name}: host hooks are missing in the image:\n  " + "\n  ".join(bad))
    print(f"build.sh: {name}: {len(strong)} host hooks are the firmware's own" + "".join(f"; without {', '.join(v)} ({REASON[k]})" for k, v in left_out.items()))


if __name__ == "__main__":
    if len(sys.argv) != 4:
        raise SystemExit("usage: hooks_check.py IMAGE_DIR GENERATED_BOARD_DIR NAME")
    check(Path(sys.argv[1]), Path(sys.argv[2]), sys.argv[3])
