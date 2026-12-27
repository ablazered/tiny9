#!/usr/bin/env python3
"""Tests for tools/pack.py. Run from engine/ (tests/run.sh)."""
import os
import random
import struct
import subprocess
import sys
import tempfile
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
PACK = os.path.join(HERE, "..", "tools", "pack.py")
sys.path.insert(0, os.path.dirname(PACK))
import pack  # noqa: E402

failures = 0


def check(cond, what):
    global failures
    if not cond:
        failures += 1
        print(f"FAIL test_pack: {what}")


def deflate(data):
    co = zlib.compressobj(9, zlib.DEFLATED, -15)
    return co.compress(data) + co.flush()


def mk(type_=2, flags=0, xflags=0, min_eng=1, name=b"Hi", target=b"", cart_id=b"hi", raw=b"print(1)\n",
       raw_len=None, trailing=b""):
    strings = b"".join(bytes([len(x)]) + x for x in (name, target, cart_id))
    hlen = pack.FIXED.size + len(strings)
    body = (deflate(raw) if flags & 1 else raw) + trailing
    rl = len(raw) if raw_len is None else raw_len

    def head(crc):
        return pack.FIXED.pack(b"TCRT", 1, type_, flags, xflags, min_eng, hlen, len(body), rl, crc) + strings

    return head(zlib.crc32(raw, zlib.crc32(head(0)))) + body


def problems_of(data):
    return pack.problems(pack.parse(data))


def test_name_rule():
    forbidden = [0x00, 0x1F, 0x7F, 0x80, 0x9F, 0x61C, 0x2028, 0x2029, 0x200E, 0x200F, 0x202A, 0x202E,
                 0x2066, 0x2069, 0xFEFF, 0xFFFE, 0xFFFF]
    allowed = [0x20, 0x7E, 0xA0, 0x61B, 0x61D, 0x200D, 0x2027, 0x202F, 0x2065, 0x206A, 0xFEFE, 0xFFFD,
               0x1F600, 0x10FFFF]
    for cp in forbidden:
        try:
            pack.check_name("a" + chr(cp) + "b")
            check(False, f"U+{cp:04X} accepted in a name")
        except pack.CartError:
            pass
    for cp in allowed:
        try:
            pack.check_name(chr(cp))
        except pack.CartError as e:
            check(False, f"U+{cp:04X} rejected: {e}")


def test_dict():
    src = open(os.path.join(HERE, "..", "..", "examples", "lua-example", "main.lua"), "rb").read()
    head, body = pack.build("lua", "brk", "Brk", "", 1, True, src)
    on = pack.parse(head + body)
    check(on["flags"] & pack.FLAG_DICT1 and on["flags"] & pack.FLAG_DEFLATE and on["raw"] == src and not pack.problems(on), "dictionary cart reads back")
    head2, body2 = pack.build("lua", "brk", "Brk", "", 1, True, src, use_dict=False)
    off = pack.parse(head2 + body2)
    check(not off["flags"] & pack.FLAG_DICT1 and off["raw"] == src and len(body) < len(body2), "--no-dict gives the plain deflate cart, larger")
    h3, b3 = pack.build("lua", "hi", "Hi", "", 1, True, random.Random(7).randbytes(64))
    check(pack.parse(h3 + b3)["flags"] == 0, "a body that does not shrink stays stored, without the dictionary flag")
    h4, b4 = pack.build("wasm", "w", "W", "", 1, True, b"\0asm\1\0\0\0" + src)
    check(not pack.parse(h4 + b4)["flags"] & pack.FLAG_DICT1, "only Lua carts use the dictionary")
    check(len(problems_of(mk(flags=pack.FLAG_DICT1))) == 1, "dictionary flag without deflate is a problem")


def test_compiled():
    module = b"\0asm\1\0\0\0"
    for on in (False, True):
        head, body = pack.build("wasm", "w", "W", "", 1, True, module, compiled=on)
        check(pack.parse(head + body)["xflags"] == int(on) and problems_of(head + body) == [], f"compiled={on}: xflags")
        with_code = pack.aot_cart(head + body, b"code" * 8, "esp32s3", 65536)
        check(pack.parse(with_code)["xflags"] == int(on), f"compiled={on}: xflags of the cart with machine code")
    for kind, cart_id, target in (("lua", "hi", ""), ("data", "", "chip8")):
        try:
            pack.build(kind, cart_id, "Hi", target, 1, True, b"print(1)", compiled=True)
            check(False, f"--compiled accepted for {kind}")
        except pack.CartError:
            pass


def test_info():
    ok = mk()
    check(problems_of(ok) == [], "valid stored cart reports a problem")
    check(problems_of(mk(xflags=0xFF)) == [], "ignorable flags reported")
    check(problems_of(mk(flags=1, raw=b"x" * 100)) == [], "valid deflate cart reports a problem")
    check(problems_of(mk(type_=3, target=b"chip8", cart_id=b"")) == [], "valid data cart reports a problem")
    x = b"x" * 100
    bad = {
        "stored raw_len mismatch": mk(raw_len=99),
        "deflate raw_len mismatch": mk(flags=1, raw=x, raw_len=99),
        "bytes after the deflate stream": mk(flags=1, raw=x, trailing=b"\0\0"),
        "unknown flag": mk(flags=2),
        "unknown flag with deflate": mk(flags=0x81, raw=x),
        "type 0": mk(type_=0),
        "type 4": mk(type_=4),
        "newer engine": mk(min_eng=2),
        "lua with target": mk(target=b"chip8"),
        "lua without id": mk(cart_id=b""),
        "wasm with target and id": mk(type_=1, target=b"chip8"),
        "data with id": mk(type_=3, target=b"chip8", cart_id=b"hi"),
        "data without target": mk(type_=3, cart_id=b""),
        "bad id character": mk(cart_id=b"Hi"),
        "non-ASCII id": mk(cart_id="прог".encode()),
        "forbidden name character": mk(name="a\u200eb".encode()),
        "name is not UTF-8": mk(name=b"\xff"),
        "name longer than 64": mk(name=b"n" * 65),
    }
    for what, data in bad.items():
        got = problems_of(data)
        check(len(got) == 1, f"{what}: {len(got)} problems {got}")
    damaged = bytearray(ok)
    damaged[-1] ^= 1
    check(len(problems_of(bytes(damaged))) == 1, "flipped body byte: crc32 mismatch")
    check(len(problems_of(mk(type_=3, target=b"chip8", cart_id=b"", min_eng=5, flags=2, raw_len=1))) == 3,
          "several problems are all reported")


def test_needs():
    raw = b"print(1)\n"
    plain = b"".join(pack.build("lua", "hi", "Hi", "", 1, False, raw))
    n = b"".join(pack.build("lua", "hi", "Hi", "", 1, False, raw, None, None, (128, 128, 300, 0)))
    h = pack.parse(n)
    check(h["needs"] == [(128, 128, 300, 0)] and h["tlvs"] == [(2, 8)], f"needs record: {h['needs']} {h['tlvs']}")
    check(len(n) == len(plain) + 11, "the record is 11 bytes")
    check(bytes([2, 8, 0, 128, 0, 128, 0, 0x2c, 1, 0, 0]) in n, "record bytes: tag 2, length 8, four little-endian u16")
    check(problems_of(n) == [], "a cart with needs has no problems")
    none = pack.parse(b"".join(pack.build("lua", "hi", "Hi", "", 1, False, raw, None, None, (0, 0, 0, 0))))
    check(none["needs"] == [], "all zero: no record")
    both = b"".join(pack.build("lua", "hi", "Hi", "", 1, False, raw, 3, None, (400, 240, 0, 64)))
    check(pack.parse(both)["versions"] == [3] and pack.parse(both)["needs"] == [(400, 240, 0, 64)], "version and needs together")
    for bad in ((128, 0, 0, 0), (0, 128, 0, 0), (70000, 1, 0, 0), (0, 0, -1, 0)):
        try:
            pack.build("lua", "hi", "Hi", "", 1, False, raw, None, None, bad)
            check(False, f"needs {bad} accepted")
        except pack.CartError:
            pass


def test_version():
    raw = b"print(1)\n"
    plain = pack.build("lua", "hi", "Hi", "", 1, False, raw)
    v7 = pack.build("lua", "hi", "Hi", "", 1, False, raw, 7)
    check(pack.parse(b"".join(plain))["versions"] == [], "no --version: no record")
    h = pack.parse(b"".join(v7))
    check(h["versions"] == [7] and h["tlvs"] == [(1, 4)], f"version 7 record: {h['versions']} {h['tlvs']}")
    check(len(b"".join(v7)) == len(b"".join(plain)) + 7, "the record is 7 bytes")
    check(problems_of(b"".join(v7)) == [], "a cart with a version has no problems")
    check(v7[0][-7:] == bytes([1, 4, 0, 7, 0, 0, 0]), f"record bytes {v7[0][-7:].hex()}")
    top = pack.parse(b"".join(pack.build("lua", "hi", "Hi", "", 1, False, raw, 0xFFFFFFFF)))
    check(top["versions"] == [0xFFFFFFFF], "version 2^32-1 survives")
    zero = pack.parse(b"".join(pack.build("lua", "hi", "Hi", "", 1, False, raw, 0)))
    check(zero["versions"] == [0], "an explicit version 0 is written")
    for bad in (-1, 1 << 32):
        try:
            pack.build("lua", "hi", "Hi", "", 1, False, raw, bad)
            check(False, f"version {bad} accepted")
        except pack.CartError:
            pass
    for what, data in (("short record", mk_with_tlv(bytes([1, 2, 0, 7, 0]))),
                       ("twice", mk_with_tlv(bytes([1, 4, 0, 1, 0, 0, 0, 1, 4, 0, 2, 0, 0, 0])))):
        got = problems_of(data)
        check(len(got) == 1 and "version" in got[0], f"{what}: {got}")


def mk_with_tlv(tlv):
    strings = b"".join(bytes([len(x)]) + x for x in (b"Hi", b"", b"hi")) + tlv
    hlen = pack.FIXED.size + len(strings)
    raw = b"x"

    def head(crc):
        return pack.FIXED.pack(b"TCRT", 1, 2, 0, 0, 1, hlen, 1, 1, crc) + strings

    return head(zlib.crc32(raw, zlib.crc32(head(0)))) + raw


def test_version_option():
    with tempfile.TemporaryDirectory() as tmp:
        src, out = os.path.join(tmp, "a.lua"), os.path.join(tmp, "a.t9")
        with open(src, "w") as f:
            f.write("print(1)\n")
        base = [sys.executable, PACK, "--type", "lua", "--id", "a", "--name", "A"]
        r = subprocess.run(base + ["--version", "12", src, out], capture_output=True, text=True)
        check(r.returncode == 0, f"--version 12: exit {r.returncode} {r.stderr}")
        info = subprocess.run([sys.executable, PACK, "--info", out], capture_output=True, text=True).stdout
        check("version:    12" in info and "tag 1 (4 bytes)" in info, f"--info shows the version: {info}")
        r = subprocess.run(base + ["--version", "4294967296", src, out], capture_output=True, text=True)
        check(r.returncode != 0 and "version" in r.stderr, "--version above u32 is refused")


def test_info_command():
    with tempfile.TemporaryDirectory() as tmp:
        for data, want in ((mk(), 0), (mk(flags=2), 1)):
            path = os.path.join(tmp, "c.t9")
            with open(path, "wb") as f:
                f.write(data)
            r = subprocess.run([sys.executable, PACK, "--info", path], capture_output=True, text=True)
            check(r.returncode == want, f"--info exit code {r.returncode}, want {want}")


def pack_cli(tmp, source, *flags, kind="lua"):
    src, out = os.path.join(tmp, "g.lua"), os.path.join(tmp, "g.t9")
    with open(src, "w", encoding="utf-8") as f:
        f.write(source)
    r = subprocess.run([sys.executable, PACK, "--type", kind, "--id", "g", "--name", "G", *flags, src, out], capture_output=True, text=True)
    return r, out


def test_help_fields():
    with tempfile.TemporaryDirectory() as tmp:
        r, out = pack_cli(tmp, "-- how: Climb \u0434\u0430.\n--   Twice.\n-- controls: A=jump left/right=move\nprint(1)\n")
        check(r.returncode == 0, f"help comments: exit {r.returncode} {r.stderr}")
        h = pack.parse(open(out, "rb").read())
        check(h["helps"] == {"how": ["Climb \u0434\u0430.\nTwice.".encode()], "controls": [b"A=jump left/right=move"], "difficulty": [], "made-with": []}, f"help texts: {h['helps']}")
        check(pack.problems(h) == [], f"no problems: {pack.problems(h)}")
        check([t for t, _ in h["tlvs"]] == [4, 5], f"records 4, 5: {h['tlvs']}")
        r, out = pack_cli(tmp, "-- how: from the comment\nprint(1)\n", "--how", "from the flag", "--controls", "B=fire")
        h = pack.parse(open(out, "rb").read())
        check(h["helps"]["how"] == [b"from the flag"] and h["helps"]["controls"] == [b"B=fire"], "a flag beats the comment")
        info = subprocess.run([sys.executable, PACK, "--info", out], capture_output=True, text=True).stdout
        check("how:" in info and "from the flag" in info, f"--info prints the texts: {info}")
        r, out = pack_cli(tmp, "print(1)\n")
        check(r.returncode == 0 and pack.parse(open(out, "rb").read())["tlvs"] == [], "no comments, no records (an old cart stays as it was)")
        r, _ = pack_cli(tmp, "-- how: " + "x" * 481 + "\n")
        check(r.returncode != 0 and "how is 481 bytes" in r.stderr, f"a how of 481 bytes is refused: {r.stderr}")
        r, _ = pack_cli(tmp, "-- how: " + "\u0434" * 240 + "\n")
        check(r.returncode == 0, "240 Cyrillic letters = 480 bytes fit")
        r, _ = pack_cli(tmp, "print(1)\n", "--how", "bad \x01 control")
        check(r.returncode != 0 and "forbidden" in r.stderr, f"a control character is refused: {r.stderr}")
        r, out = pack_cli(tmp, "print(1)\n", "--how", "G", kind="wasm")
        check(r.returncode == 0 and pack.parse(open(out, "rb").read())["helps"]["how"] == [b"G"], "a WASM cart takes the texts from flags")
        r, out = pack_cli(tmp, "-- how: not read from a WASM file\n", kind="wasm")
        check(pack.parse(open(out, "rb").read())["tlvs"] == [], "comments are read for Lua only")
    with tempfile.TemporaryDirectory() as tmp:
        r, out = pack_cli(tmp, "-- difficulty: Easy,  normal\n--   hard\nprint(1)\n")
        h = pack.parse(open(out, "rb").read())
        check(r.returncode == 0 and h["helps"]["difficulty"] == [b"Easy normal hard"] and [t for t, _ in h["tlvs"]] == [7], f"difficulty from the comment, names normalized: {h['helps']} {r.stderr}")
        check(pack.problems(h) == [], f"difficulty cart has no problems: {pack.problems(h)}")
        r, out = pack_cli(tmp, "-- difficulty: a b\n", "--difficulty", "easy hard")
        check(pack.parse(open(out, "rb").read())["helps"]["difficulty"] == [b"easy hard"], "a flag beats the comment")
        r, out = pack_cli(tmp, "print(1)\n", "--difficulty", "\u041b\u0451\u0433\u043a\u043e \u0422\u0440\u0443\u0434\u043d\u043e", kind="wasm")
        check(r.returncode == 0 and pack.parse(open(out, "rb").read())["helps"]["difficulty"] == ["\u041b\u0451\u0433\u043a\u043e \u0422\u0440\u0443\u0434\u043d\u043e".encode()], "a WASM cart takes the names from the flag")
        for bad in ("only", "a b c d e f", "easy " + "w" * 17, "a\x01 b"):
            r, _ = pack_cli(tmp, "print(1)\n", "--difficulty", bad)
            check(r.returncode != 0 and "difficulty" in r.stderr, f"{bad!r} is refused: {r.stderr}")
        r, _ = pack_cli(tmp, "-- difficulty: " + "ab " * 22 + "\n")
        check(r.returncode != 0 and "difficulty" in r.stderr, f"a list over 64 bytes is refused: {r.stderr}")
    with tempfile.TemporaryDirectory() as tmp:
        r, out = pack_cli(tmp, "-- made-with: Example Tool 1.0\n--   (CLI)\nprint(1)\n")
        h = pack.parse(open(out, "rb").read())
        check(r.returncode == 0 and h["helps"]["made-with"] == [b"Example Tool 1.0 (CLI)"] and [t for t, _ in h["tlvs"]] == [8] and pack.problems(h) == [], f"made-with from the comment, continued line joined: {h['helps']} {r.stderr}")
        r, out = pack_cli(tmp, "-- made-with: a\n", "--made-with", "Example Tool 2.0 (CLI)")
        check(pack.parse(open(out, "rb").read())["helps"]["made-with"] == [b"Example Tool 2.0 (CLI)"], "a flag beats the comment")
        r, out = pack_cli(tmp, "print(1)\n", "--made-with", "\u0418\u0418", kind="wasm")
        check(r.returncode == 0 and pack.parse(open(out, "rb").read())["helps"]["made-with"] == ["\u0418\u0418".encode()], "a WASM cart takes the line from the flag")
        r, _ = pack_cli(tmp, "-- made-with: " + "x" * 49 + "\n")
        check(r.returncode != 0 and "made-with" in r.stderr, f"49 bytes are refused: {r.stderr}")
        r, out = pack_cli(tmp, "print(1)\n", "--made-with", "a\nb")
        check(pack.parse(open(out, "rb").read())["helps"]["made-with"] == [b"a b"], "a line feed in the flag joins the lines")
        r, _ = pack_cli(tmp, "print(1)\n", "--made-with", "a\tb")
        check(r.returncode != 0 and "made-with" in r.stderr, f"a tab is refused: {r.stderr}")
        check(pack.parse(open(pack_cli(tmp, "print(1)\n")[1], "rb").read())["helps"]["made-with"] == [], "no line, no record: an old cart stays valid")
    check("made-with" in " ".join(pack.problems(pack.parse(mk_with_tlv(bytes([8, 3, 0]) + b"a\nb")))), "a line feed in a made-with record is a problem")
    check("difficulty" in " ".join(pack.problems(pack.parse(mk_with_tlv(bytes([7, 4, 0]) + b"a  b")))), "two spaces in a record is a problem")
    check("difficulty" in " ".join(pack.problems(pack.parse(mk_with_tlv(bytes([7, 5, 0]) + b"a\nb c")))), "a line feed in a record is a problem")
    dup = mk_with_tlv(bytes([4, 1, 0, 97, 4, 1, 0, 98]))
    check("how record twice" in pack.problems(pack.parse(dup)), "a repeated record is a problem")
    check("how" in " ".join(pack.problems(pack.parse(mk_with_tlv(bytes([4, 1, 0, 0xff]))))), "invalid UTF-8 is a problem")
    check("how" in " ".join(pack.problems(pack.parse(mk_with_tlv(bytes([4, 0, 0]))))), "an empty record is a problem")


def test_opens():
    with tempfile.TemporaryDirectory() as tmp:
        r, out = pack_cli(tmp, "print(1)\n", "--opens", "gb gbc", kind="wasm")
        h = pack.parse(open(out, "rb").read())
        check(r.returncode == 0 and h["opens"] == [b"gb gbc"] and [t for t, _ in h["tlvs"]] == [9] and pack.problems(h) == [], f"opens record: {h['opens']} {r.stderr}")
        check(pack.parse(open(pack_cli(tmp, "print(1)\n", kind="wasm")[1], "rb").read())["opens"] == [], "no flag, no record")
        for bad in ("GB", "gb  gbc", " gb", "a b c d e f g h i", "123456789", "g.b"):
            r, _ = pack_cli(tmp, "print(1)\n", "--opens", bad, kind="wasm")
            check(r.returncode != 0 and "opens" in r.stderr, f"--opens {bad!r} is refused: {r.stderr}")
        r, out = pack_cli(tmp, "ROM", "--file-ext", "gb", kind="data", )
        check(r.returncode != 0, f"a data cart needs a target: {r.stderr}")
        src, out = os.path.join(tmp, "r.gb"), os.path.join(tmp, "r.t9")
        open(src, "wb").write(b"ROM")
        r = subprocess.run([sys.executable, PACK, "--type", "data", "--target", "emu", "--name", "R", "--file-ext", "gb", src, out], capture_output=True, text=True)
        h = pack.parse(open(out, "rb").read())
        check(r.returncode == 0 and h["files"] == [b"gb"] and pack.problems(h) == [], f"file record: {h['files']} {r.stderr}")
        r = subprocess.run([sys.executable, PACK, "--type", "wasm", "--id", "g", "--name", "R", "--file-ext", "gb", src, out], capture_output=True, text=True)
        check(r.returncode != 0 and "file-ext" in r.stderr, f"a program cart is not a file: {r.stderr}")
    check("opens" in " ".join(pack.problems(pack.parse(mk_with_tlv(bytes([9, 3, 0]) + b"G b")))), "a bad opens record is a problem")
    check("opens" in " ".join(pack.problems(pack.parse(mk_with_tlv(bytes([9, 1, 0, 97, 9, 1, 0, 98]))))), "two opens records are a problem")


def test_screen_line():
    with tempfile.TemporaryDirectory() as tmp:
        for src, flags, want in (("-- screen: 400x240\nfunction _draw() end\n", (), (400, 240, 0, 0)), ("-- screen:  128x64 \nfunction _draw() end\n", ("--min-heap", "300"), (128, 64, 300, 0)),
                                 ("-- screen: 400x240\nfunction _draw() end\n", ("--screen", "200x100"), (200, 100, 0, 0)), ("-- screen: 0x240\nfunction _draw() end\n", (), None),
                                 ("-- screen: 400x240 now\nfunction _draw() end\n", (), None), ("-- screen: 70000x10\nfunction _draw() end\n", (), None)):
            r, out = pack_cli(tmp, src, *flags, kind="lua")
            h = pack.parse(open(out, "rb").read())
            check(r.returncode == 0 and [tuple(n) for n in h["needs"]] == ([want] if want else []), f"the source comment {src.splitlines()[0]!r} gives the needs record {want}: {h['needs']} {r.stderr}")
        for src, flags, want, minimum in (("-- screen: min 400x240\nfunction _draw() end\n", (), (400, 240, 0, 0), True), ("function _draw() end\n", ("--screen-min", "300x200"), (300, 200, 0, 0), True),
                                          ("-- screen: min 400x240\nfunction _draw() end\n", ("--screen", "200x100"), (200, 100, 0, 0), False), ("-- screen: min 0x240\nfunction _draw() end\n", (), None, False),
                                          ("-- screen: min  400x240\nfunction _draw() end\n", (), None, False), ("-- screen: minimum 400x240\nfunction _draw() end\n", (), None, False)):
            r, out = pack_cli(tmp, src, *flags, kind="lua")
            h = pack.parse(open(out, "rb").read())
            check(r.returncode == 0 and [tuple(n) for n in h["needs"]] == ([want] if want else []) and h["needs_min"] == ([minimum] if want else []) and pack.problems(h) == [] and h["min_engine"] == 1,
                  f"{src.splitlines()[0]!r} {flags}: needs {want}, minimum {minimum}, min_engine 1: {h['needs']} {h['needs_min']} {h['min_engine']} {r.stderr}")
        r, out = pack_cli(tmp, "function _draw() end\n", "--screen", "400x240", "--screen-min", "400x240", kind="lua")
        check(r.returncode != 0 and "exclude" in r.stderr, f"--screen and --screen-min together are refused: {r.stderr}")


def test_hints():
    with tempfile.TemporaryDirectory() as tmp:
        r, out = pack_cli(tmp, "print(1)\n", "--hints", kind="wasm")
        h = pack.parse(open(out, "rb").read())
        check(r.returncode == 0 and h["hints"] == [b"\x01"] and [t for t, _ in h["tlvs"]] == [11] and pack.problems(h) == [], f"hints record: {h['hints']} {r.stderr}")
        check(pack.parse(open(pack_cli(tmp, "print(1)\n", kind="wasm")[1], "rb").read())["hints"] == [], "no flag, no record")
        for src, want in (("-- hints: yes\nfunction _draw() end\n", 1), ("-- how: x\n-- hints:  yes \nfunction _draw() end\n", 1), ("-- hints: no\nfunction _draw() end\n", 0),
                          ("-- hints: yes please\nfunction _draw() end\n", 0), ("function _draw() end\n-- hints: yes\n", 0)):
            r, out = pack_cli(tmp, src, kind="lua")
            check(r.returncode == 0 and len(pack.parse(open(out, "rb").read())["hints"]) == want, f"the source comment {src.splitlines()[0]!r} gives {want} record(s): {r.stderr}")
        s2, o2 = os.path.join(tmp, "r.bin"), os.path.join(tmp, "r.t9")
        open(s2, "wb").write(b"ROM")
        r = subprocess.run([sys.executable, PACK, "--type", "data", "--target", "emu", "--name", "R", "--hints", s2, o2], capture_output=True, text=True)
        check(r.returncode != 0 and "hints" in r.stderr, f"a data cart has no zone to declare: {r.stderr}")
    check("hints" in " ".join(pack.problems(pack.parse(mk_with_tlv(bytes([11, 1, 0, 2]))))), "a hints record of another value is a problem")
    check("hints" in " ".join(pack.problems(pack.parse(mk_with_tlv(bytes([11, 1, 0, 1, 11, 1, 0, 1]))))), "two hints records are a problem")


def test_shelf():
    with tempfile.TemporaryDirectory() as tmp:
        r, out = pack_cli(tmp, "print(1)\n", "--shelf", "Game Boy", kind="wasm")
        h = pack.parse(open(out, "rb").read())
        check(r.returncode == 0 and h["shelves"] == [b"Game Boy"] and [t for t, _ in h["tlvs"]] == [6] and pack.problems(h) == [], f"shelf record: {h['shelves']} {r.stderr}")
        r, out = pack_cli(tmp, "-- shelf:  DOS \nfunction _draw() end\n")
        check(r.returncode == 0 and pack.parse(open(out, "rb").read())["shelves"] == [b"DOS"], f"the source comment gives the shelf, trimmed: {r.stderr}")
        r, out = pack_cli(tmp, "-- shelf: Classics\nfunction _draw() end\n", "--shelf", "Demakes")
        check(pack.parse(open(out, "rb").read())["shelves"] == [b"Demakes"], "a flag beats the comment")
        r, out = pack_cli(tmp, "function _draw() end\n-- shelf: late\n")
        check(pack.parse(open(out, "rb").read())["shelves"] == [], "a comment below the code is not read")
        r, out = pack_cli(tmp, "print(1)\n", "--shelf", "\u041a\u043b\u0430\u0441\u0441\u0438\u043a\u0430", kind="wasm")
        check(r.returncode == 0 and pack.parse(open(out, "rb").read())["shelves"] == ["\u041a\u043b\u0430\u0441\u0441\u0438\u043a\u0430".encode()], "any characters: the limit counts bytes")
        for bad in ("x" * 33, "\u0436" * 17, "a\x01b", "a\nb", "\u202eab"):
            r, _ = pack_cli(tmp, "print(1)\n", "--shelf", bad, kind="wasm")
            check(r.returncode != 0 and "shelf" in r.stderr, f"{bad!r} is refused: {r.stderr}")
        r, _ = pack_cli(tmp, "-- shelf: " + "x" * 33 + "\n")
        check(r.returncode != 0 and "shelf" in r.stderr, f"a comment shelf over 32 bytes is refused: {r.stderr}")
        r, out = pack_cli(tmp, "-- shelf: " + "y" * 32 + "\nfunction _draw() end\n")
        check(r.returncode == 0, "32 bytes fit")
    check("shelf" in " ".join(pack.problems(pack.parse(mk_with_tlv(bytes([6, 0, 0]))))), "an empty shelf record is a problem")
    check("shelf" in " ".join(pack.problems(pack.parse(mk_with_tlv(bytes([6, 1, 0, 65, 6, 1, 0, 66]))))), "two shelf records are a problem")


def test_identity_from_source():
    with tempfile.TemporaryDirectory() as tmp:
        src, out = os.path.join(tmp, "s.lua"), os.path.join(tmp, "s.t9")
        with open(src, "w", encoding="utf-8") as f:
            f.write("-- name: Air Hockey\n-- id: air-hockey\nfunction _draw() end\n")
        r = subprocess.run([sys.executable, PACK, "--type", "lua", src, out], capture_output=True, text=True)
        h = pack.parse(open(out, "rb").read()) if r.returncode == 0 else {}
        check(h.get("strings") == [b"Air Hockey", b"", b"air-hockey"], f"id and name from the source: {r.stderr} {h.get('strings')}")
        r = subprocess.run([sys.executable, PACK, "--type", "lua", "--id", "other", src, out], capture_output=True, text=True)
        h = pack.parse(open(out, "rb").read()) if r.returncode == 0 else {}
        check(h.get("strings") == [b"Air Hockey", b"", b"other"], f"the flag overrides the line: {r.stderr} {h.get('strings')}")


def test_ranged():
    rng = random.Random(7)
    noise = bytes(rng.randrange(256) for _ in range(600 * 1024))
    with tempfile.TemporaryDirectory() as tmp:
        src, out = os.path.join(tmp, "rom.bin"), os.path.join(tmp, "rom.t9")
        def run(body, *flags, kind="data"):
            with open(src, "wb") as f:
                f.write(body)
            ident = ["--target", "emu"] if kind == "data" else ["--id", "g"]
            return subprocess.run([sys.executable, PACK, "--type", kind, "--name", "ROM", *ident, *flags, src, out], capture_output=True, text=True)
        r = run(noise)
        h = pack.parse(open(out, "rb").read())
        check(r.returncode == 0 and h["flags"] & pack.FLAG_RANGED and not h["flags"] & pack.FLAG_DEFLATE, f"a 600 KB body that does not shrink is ranged: {r.stderr}")
        check(h["min_engine"] == 1 and h["body_len"] == h["raw_len"] == len(noise) and h["raw"] == noise and not pack.problems(h), "ranged: min_engine 1, the body is stored raw and the CRC is right")
        check(" ranged" in subprocess.run([sys.executable, PACK, "--info", out], capture_output=True, text=True).stdout, "--info says ranged")
        run(b"abc" * 400000)
        h = pack.parse(open(out, "rb").read())
        check(not h["flags"] & pack.FLAG_RANGED and h["flags"] & pack.FLAG_DEFLATE and h["min_engine"] == 1, "a body that deflates into the window is not ranged")
        run(b"abc" * 500000)
        h = pack.parse(open(out, "rb").read())
        check(h["flags"] == pack.FLAG_RANGED | pack.FLAG_DEFLATE and h["min_engine"] == 1 and h["raw"] == b"abc" * 500000 and not pack.problems(h), "a body over the data window is ranged however small it deflates")
        run(b"abc" * 400000, "--ranged")
        h = pack.parse(open(out, "rb").read())
        check(h["flags"] == pack.FLAG_RANGED | pack.FLAG_DEFLATE and h["min_engine"] == 1 and h["raw"] == b"abc" * 400000 and h["crc_ok"] and h["body_len"] < 3000 and not pack.problems(h), "--ranged forces it, deflated in blocks, the CRC-32 covers the stored body")
        run(b"small", "--ranged", "--no-compress")
        check(pack.parse(open(out, "rb").read())["flags"] == pack.FLAG_RANGED, "--ranged --no-compress stores it raw")
        run(b"small" * 1000, "--ranged")
        h = pack.parse(open(out, "rb").read())
        check(h["flags"] == pack.FLAG_RANGED | pack.FLAG_DEFLATE and open(out, "rb").read()[h["header_len"]] == pack.BLOCK_LOG2 and h["body_len"] < h["raw_len"] and h["raw"] == b"small" * 1000, "--ranged on a small body is one block")
        rng2 = random.Random(5)
        mixed = b"".join(bytes(rng2.randrange(256) for _ in range(65536)) if i == 1 else b"xy" * 32768 for i in range(3)) + b"tail"
        run(mixed, "--ranged")
        h = pack.parse(open(out, "rb").read())
        data = open(out, "rb").read()
        offs = struct.unpack_from("<5I", data, h["header_len"] + 1)
        check(h["raw"] == mixed and offs[2] - offs[1] == 65536 and offs[1] - offs[0] < 65536 and offs[4] - offs[3] == 4 and not pack.problems(h), "a block that does not shrink is stored as it is, the last block is shorter")
        bad = bytearray(data)
        bad[h["header_len"] + 5] ^= 1
        try:
            pack.parse(bytes(bad))
            check(False, "a damaged table is refused")
        except pack.CartError:
            check(True, "a damaged table is refused")
        run(noise[:1000], "--no-compress")
        check(not pack.parse(open(out, "rb").read())["flags"] & pack.FLAG_RANGED, "a small raw body is not ranged")
        r = run(b"print(1)\n", "--ranged", kind="lua")
        check(r.returncode != 0 and "ranged" in r.stderr, f"a program cannot be ranged: {r.stderr}")
    flagged = mk(type_=3, flags=pack.FLAG_RANGED, min_eng=2, target=b"emu", cart_id=b"", raw=b"data")
    check(len(problems_of(flagged)) == 1 and "needs engine 2" in problems_of(flagged)[0], "a ranged cart of a later engine is a problem")
    check("ranged" in " ".join(problems_of(mk(type_=2, flags=pack.FLAG_RANGED, min_eng=1))), "ranged on a program is a problem")
    check("ranged" in " ".join(problems_of(mk(type_=3, flags=pack.FLAG_RANGED | pack.FLAG_PACKS, min_eng=1, target=b"emu", cart_id=b""))), "ranged with packs is a problem")


def test_wasm_size():
    def module(n):
        pad = b"\x00" + (n).to_bytes(4, "little")
        payload = b"\x03pad" + bytes(n)
        size = len(payload)
        leb = bytearray()
        while True:
            b = size & 0x7F
            size >>= 7
            leb.append(b | (0x80 if size else 0))
            if not size:
                break
        return b"\x00asm\x01\x00\x00\x00\x00" + bytes(leb) + payload
    for n in (1000, 200 * 1024):
        head, _ = pack.build("wasm", "m", "M", "", 1, True, module(n))
        check(pack.parse(head + _)["min_engine"] == 1, f"a wasm module of {n} bytes has min_engine 1")


test_wasm_size()
test_ranged()
test_name_rule()
test_help_fields()
test_shelf()
test_identity_from_source()
test_screen_line()
test_hints()
test_opens()
test_info()
test_dict()
test_compiled()
test_info_command()
test_version()
test_needs()
test_version_option()
if failures:
    sys.exit(f"test_pack: {failures} failure(s)")
print("test_pack: all tests passed")
