#!/usr/bin/env python3
"""Tests of the `tiny9` CLI: check on tests/examples, JSON/PNG/GIF/cart outputs.
usage: python3 tests/test_kit.py [path/to/tiny9]    (stdlib only, scratch files go to cli/build/test)"""
import base64, json, os, re, struct, subprocess, sys, zlib
from pathlib import Path

KIT = Path(__file__).resolve().parent.parent
ENGINE = KIT.parent / "engine"
TINY = sys.argv[1] if len(sys.argv) > 1 else str(KIT / "dist" / "tiny9-linux-x86_64")
WORK = KIT / "build" / "test"
ROOT = KIT.parent
WORK.mkdir(parents=True, exist_ok=True)
fails = []


def check(cond, what):
    print(("ok   " if cond else "FAIL ") + what)
    if not cond:
        fails.append(what)


def tiny9(*a, **kw):
    return subprocess.run([TINY, *map(str, a)], capture_output=True, text=True, encoding="utf-8", **kw)


def png_info(path):
    d = Path(path).read_bytes()
    assert d[:8] == b"\x89PNG\r\n\x1a\n", "png signature"
    pos, idat, ihdr = 8, b"", None
    while pos < len(d):
        n, tag = struct.unpack(">I4s", d[pos:pos + 8])
        body = d[pos + 8:pos + 8 + n]
        assert zlib.crc32(tag + body) == struct.unpack(">I", d[pos + 8 + n:pos + 12 + n])[0], "png chunk crc " + tag.decode()
        if tag == b"IHDR": ihdr = struct.unpack(">IIBBBBB", body)
        if tag == b"IDAT": idat += body
        pos += 12 + n
    w, h, depth, ctype = ihdr[:4]
    raw = zlib.decompress(idat)
    rs = (w + 7) // 8
    assert depth == 1 and ctype == 3 and len(raw) == (rs + 1) * h, "1-bit palette png layout"
    ink = sum(bin(~raw[y * (rs + 1) + 1 + x] & 0xFF).count("1") for y in range(h) for x in range(rs))
    return w, h, raw, rs


def ink_pixels(path):
    w, h, raw, rs = png_info(path)
    n = 0
    for y in range(h):
        row = raw[y * (rs + 1) + 1:(y + 1) * (rs + 1)]
        for x in range(w):
            n += not (row[x >> 3] >> (7 - (x & 7))) & 1
    return n


def gif_info(path):
    d = Path(path).read_bytes()
    assert d[:6] == b"GIF89a" and d[-1] == 0x3B, "gif header/trailer"
    w, h = struct.unpack("<HH", d[6:10])
    pos = 13 + 6
    frames, delay = 0, 0
    while d[pos] != 0x3B:
        if d[pos] == 0x21:
            lab = d[pos + 1]; pos += 2
            if lab == 0xF9: delay += struct.unpack("<H", d[pos + 2:pos + 4])[0]
            while d[pos]: pos += d[pos] + 1
            pos += 1
        elif d[pos] == 0x2C:
            frames += 1; pos += 10
            pos += 1
            while d[pos]: pos += d[pos] + 1
            pos += 1
        else:
            raise AssertionError("bad gif block %#x" % d[pos])
    return w, h, frames, delay


def lzw_decode_check(path):
    d = Path(path).read_bytes(); pos = 19
    while d[pos] != 0x3B:
        if d[pos] == 0x21:
            pos += 2
            while d[pos]: pos += d[pos] + 1
            pos += 1
            continue
        x, y, w, h = struct.unpack("<4H", d[pos + 1:pos + 9]); pos += 10
        mcs = d[pos]; pos += 1
        data = b""
        while d[pos]: data += d[pos + 1:pos + 1 + d[pos]]; pos += d[pos] + 1
        pos += 1
        clear, eoi = 1 << mcs, (1 << mcs) + 1
        table = {i: [i] for i in range(clear)}; nxt = eoi + 1; bits = mcs + 1; acc = nb = 0; out = []; prev = None; di = 0
        while True:
            while nb < bits and di < len(data): acc |= data[di] << nb; nb += 8; di += 1
            if nb < bits: return False
            code = acc & ((1 << bits) - 1); acc >>= bits; nb -= bits
            if code == clear: table = {i: [i] for i in range(clear)}; nxt = eoi + 1; bits = mcs + 1; prev = None; continue
            if code == eoi: break
            ent = table[code] if code in table else table[prev] + [table[prev][0]]
            out += ent
            if prev is not None and nxt < 4096: table[nxt] = table[prev] + [ent[0]]; nxt += 1
            if nxt == (1 << bits) and bits < 12: bits += 1
            prev = code
        if len(out) != w * h: return False
    return True


def run_report(game, out, *extra):
    r = tiny9("run", game, "--out", out, *extra)
    return r, json.loads(r.stdout)


print("== tests/examples (check)")
for g in sorted((KIT / "tests" / "examples").glob("*.lua")):
    out = WORK / ("ex-" + g.stem)
    r = tiny9("check", g, "--out", out)
    rep = json.loads((out / "report.json").read_text())
    check(r.returncode == 0 and "RESULT: PASS" in r.stdout, f"{g.name}: PASS (rc={r.returncode}) problems={rep['problems']}")
    check(rep["chip"]["worst_ms"] > 0 and rep["screen"]["distinct_images"] > 1 and rep["screen"]["changed_with_input"] is True, f"{g.name}: chip numbers, screen changes with input")
    shots = [out / f"f{n}.png" for n in (60, 300, 900, 1500)]
    sw, sh = rep["screen"]["width"] * 2, rep["screen"]["height"] * 2
    check(all(s.exists() and png_info(s)[:2] == (sw, sh) and ink_pixels(s) > 0 for s in shots), f"{g.name}: 4 PNG shots {sw}x{sh} with ink")
    check((out / "contact.png").exists() and png_info(out / "contact.png")[0] == sw + 4, f"{g.name}: contact sheet")

rows = WORK / "rows.lua"
rows.write_text("-- how: Move the box\n-- controls: dpad=move\nf, x = 0, 0\nfunction _update() f = f + 1 if btn(1) then x = (x + 4) % 380 end if btn(0) then x = (x + 376) % 380 end end\nfunction _draw() cls(f % 2 * 7) rectfill(x, 100, x + 19, 119, 7 - f % 2 * 7) end\n")
r = tiny9("check", rows, "--out", WORK / "ex-ls027b7dh01")
rep = json.loads((WORK / "ex-ls027b7dh01" / "report.json").read_text())
c = rep["chip"]
check(rep["pass"] and "panel bus:" in r.stdout and "refresh capped at 30 Hz" in r.stdout, "bus: the text report has the panel bus line with the refresh cap")
check(c["panel_max_ms"] > 20 and c["frames_bus_limited"] == 0 and c["achieved_fps"] >= rep["fps"] - 0.3, f"bus: an LS027B7DH01 at 4 MHz keeps 30 fps with most rows changing ({c['panel_max_ms']} ms worst, {c['achieved_fps']} fps)")
def variant_file(name, **change):
    v = json.loads(subprocess.run([sys.executable, str(ROOT / "boards" / "tools" / "board_gen.py"), "--variants", str(ROOT / "boards" / "esp32s3-ls027b7dh01.json")], capture_output=True, text=True).stdout)
    v["variants"][0].update(change)
    p = WORK / name
    p.write_text(json.dumps(v))
    return p
slow = variant_file("slow-bus.json", bus_hz=1000000)
tiny9("check", rows, "--board", slow, "--out", WORK / "ex-slow")
rep = json.loads((WORK / "ex-slow" / "report.json").read_text()); c = rep["chip"]
check(rep["pass"] and c["frames_bus_limited"] > 100 and c["achieved_fps"] < 20, f"bus: a 1 MHz bus limits a game that changes most rows ({c['frames_bus_limited']} frames, {c['achieved_fps']} fps of {rep['fps']}); the verdict stays on computing")
slowrefresh = variant_file("slow-refresh.json", max_refresh_hz=10)
tiny9("check", KIT / "tests/examples/noughts.lua", "--board", slowrefresh, "--out", WORK / "ex-refresh")
rep = json.loads((WORK / "ex-refresh" / "report.json").read_text())
check(abs(rep["chip"]["achieved_fps"] - 10.0) < 0.2 and rep["chip"]["max_refresh_hz"] == 10, f"bus: a panel refresh cap of 10 Hz gives 10 fps ({rep['chip']['achieved_fps']})")
tiny9("check", KIT / "tests/examples/noughts.lua", "--out", WORK / "ex-quiet")
rep = json.loads((WORK / "ex-quiet" / "report.json").read_text())
check(rep["chip"]["frames_bus_limited"] == 0 and rep["chip"]["achieved_fps"] >= rep["fps"] - 0.1, "bus: a game that changes few rows is not limited")

print("== run: input script, shots, determinism")
g = KIT / "tests" / "examples" / "star-hunter.lua"
r1, a = run_report(g, WORK / "r1", "--frames", 200, "--keys", "0-30 right; 31 a; 40-60 right+a", "--shots", "60,200")
r2, b = run_report(g, WORK / "r2", "--frames", 200, "--keys", "0-30 right; 31 a; 40-60 right+a", "--shots", "60,200")
check(a["frames_run"] == 200 and len(a["shots"]) == 2 and a["pass"], "run: 200 frames, 2 shots")
check(a["screen"] == b["screen"] and a["chip"] == b["chip"], "run: same input, same result")
check((WORK / "r1/f200.png").read_bytes() == (WORK / "r2/f200.png").read_bytes(), "run: identical PNG bytes on a repeat")
r3, c = run_report(g, WORK / "r3", "--frames", 200, "--random", 5, "--shots", "200")
check(c["screen"]["frames_differing_from_idle"] > 0, "run: --random changes the screen")
fps50 = WORK / "fps50.lua"
fps50.write_text("function _init() set_fps(50) end function _update() end function _draw() cls() end\n")
for what, prog in (("Lua", fps50), ("WASM", ENGINE / "build" / "emu_prog.wasm")):
    if prog.exists():
        r50, f = run_report(prog, WORK / ("fps50-" + what), "--frames", 100)
        check(r50.returncode == 0 and f["fps"] == 50 and f["frames_run"] == 100 and abs(f["chip"]["budget_ms"] - 20.0) < 0.001, f"run: a {what} program at 50 updates a second: 100 frames, budget {f['chip']['budget_ms']} ms")
bad = tiny9("run", g, "--keys", "0-5 jump")
check(bad.returncode == 2 and "unknown button" in bad.stderr, "run: bad button name is a usage error")

print("== How to play texts (how / controls)")
bare = WORK / "bare.lua"; bare.write_text("x = 0 function _update() if btn(0) or btn(1) or btn(4) then x = (x + 7) % 380 end end function _draw() cls(0) rectfill(x, 100, x + 20, 140, 7) end\n")
r, rep = run_report(bare, WORK / "h1", "--frames", 30)
check(rep["pass"] and any("no How to play text: how, controls" in w for w in rep["warnings"]), f"check: a game without the texts gets a warning ({rep['warnings']})")
rc = tiny9("check", bare, "--out", WORK / "h1c")
check(rc.returncode == 0 and "WARNINGS" in rc.stdout and "no How to play text" in rc.stdout, "check: the warning is in the text report and does not fail the game")
part = WORK / "part.lua"; part.write_text("-- how: Stay alive.\nx = 0 function _update() if btn(0) or btn(1) or btn(4) then x = (x + 7) % 380 end end function _draw() cls(0) rectfill(x, 100, x + 20, 140, 7) end\n")
r, rep = run_report(part, WORK / "h2", "--frames", 30)
check(rep["warnings"] == ["no How to play text: controls. Put `-- how: ...` (one short item per line) and `-- controls: A=jump B=fire` comment lines at the top of the file (ai.md \"Help and capabilities\")"], f"check: only the missing fields are named ({rep['warnings']})")
rtc = WORK / "rt.lua"; rtc.write_text("-- how: h\nfunction _init() controls{A = 'jump'} end\nfunction _draw() cls(0) rectfill(x, 100, x + 20, 140, 7) end\n")
r, rep = run_report(rtc, WORK / "h3", "--frames", 30)
check(rep["warnings"] == [], f"check: controls{{}} at run time counts as the controls ({rep['warnings']})")
long = WORK / "long.lua"; long.write_text("-- how: " + "x" * 500 + "\n-- controls: A=x\nfunction _draw() cls(0) rectfill(0, 0, 40, 40, 7) end\n")
r, rep = run_report(long, WORK / "h4", "--frames", 30)
check(any("how text is longer than 480 bytes" in w for w in rep["warnings"]), f"check: a text over its limit is reported ({rep['warnings']})")
lw = WORK / "longw.lua"; lw.write_text("-- how: Ⓑ ring: dotted blocks turn solid\n--   Walk to the left side of the town and ring it\n-- controls: A=x\nfunction _draw() cls(0) rectfill(0, 0, 40, 40, 7) end\n")
r, rep = run_report(lw, WORK / "h4w", "--frames", 30)
check(sum("long How to play text" in w for w in rep["warnings"]) == 1 and any("Walk to the left side" in w for w in rep["warnings"]), f"check: a how item over 6 words is reported once, naming the first ({rep['warnings']})")
r, rep = run_report(KIT / "tests/examples/noughts.lua", WORK / "h4n", "--frames", 30)
check(not any("long How to play" in w for w in rep["warnings"]), "check: a short how list has no warning")
r = tiny9("pack", long, "--out", WORK / "pk3")
check(r.returncode == 1 and "too long" in r.stderr, "pack: a text over its limit is refused")
for g2 in sorted((KIT / "tests" / "examples").glob("*.lua")):
    out = WORK / ("hx-" + g2.stem)
    tiny9("check", g2, "--out", out)
    check(not [w for w in json.loads((out / "report.json").read_text())["warnings"] if "How to play" in w or "was cut" in w], f"{g2.name}: has how and controls")
r = tiny9("pack", KIT / "tests" / "examples" / "noughts.lua", "--out", WORK / "pk4")
cart2 = json.loads(r.stdout)["cart"]
pi = subprocess.run([sys.executable, str(ENGINE / "tools/pack.py"), "--info", cart2], capture_output=True, text=True)
check("problems:   none" in pi.stdout and "how:        'Two players take turns" in pi.stdout and "tag 4" in pi.stdout and "tag 5" in pi.stdout, "pack: the cart carries the how and controls texts")
ref = subprocess.run([sys.executable, str(ENGINE / "tools/pack.py"), "--type", "lua", "--id", "noughts", "--name", "Noughts and Crosses", str(KIT / "tests/examples/noughts.lua"), str(WORK / "ref.t9")], capture_output=True, text=True)
hl = struct.unpack("<H", Path(cart2).read_bytes()[10:12])[0]
check(ref.returncode == 0 and (WORK / "ref.t9").read_bytes()[24:hl] == Path(cart2).read_bytes()[24:hl], "pack: tiny9 pack writes the same strings and records as tools/pack.py (the deflate streams differ)")
dsrc = WORK / "diff.lua"; dsrc.write_text("-- name: Diff Test\n-- id: diff-test\n-- how: h\n-- controls: A=x\n-- difficulty: Easy, Normal  Hard\nx = 0 function _update() if btn(0) or btn(1) or btn(4) then x = (x + 7) % 380 end end function _draw() cls(0) rectfill(x, 100, x + 20 + 10 * difficulty(), 140, 7) end\n")
r = tiny9("pack", dsrc, "--out", WORK / "pk5")
dcart = json.loads(r.stdout)["cart"]
dref = subprocess.run([sys.executable, str(ENGINE / "tools/pack.py"), "--type", "lua", "--id", "diff-test", "--name", "Diff Test", str(dsrc), str(WORK / "dref.t9")], capture_output=True, text=True)
dh = struct.unpack("<H", Path(dcart).read_bytes()[10:12])[0]
dref_bytes = (WORK / "dref.t9").read_bytes()
dref_head = dref_bytes[24:struct.unpack("<H", dref_bytes[10:12])[0]]
dpi = subprocess.run([sys.executable, str(ENGINE / "tools/pack.py"), "--info", dcart], capture_output=True, text=True)
check(dref.returncode == 0 and "difficulty: 'Easy Normal Hard'" in dpi.stdout and dref_head == Path(dcart).read_bytes()[24:dh], "pack: tiny9 pack writes the difficulty record (0x07) like tools/pack.py")
r, rep = run_report(dsrc, WORK / "h5", "--frames", 30)
check(rep["warnings"] == [] and rep["pass"], f"check: a game with difficulty() and a valid list has no warning ({rep['warnings']})")
bad = WORK / "baddiff.lua"; bad.write_text("-- how: h\n-- controls: A=x\n-- difficulty: only\nfunction _draw() cls(0) rectfill(0, 0, 40, 40, 7) end\n")
r, rep = run_report(bad, WORK / "h6", "--frames", 30)
check(any("difficulty" in w and "dropped" in w for w in rep["warnings"]), f"check: a bad difficulty list is reported ({rep['warnings']})")
r = tiny9("pack", bad, "--out", WORK / "pk6")
check(r.returncode == 1 and "difficulty" in r.stderr, "pack: a bad difficulty list is refused")
usrc = WORK / "unused.lua"; usrc.write_text("-- how: h\n-- controls: A=x\n-- difficulty: easy normal hard\nfunction _draw() cls(0) rectfill(0, 0, 40, 40, 7) end\n")
r, rep = run_report(usrc, WORK / "h8", "--frames", 30)
check(any("never calls difficulty()" in w for w in rep["warnings"]), f"check: a declared difficulty the game never reads is reported ({rep['warnings']})")
HEAD = "-- how: h\n-- controls: A=x\n"
FACE = "x = 0 function _update() if btn(4) or btn(5) or btn(6) or btn(0) then x = (x + 7) % 380 end end "
nsrc = WORK / "nohints.lua"; nsrc.write_text(HEAD + FACE + "function _draw() cls(0) rectfill(x, 0, x + 40, 40, 7) end\n")
r, rep = run_report(nsrc, WORK / "h9", "--frames", 30)
check(any("never calls hints()" in w for w in rep["warnings"]), f"check: a game reading A, B and X without hints() is reported ({rep['warnings']})")
hsrc = WORK / "hints.lua"; hsrc.write_text(HEAD + "-- hints: yes\n" + FACE.replace("function _update() ", "function _update() hints{A = 'jump', B = 'fire', X = 'throw'} ") + "function _draw() cls(0) rectfill(x, 0, x + 40, 40, 7) end\n")
r, rep = run_report(hsrc, WORK / "h10", "--frames", 30)
check(not any("hints" in w for w in rep["warnings"]), f"check: a game with hints() gets no hints warning ({rep['warnings']})")
usrc2 = WORK / "undeclared.lua"; usrc2.write_text(HEAD + FACE.replace("function _update() ", "function _update() hints{A = 'jump', B = 'fire', X = 'throw'} ") + "function _draw() cls(0) rectfill(x, 0, x + 40, 40, 7) end\n")
r, rep = run_report(usrc2, WORK / "h10b", "--frames", 30)
check(any("does not declare the hint zone" in w for w in rep["warnings"]), f"check: hints() without `-- hints: yes` is reported ({rep['warnings']})")
dsrc2 = WORK / "declared-unused.lua"; dsrc2.write_text(HEAD + "-- hints: yes\n" + "function _draw() cls(0) rectfill(0, 0, 40, 40, 7) end\n")
r, rep = run_report(dsrc2, WORK / "h10c", "--frames", 30)
check(any("never calls hints()" in w and "stay empty" in w for w in rep["warnings"]), f"check: a declared hint zone that hints() never fills is reported ({rep['warnings']})")
r = tiny9("pack", hsrc, "--out", WORK / "pk-hints")
hcart = json.loads(r.stdout)["cart"]
hpi = subprocess.run([sys.executable, str(ENGINE / "tools/pack.py"), "--info", hcart], capture_output=True, text=True)
check("the hint zone is declared" in hpi.stdout and "problems:   none" in hpi.stdout, "pack: tiny9 pack writes the hint zone record (0x0B)")
two = WORK / "twobtn.lua"; two.write_text(HEAD + "x = 0 function _update() if btn(4) or btn(5) or btn(0) or btn(1) or btn(2) or btn(3) then x = (x + 7) % 380 end end function _draw() cls(0) rectfill(x, 0, x + 40, 40, 7) end\n")
r, rep = run_report(two, WORK / "h11", "--frames", 30)
check(not any("hints" in w for w in rep["warnings"]), f"check: a 2-button game with the d-pad needs no hints ({rep['warnings']})")
zsrc = WORK / "zone.lua"
for size, ok in (("min 400x240", False), ("400x240", False), ("min 400x228", True), ("400x228", True)):
    zsrc.write_text(hsrc.read_text().replace("-- hints: yes\n", f"-- hints: yes\n-- screen: {size}\n"))
    cart = Path(json.loads(tiny9("pack", zsrc, "--out", WORK / "zone-pk", "--force").stdout)["cart"])
    for f in (zsrc, cart):
        r = tiny9("check", f, "--out", WORK / "zone-out"); rep = json.loads((WORK / "zone-out" / "report.json").read_text())
        check(rep["pass"] is ok and (r.returncode == 0) is ok and ("400x228" in r.stdout and "does not start" in r.stdout) is not ok, f"check: {f.name} with hints and `-- screen: {size}` {'passes' if ok else 'is a problem'} ({r.stdout[:300]})")
lsrc = WORK / "longhint.lua"; lsrc.write_text(HEAD + "function _update() hints{A = 'jump over the wall'} end function _draw() cls(0) rectfill(0, 0, 40, 40, 7) end\n")
r, rep = run_report(lsrc, WORK / "h12", "--frames", 30)
check(any("jump over the wall" in w and "2 words" in w for w in rep["warnings"]), f"check: a hints() label over 2 words is reported ({rep['warnings']})")
msrc = WORK / "made.lua"; msrc.write_text("-- name: Made Test\n-- id: made-test\n-- how: h\n-- controls: A=x\n-- made-with: Claude Opus 5.5\n--   (agent)\nfunction _draw() cls(0) rectfill(0, 0, 40, 40, 7) end\n")
r = tiny9("pack", msrc, "--out", WORK / "pk7")
mcart = json.loads(r.stdout)["cart"]
mref = subprocess.run([sys.executable, str(ENGINE / "tools/pack.py"), "--type", "lua", "--id", "made-test", "--name", "Made Test", str(msrc), str(WORK / "mref.t9")], capture_output=True, text=True)
mh = struct.unpack("<H", Path(mcart).read_bytes()[10:12])[0]
mref_bytes = (WORK / "mref.t9").read_bytes()
mpi = subprocess.run([sys.executable, str(ENGINE / "tools/pack.py"), "--info", mcart], capture_output=True, text=True)
check(mref.returncode == 0 and "made-with:  'Claude Opus 5.5 (agent)'" in mpi.stdout and mref_bytes[24:struct.unpack("<H", mref_bytes[10:12])[0]] == Path(mcart).read_bytes()[24:mh], "pack: tiny9 pack writes the made-with record (0x08) like tools/pack.py")
bad = WORK / "badmade.lua"; bad.write_text("-- how: h\n-- controls: A=x\n-- made-with: " + "x" * 49 + "\nfunction _draw() cls(0) rectfill(0, 0, 40, 40, 7) end\n")
r, rep = run_report(bad, WORK / "h7", "--frames", 30)
check(any("made-with" in w and "dropped" in w for w in rep["warnings"]), f"check: a too long made-with line is reported ({rep['warnings']})")
r = tiny9("pack", bad, "--out", WORK / "pk8")
check(r.returncode == 1 and "made-with" in r.stderr, "pack: a too long made-with line is refused")

def tlv_set(path):                   # The result is a set because the two packers write the extension records in different orders.
    d = Path(path).read_bytes(); hl = struct.unpack("<H", d[10:12])[0]; at = 24
    for _ in range(3): at += 1 + d[at]
    out = []
    while at < hl:
        n = struct.unpack("<H", d[at + 1:at + 3])[0]; out.append((d[at], d[at + 3:at + 3 + n])); at += 3 + n
    return sorted(out)
ssrc = WORK / "shelf.lua"; ssrc.write_text("-- name: Shelf Test\n-- id: shelf-test\n-- how: h\n-- controls: A=x\n-- shelf:  Game Boy \nfunction _draw() cls(0) rectfill(0, 0, 40, 40, 7) end\n")
r = tiny9("pack", ssrc, "--out", WORK / "pk9")
scart = json.loads(r.stdout)["cart"]
sref = subprocess.run([sys.executable, str(ENGINE / "tools/pack.py"), "--type", "lua", "--id", "shelf-test", "--name", "Shelf Test", str(ssrc), str(WORK / "sref.t9")], capture_output=True, text=True)
spi = subprocess.run([sys.executable, str(ENGINE / "tools/pack.py"), "--info", scart], capture_output=True, text=True)
check(sref.returncode == 0 and "shelf:      'Game Boy'" in spi.stdout and "problems:   none" in spi.stdout and tlv_set(WORK / "sref.t9") == tlv_set(scart), "pack: tiny9 pack writes the shelf record (0x06) like tools/pack.py")
sbad = WORK / "badshelf.lua"; sbad.write_text("-- shelf: " + "x" * 33 + "\nfunction _draw() cls(0) rectfill(0, 0, 40, 40, 7) end\n")
r = tiny9("pack", sbad, "--out", WORK / "pk10")
check(r.returncode == 1 and "shelf" in r.stderr, "pack: a too long shelf is refused")
cpic = WORK / "cover.png"
sys.path.insert(0, str(ENGINE / "tools"))
import png as _png_mod
def _png(w, h):
    return _png_mod.encode(w, h, [bytes((x * 255 // w + y * 255 // h) // 2 for x in range(w)) for y in range(h)])
cpic.write_bytes(_png(160, 100))
r = tiny9("pack", ssrc, "--out", WORK / "pk11", "--cover", cpic, "--cover-size", "80x50")
ccart = json.loads(r.stdout)["cart"]
cref = subprocess.run([sys.executable, str(ENGINE / "tools/pack.py"), "--type", "lua", "--id", "shelf-test", "--name", "Shelf Test", "--cover", str(cpic), "--cover-size", "80x50", str(ssrc), str(WORK / "cref.t9")], capture_output=True, text=True)
cpi = subprocess.run([sys.executable, str(ENGINE / "tools/pack.py"), "--info", ccart], capture_output=True, text=True)
check(cref.returncode == 0 and "cover:      80x50 (504 bytes)" in cpi.stdout and "problems:   none" in cpi.stdout and tlv_set(WORK / "cref.t9") == tlv_set(ccart), "pack: tiny9 pack --cover writes the same record as tools/pack.py --cover (one converter)")
r = tiny9("pack", ssrc, "--out", WORK / "pk12", "--cover", cpic, "--cover-size", "401x50")
check(r.returncode == 1 and "cover" in r.stderr, "pack: a cover over 400 wide is refused")

print("== gif")
gp = WORK / "a.gif"
r = tiny9("gif", g, "--frames", 120, "--keys", "0-60 right; 61 a", "--out", gp)
w, h, nf, delay = gif_info(gp)
check(r.returncode == 0 and (w, h) == (800, 480) and nf > 5 and 395 <= delay <= 405, f"gif: {w}x{h}, {nf} frames, total {delay} cs (4 s expected)")
check(lzw_decode_check(gp), "gif: every frame's LZW stream decodes to its rectangle size")
gp2 = WORK / "b.gif"; tiny9("gif", g, "--frames", 120, "--keys", "0-60 right; 61 a", "--out", gp2)
check(gp.read_bytes() == gp2.read_bytes(), "gif: deterministic replay (identical bytes)")

print("== pack")
r = tiny9("pack", g, "--out", WORK / "pk", "--page", "https://example.invalid/tiny/")
info = json.loads(r.stdout)
cart = Path(info["cart"]).read_bytes()
pi = subprocess.run([sys.executable, str(ENGINE / "tools/pack.py"), "--info", info["cart"]], capture_output=True, text=True)
check(pi.returncode == 0 and "problems:   none" in pi.stdout and "crc32:" in pi.stdout and "(ok)" in pi.stdout, "pack: tools/pack.py --info accepts the cart")
link = Path(info["link_file"]).read_text()
check(link.startswith("https://example.invalid/tiny/#cart=") and base64.urlsafe_b64decode(link.split("#cart=")[1] + "==") == cart, "pack: #cart= link decodes to the cart")
txt = Path(info["text_file"]).read_text(encoding="utf-8")
check(txt.startswith("Tiny9 cart:\n") and len(txt) - 12 == (len(cart) * 8 + 14) // 15, "pack: base32768 text length is 15 bits per character")
badsrc = WORK / "bad.lua"; badsrc.write_text("function _draw(\n")
check(tiny9("pack", badsrc, "--out", WORK / "pk2").returncode == 1, "pack: refuses a game that does not load")

ART = ENGINE / "build" / "img"
PICS = [ART / "bg.png", ART / "sheet.png", ART / "bg2.png"]
IMG = WORK / "image"
IMG.mkdir(exist_ok=True)


def sheet_png_ink(path):
    return sum(bin(b).count("1") for b in Path(path).read_bytes()[: (400 + 7) // 8 * 240])


if all(p.exists() for p in PICS):
    inks = {}
    for pic in PICS:
        for method in ("fs", "bayer", "outline"):
            out = IMG / f"{pic.stem}-{method}.sheet"
            r = tiny9("image", pic, "--size", "400x240", "--method", method, "-o", out, "--preview", IMG / f"{pic.stem}-{method}.png")
            data = out.read_bytes() if out.exists() else b""
            info = {}
            if r.returncode == 0:
                info = json.loads(tiny9("image", pic, "--size", "400x240", "--method", method, "--json").stdout)
            check(r.returncode == 0 and len(data) == 2 * 50 * 240 and info.get("w") == 400 and info.get("h") == 240 and info.get("planes") == 2, f"image: {pic.name} --method {method} gives a 400x240 sheet of two planes ({len(data)} bytes)")
            check(tiny9("image", pic, "--size", "400x240", "--method", method, "-o", IMG / "again.sheet").returncode == 0 and (IMG / "again.sheet").read_bytes() == data, f"image: {pic.name} --method {method} is deterministic")
            ink = sheet_png_ink(out); inks[(pic.name, method)] = ink
            check(0.02 < ink / (400 * 240) < 0.9, f"image: {pic.name} --method {method} inks {ink * 100 // (400 * 240)} % (neither blank nor black)")
            prev = IMG / f"{pic.stem}-{method}.png"
            d = prev.read_bytes()
            check(d[:8] == b"\x89PNG\r\n\x1a\n" and struct.unpack(">II", d[16:24]) == (800, 480) and d[24:26] == b"\x08\x00", f"image: the preview of {pic.name} {method} is an 800x480 8-bit gray PNG (x2)")
        check(inks[(pic.name, "fs")] > 0 and abs(inks[(pic.name, "fs")] - inks[(pic.name, "bayer")]) < 0.06 * 400 * 240, f"image: {pic.name}: Floyd-Steinberg and Bayer keep the same tone ({inks[(pic.name, 'fs')]} and {inks[(pic.name, 'bayer')]} ink pixels)")
        check((IMG / f"{pic.stem}-fs.sheet").read_bytes() != (IMG / f"{pic.stem}-bayer.sheet").read_bytes() != (IMG / f"{pic.stem}-outline.sheet").read_bytes(), f"image: {pic.name}: the three methods give three different sheets")
    # options: tiles and a grid, transparency, the Lua line, errors
    j = json.loads(tiny9("image", PICS[1], "--size", "256x176", "--grid", "4x2", "--tile", "16x16", "--json").stdout)
    check((j["w"], j["h"], j["tile"], j["tiles"]) == (64, 32, [16, 16], 8) and 'sheet(1, data("NAME"), 64, 32, 16, 16)' in j["lua"], f"image: --grid 4x2 --tile 16x16: sheet 64x32 and 8 tiles ({j['lua']})")
    j = json.loads(tiny9("image", PICS[1], "--size", "256x176", "--transparent", "white", "--slot", "2", "-o", IMG / "t.sheet", "--json").stdout)
    check(j["clear"] > 0.3 * 256 * 176 and j["lua"] == 'sheet(2, data("t.sheet"), 256, 176)', f"image: --transparent white clears the ground ({j['clear']} clear pixels), the Lua line names the blob")
    bad = tiny9("image", PICS[0], "--grid", "3x3")
    check(bad.returncode == 1 and "tile size" in bad.stderr, f"image: a grid without a tile size is refused with a sentence ({bad.stderr.strip()!r})")
    bad = tiny9("image", WORK / "nothing.png")
    check(bad.returncode == 2 and "cannot read" in bad.stderr, "image: a missing file is refused")
    (IMG / "x.txt").write_text("not a picture")
    bad = tiny9("image", IMG / "x.txt")
    check(bad.returncode == 1 and "not a PNG or JPEG" in bad.stderr, "image: a file that is not PNG or JPEG is refused")
    blobdir = IMG / "blobs"
    blobdir.mkdir(exist_ok=True)
    tiny9("image", PICS[0], "--size", "400x240", "--method", "bayer", "-o", blobdir / "title.sheet")
    (IMG / "g.lua").write_text('-- id: imggame\nfunction _init() sheet(1, data("title.sheet"), 400, 240) end\nfunction _draw() sheet(1) sspr(0, 0, 400, 240, 0, 0) sheet(0) end\n')
    pk = subprocess.run([sys.executable, str(ENGINE / "tools" / "pack.py"), "--type", "lua", "--id", "imggame", "--name", "Img", str(IMG / "g.lua"), str(IMG / "g.t9"), "--blob-dir", str(blobdir)], capture_output=True, text=True)
    info = subprocess.run([sys.executable, str(ENGINE / "tools" / "pack.py"), "--info", str(IMG / "g.t9")], capture_output=True, text=True)
    check(pk.returncode == 0 and info.returncode == 0 and "title.sheet" in info.stdout and "24000" in info.stdout, f"image: pack.py --blob-dir takes the .sheet file as the blob title.sheet ({info.stdout.count('title.sheet')} mention, 24000 bytes)")
    r = tiny9("check", IMG / "g.lua", "--blob-dir", blobdir, "--out", IMG / "gcheck")
    rep = json.loads((IMG / "gcheck" / "report.json").read_text())
    check(rep["screen"]["ink_bbox"][2] - rep["screen"]["ink_bbox"][0] > 300 and rep["screen"]["ink_bbox"][3] > 230 and not [w for w in rep["warnings"] if "data(" in w], f"image: `tiny9 check --blob-dir` runs the game with the image (ink bbox {rep['screen']['ink_bbox']})")
    r = tiny9("pack", IMG / "g.lua", "--blob-dir", blobdir, "--out", IMG / "gpack", "--id", "imggame")
    info = subprocess.run([sys.executable, str(ENGINE / "tools" / "pack.py"), "--info", str(IMG / "gpack" / "imggame.t9")], capture_output=True, text=True)
    check(r.returncode == 0 and "blob:       title.sheet" in info.stdout and "problems:   none" in info.stdout and "flags:      0x03" in info.stdout, "image: `tiny9 pack --blob-dir` makes a valid blob cart that pack.py --info reads")
    empty = IMG / "emptydir"; empty.mkdir(exist_ok=True)
    r = tiny9("check", IMG / "g.lua", "--blob-dir", empty)
    check(r.returncode == 2 and "no files" in r.stderr, "image: an empty --blob-dir is refused with a sentence")
    py = subprocess.run([sys.executable, str(ENGINE / "tools" / "img2sheet.py"), str(PICS[0]), "--size", "400x240", "--method", "bayer", "-o", IMG / "py.sheet"], capture_output=True, text=True, env={**os.environ, "TINY9": TINY})
    check(py.returncode == 0 and (IMG / "py.sheet").read_bytes() == (blobdir / "title.sheet").read_bytes(), "image: tools/img2sheet.py gives the bytes of `tiny9 image`")
    pil = subprocess.run(["/usr/bin/python3", "-c", "import PIL"], capture_output=True)
    if pil.returncode == 0:
        subprocess.run(["/usr/bin/python3", "-c", f"from PIL import Image; im = Image.open('{PICS[0]}').convert('RGB'); im.save('{IMG}/a.jpg', quality=92); im.save('{IMG}/prog.jpg', progressive=True, quality=92); im.save('{IMG}/a.gif')"], check=True)
        r = tiny9("image", IMG / "a.jpg", "--size", "400x240", "--method", "bayer", "-o", IMG / "a-jpg.sheet")
        a, b = (IMG / "a-jpg.sheet").read_bytes(), (blobdir / "title.sheet").read_bytes()
        diff = sum(bin(x ^ y).count("1") for x, y in zip(a, b))
        check(r.returncode == 0 and len(a) == len(b) and diff < 0.01 * len(b) * 8, f"image: a baseline JPEG converts and matches the PNG within JPEG noise ({diff} of {len(b) * 8} bits differ)")
        r = tiny9("image", IMG / "prog.jpg", "-o", IMG / "x.sheet")
        check(r.returncode == 1 and "progressive" in r.stderr, "image: a progressive JPEG is refused by the C reader with a sentence")
        for f in ("prog.jpg", "a.gif"):
            w = subprocess.run(["/usr/bin/python3", str(ENGINE / "tools" / "img2sheet.py"), str(IMG / f), "--size", "400x240", "--method", "bayer", "-o", IMG / f"w-{f}.sheet"], capture_output=True, text=True, env={**os.environ, "TINY9": TINY})
            check(w.returncode == 0 and (IMG / f"w-{f}.sheet").stat().st_size == 24000, f"image: img2sheet.py turns {f} into a PNG with Pillow and converts it")
    else:
        print("skip image: JPEG and Pillow checks (no /usr/bin/python3 with Pillow)")
else:
    print("SKIP image: the test pictures build/img are not there")

RAGGED = 'function _draw()\n  cls(0)\n  spr(sprite{"..##..", ".#..#.", "..##."}, 10, 10)\n  spr(sprite{"#.#\\n.#.\\n#.#"}, 30, 10)\nend\n'
FINE = 'function _draw()\n  cls(0)\n  spr(sprite{"..##..", ".#..#.", "..##.."}, 10, 10)\n  spr(sprite{[[\n#.#\n.#.\n#.#\n]]}, 30, 10)\nend\n'
for name, text, ragged in (("ragged", RAGGED, True), ("fine", FINE, False)):
    (WORK / f"{name}.lua").write_text("-- how: x\n-- controls: A=x\n" + text)
    r = tiny9("check", WORK / f"{name}.lua", "--out", WORK / f"{name}-out")
    has = "different lengths" in r.stdout
    check(has == ragged, f"check: sprite{{}} rows of unequal length are {'reported' if ragged else 'not reported for equal rows'}" + (f" ({[l for l in r.stdout.splitlines() if 'different lengths' in l][0][:140]})" if has else ""))
rep = json.loads((WORK / "ragged-out" / "report.json").read_text())
check(any("different lengths" in w and "line 5" in w for w in rep["warnings"]), f"check: the warning is in report.json and names the line ({rep['warnings'][-1][:120] if rep['warnings'] else None})")

print("== any cart")
ANY = WORK / "any"
ANY.mkdir(exist_ok=True)
sys.path.insert(0, str(KIT / "tests"))
from carts import pack_cart, wasm_module     # noqa: E402


def verdict(path, *extra, name=None):
    out = ANY / (name or Path(path).stem)
    r = tiny9("check", path, "--out", out, *extra)
    rep = json.loads((out / "report.json").read_text()) if (out / "report.json").exists() else None
    return r, rep


CASES = [("Arduboy Pong (WASM cart)", ENGINE / "build/arduboy/carts/ab-pong.t9", 'WASM cart "Pong"'),
         ("CHIP-8 Snake (ROM data cart)", ENGINE / "build/chip8/carts/snake.t9", "data cart")]
for label, path, kind in CASES:
    if not path.exists():
        print(f"SKIP any cart: {path} is not built (local build, or a game fetched at build and no network)")
        continue
    r, rep = verdict(path)
    check(r.returncode == 0 and rep["pass"] and kind in rep["kind"] and rep["frames_run"] == 1600 and rep["screen"]["distinct_images"] > 1, f"any cart: {label} gets a PASS verdict with its kind ({rep['kind'] if rep else r.stderr[:100]})")
    check(rep["chip"]["worst_ms"] > 0 and f"({rep['kind']}; esp32s3-ls027b7dh01-400x240" in r.stdout and "chip model:" in r.stdout, f"any cart: {label}: the same report text, with chip cost")
    g = tiny9("gif", path, "--out", ANY / (path.stem + ".gif"), "--frames", 30)
    check(g.returncode == 0 and gif_info(ANY / (path.stem + ".gif"))[2] > 1, f"any cart: tiny9 gif runs {label}")
    r2, rep2 = run_report(path, ANY / (path.stem + "-run"), "--frames", 120)
    check(r2.returncode == 0 and rep2["frames_run"] == 120 and rep2["screen"]["ink_pixels_max"] > 0 and (ANY / (path.stem + "-run") / "f120.png").exists(), f"any cart: tiny9 run runs {label} and writes the shot")

MOVE = "x = 100\nfunction _update() if btn(0) then x = x - 2 end if btn(1) then x = x + 2 end end\n"
LONG = '-- how: x\n-- controls: A=x\n' + MOVE + 'function _draw()\n  cls(0)\n  circfill(x, 120, 8, 1)\n  print("a long sentence of more than six words in the game", 4, 4)\n  spr(sprite{"..##..", ".#..#.", "..##."}, 10, 10)\nend\n'
(ANY / "words.lua").write_text(LONG)
pack_cart("--type", "lua", "--id", "words", "--name", "Words", ANY / "words.lua", ANY / "words.t9")
r, rep = verdict(ANY / "words.t9")
check(r.returncode == 0 and any("long sentence" in w for w in rep["warnings"]) and any("different lengths" in w for w in rep["warnings"]), f"any cart: source-text warnings (long sentence, ragged rows) apply inside a Lua cart ({rep['warnings'][:2]})")
ps = ANY / "parts"
ps.mkdir(exist_ok=True)
(ps / "ui.lua").write_text('return { say = function() print("another long sentence in the part of the game", 4, 30) end }\n')
(ANY / "main.lua").write_text('-- how: x\n-- controls: A=x\nlocal ui = require("ui")\n' + MOVE + 'function _draw() cls(0) ui.say() circfill(x, 120, 8, 1) end\n')
pack_cart("--type", "lua", "--id", "parts", "--name", "Parts", "--module-dir", ps, ANY / "main.lua", ANY / "parts.t9")
r, rep = verdict(ANY / "parts.t9")
check("1 part" in rep["kind"] and any("long sentence" in w and "ui.lua" in w for w in rep["warnings"]), f"any cart: a part of a multi-file cart is scanned for long text ({rep['kind']})")

bd = ANY / "blobs"
bd.mkdir(exist_ok=True)
(bd / "pic").write_bytes(bytes(range(256)) * 4)
(ANY / "blobgame.lua").write_text('-- how: x\n-- controls: A=x\nlocal d = data("pic")\n' + MOVE + 'function _draw() cls(0) print("blob " .. #d, 4, 4) circfill(x, 120, 8, 1) end\n')
r, rep = verdict(ANY / "blobgame.lua", "--blob-dir", bd)
check(r.returncode == 0 and rep["pass"] and "1 data blob" in rep["kind"], f"any cart: Lua + --blob-dir passes ({rep['kind'] if rep else r.stderr[:80]})")
r = tiny9("check", ANY / "words.t9", "--blob-dir", bd)
check(r.returncode == 2 and "--blob-dir is for a Lua source file" in r.stderr, "any cart: --blob-dir with a cart is a usage error with a sentence")

r, rep = verdict(ANY / "blobgame.lua", name="noblob-lua")
check(r.returncode == 1 and any("no blob pic" in p for p in rep["problems"]), f"broken: Lua that asks for a blob it was not given fails ({rep['problems'][:1]})")
pack_cart("--type", "lua", "--id", "noblob", "--name", "No blob", "--blob", "other=" + str(bd / "pic"), ANY / "blobgame.lua", ANY / "noblob.t9")
r, rep = verdict(ANY / "noblob.t9")
check(r.returncode == 1 and any("no blob pic" in p for p in rep["problems"]), f"broken: a cart whose code asks for a missing blob fails ({rep['problems'][:1]})")
(ANY / "trap.wasm").write_bytes(wasm_module(b"\x00"))      # The body of update() is the unreachable instruction.
for f in ("trap.wasm", "trap.t9"):
    if f.endswith(".t9"): pack_cart("--type", "wasm", "--id", "trap", "--name", "Trap", ANY / "trap.wasm", ANY / "trap.t9")
    r, rep = verdict(ANY / f, name="trap-" + f.split(".")[1])
    check(r.returncode == 1 and any("the program stopped" in p and "unreachable" in p for p in rep["problems"]) and "update" in (rep["run_error"] or ""), f"broken: a WASM program that traps ({f}) fails with the trap and its call ({rep['run_error'][:60] if rep['run_error'] else None})")
(ANY / "bigrom.bin").write_bytes(bytes(200000))
pack_cart("--type", "data", "--target", "chip8", "--name", "Big ROM", ANY / "bigrom.bin", ANY / "bigrom.t9")
r, rep = verdict(ANY / "bigrom.t9")
check(r.returncode == 1 and rep["load_error"] is not None and "too big" in rep["load_error"]["message"], f"broken: a ROM too big for CHIP-8 fails to load ({rep['load_error']['message'][:60] if rep['load_error'] else None})")
(ANY / "badrom.bin").write_bytes(b"\xff\xff\xff\xff")
pack_cart("--type", "data", "--target", "chip8", "--name", "Bad ROM", ANY / "badrom.bin", ANY / "badrom.t9")
r, rep = verdict(ANY / "badrom.t9")
check(r.returncode == 1 and not rep["pass"], f"broken: a ROM that stops on its first instruction fails ({rep['problems'][:2]})")
pack_cart("--type", "data", "--target", "nosuchprogram", "--name", "Orphan", ANY / "badrom.bin", ANY / "orphan.t9")
r, rep = verdict(ANY / "orphan.t9")
check(r.returncode == 1 and "not installed" in (rep["load_error"] or {}).get("message", "") and "--target" in r.stderr, "broken: a data cart without its program says the program is missing and how to give it")
if (ENGINE / "build/chip8/carts/snake.t9").exists():
    r = tiny9("check", ENGINE / "build/chip8/carts/snake.t9", "--target", ENGINE / "build/web-carts/lua-example.t9")
    check(r.returncode == 2 and "not the WASM program cart 'chip8'" in r.stderr, "any cart: --target must be the program the data cart names")
(ANY / "junk.t9").write_bytes(b"TCRT" + bytes(40))
r = tiny9("check", ANY / "junk.t9")
check(r.returncode == 2 and "the cartridge is not valid" in r.stderr, "broken: a damaged cart is refused with a sentence")

print("== chip model: no calibration claims")
r, rep = run_report(bare, WORK / "chip-s3", "--frames", 30)
check("calibrated" not in rep["chip"] and not any("calibrat" in w or "estimate" in w for w in rep["warnings"]), "chip: the report has no calibration field and no calibration warning")
r = tiny9("check", bare, "--board", "esp32c3-st7567-128x64", "--out", WORK / "chip-c3")
check("calibrat" not in r.stdout and "estimate" not in r.stdout and "margin" not in r.stdout, "chip: the text report of another chip has no calibration text either")

print("== boards: the catalog, a board file, the panel transfer")
r = tiny9("boards")
check(r.returncode == 0 and all(i in r.stdout for i in ("esp32s3-ls027b7dh01-400x240", "esp32s3-st7305-384x168", "esp32c3-st7567-128x64 ", "esp32-ssd1306-128x64", "esp32s3-headless")) and "s3-lcd" not in r.stdout, "boards: the catalog lists every board of boards/")
r, rep = run_report(bare, WORK / "board-ls027b7dh01", "--frames", 30)
check(rep["board"] == "esp32s3-ls027b7dh01-400x240" and abs(rep["chip"]["panel_full_ms"] - 24.96) < 0.01 and rep["chip"]["max_refresh_hz"] == 30, f"boards: LS027B7DH01 400x240 at 4 MHz: a full frame is 25 ms, refresh capped at 30 Hz ({rep['chip']['panel_full_ms']})")
r, rep = run_report(bare, WORK / "board-pro", "--frames", 30, "--board", "esp32s3-st7305-384x168")
check(abs(rep["chip"]["panel_full_ms"] - 8.06) < 0.01, f"boards: ST7305 384x168 at 8 MHz: a full frame is 8.1 ms ({rep['chip']['panel_full_ms']})")
r = tiny9("check", bare, "--board", "esp32s3-st7305-384x168", "--out", WORK / "board-pro-t")
check("panel bus:" in r.stdout, "boards: the text report has the panel bus line")
mine = WORK / "mine.json"
ssd = json.loads(subprocess.run([sys.executable, str(ROOT / "boards" / "tools" / "board_gen.py"), "--variants", str(ROOT / "boards" / "esp32-ssd1306.json")], capture_output=True, text=True).stdout)
ssd["variants"][0].update(heap=200704, pool=65536)       # The example board does not have enough memory for a Lua program.
mine.write_text(json.dumps(ssd))
r, rep = run_report(bare, WORK / "board-file", "--frames", 30, "--board", str(mine))
check(rep["board"] == "esp32-ssd1306-128x64" and abs(rep["chip"]["panel_full_ms"] - 23.04) < 0.01, "boards: --board FILE loads a board JSON (I2C OLED: 1024 bytes x 9 bits / 400 kHz = 23.0 ms)")
big = json.loads(mine.read_text()); big["variants"][0]["w"] = 800; big["variants"][0]["h"] = 480
(WORK / "big.json").write_text(json.dumps(big))
r, rep = run_report(bare, WORK / "board-big", "--frames", 30, "--board", str(WORK / "big.json"))
check(rep["board"] == "esp32-ssd1306-128x64" and r.returncode in (0, 1), "boards: a display larger than any catalog board runs (no screen limit; only the format and memory)")
none = json.loads(mine.read_text()); none["variants"][0]["w"] = 0
(WORK / "none.json").write_text(json.dumps(none))
r = tiny9("check", bare, "--board", str(WORK / "none.json"))
check(r.returncode == 2 and "no pixels" in r.stderr, "boards: a display without pixels is refused with the reason")
def refused(name, edit, why):
    v = json.loads(mine.read_text()); edit(v["variants"][0])
    text = json.dumps(v).replace("123456789", "nan") if name == "nan" else json.dumps(v)
    (WORK / f"{name}.json").write_text(text)
    r = tiny9("check", bare, "--board", str(WORK / f"{name}.json"))
    check(r.returncode == 2 and why in r.stderr, f"boards: a board file with {name} is refused ({why})")
refused("nan", lambda b: b.update(heap=123456789), "a number is expected")
refused("zero heap", lambda b: b.update(heap=0), "at least 1 byte")
refused("a bus clock of 1 Hz", lambda b: b.update(bus_hz=1), "bus clock")
refused("255 bits per byte", lambda b: b.update(bus_bits=255), "1 .. 16 bits")
refused("a frame shorter than its rows", lambda b: b.update(panel_row_bytes=200, panel_frame_bytes=100), "inconsistent")
dup = mine.read_text().replace('"w": 128,', '"w": 128, "w": 128,', 1)
(WORK / "dup.json").write_text(dup)
r = tiny9("check", bare, "--board", str(WORK / "dup.json"))
check(r.returncode == 2 and "appears twice" in r.stderr, "boards: a key twice in a board file is refused")
(WORK / "cut.json").write_text('{"variants": [{"variant": "x"}]}')
r = tiny9("check", bare, "--board", str(WORK / "cut.json"))
check(r.returncode == 2 and "no complete board" in r.stderr, "boards: a board file with missing keys is refused")
r = tiny9("check", bare, "--board", "nope")
check(r.returncode == 2 and "not a board of the catalog" in r.stderr, "boards: an unknown name is refused")

print("== minimum engine")
sys.path.insert(0, str(ENGINE / "tools")); sys.path.insert(0, str(ENGINE / "tests"))
import engine_need, mkwasm
s3 = ENGINE / "build" / "launch" / "scene3_prog.wasm"
if not s3.exists() or s3.stat().st_mtime < (ENGINE / "tests/scene3_prog.c").stat().st_mtime:
    subprocess.run(["sh", str(ENGINE / "tools/build_wasm_prog.sh"), str(ENGINE / "tests/scene3_prog.c"), str(s3)], check=True, capture_output=True)
shots = []
for f in (s3, ENGINE / "tests/scene3_prog.lua"):
    d = json.loads(tiny9("run", f, "--frames", "12", "--shots", "3,5,9", "--out", ANY / ("s3" + f.suffix[1:])).stdout)
    check(not d["runtime_errors"] and d["screen"]["ink_pixels_max"] > 5000, f"run: {f.name} draws its scene: {d['runtime_errors']}")
    shots.append([Path(p).read_bytes() for p in d["shots"]])
check(len(shots[0]) == 3 and shots[0] == shots[1] and len(set(shots[0])) == 3, "run: the textured scene is the same from WASM and from Lua")
(ANY / "s3many.lua").write_text((ENGINE / "tests/scene3_prog.lua").read_text(encoding="utf-8").replace("draw3(-1,", "for i = 1, 1200 do mesh3(V, F, 0, 2) end draw3(-1,"), encoding="utf-8")
check("triangles are left out" in tiny9("check", ANY / "s3many.lua").stdout, "check: a scene over the room of the board is named")
gp = ENGINE / "build" / "launch" / "gray_prog.wasm"
subprocess.run(["sh", str(ENGINE / "tools/build_wasm_prog.sh"), str(ENGINE / "tests/gray_prog.c"), str(gp)], check=True, capture_output=True)
shots = []
for f in (gp, ENGINE / "tests/gray_prog.lua"):
    d = json.loads(tiny9("run", f, "--frames", "12", "--shots", "2,3,5,6,8", "--out", ANY / ("gr" + f.suffix[1:])).stdout)
    check(not d["runtime_errors"] and not d["run_error"], f"run: {f.name}: {d['runtime_errors']} {d['run_error']}")
    shots.append([Path(p).read_bytes() for p in d["shots"]])
check(len(shots[0]) == 5 and shots[0] == shots[1] and len(set(shots[0])) == 5, "run: the grayscale scene is the same from WASM and from Lua")
for name, body, want in (("one", "for y = 0, 239 do hline(0, 399, y, 0) end camera(t, 0) pattern(2) rectfill(t, 0, t + 399, 239, 7)", False), ("odd", "scroll(t)", True), ("three", "scroll(3 * t)", True), ("even", "scroll(2 * t)", False), ("shake", "scroll(t % 200 < 15 and t or 0)", False)):
    (ANY / f"fl-{name}.lua").write_text("t = 0 sheet(0, 16, 8, 8, 8) for i = 0, 127 do sset(i % 16, i // 16, (i % 16 + i // 16) % 2 * 7) end palt(0, false)\nfunction scroll(x) for i = -1, 25 do for j = 0, 29 do spr(0, i * 16 + x % 16, j * 8, 2, 1) end end end\nfunction _update() t += 1 end\nfunction _draw() cls(0) " + body + " end\n")
    check(("dots flicker" in tiny9("check", ANY / f"fl-{name}.lua").stdout) == want, f"check: flickering dots, {name}")
fast = ENGINE / "build" / "launch" / "fast_prog.wasm"
if not fast.exists():
    subprocess.run(["sh", str(ENGINE / "tools/build_wasm_prog.sh"), str(ENGINE / "tests/fast_prog.c"), str(fast)], check=True, capture_output=True)
for flag in ([], ["--compiled"]):
    pack_cart("--type", "wasm", "--id", "fastprog", "--name", "Fast", *flag, fast, ANY / "fast.t9")
    d = json.loads(tiny9("run", ANY / "fast.t9", "--frames", "40").stdout)
    est = d["chip"]["estimate"]
    check((est is not None and est["board_low"] < 1 < est["board_high"]) if flag else est is None, f"run: the estimate of a cart packed with {flag}: {est}")
    check((d["screen"]["ink_pixels_max"] > 0) == bool(flag), f"run: has('fast') of a cart packed with {flag}")
    check(("an estimate: the board runs this program as machine code" in tiny9("check", ANY / "fast.t9").stdout) == bool(flag), f"check: the line about the estimate with {flag}")
since = engine_need.since_table()
def cart_min(path): return struct.unpack("<H", Path(path).read_bytes()[8:10])[0]
ne = WORK / "names"; ne.mkdir(exist_ok=True)
(ne / "none.lua").write_text("x = 1\nfunction _update() x = x + 1 end\n")
(ne / "uses.lua").write_text("function _draw() cls(0) end -- tone\n")
(ne / "part.lua").write_text("function _draw() end\n")
(ne / "blobs").mkdir(exist_ok=True); (ne / "blobs" / "p.lua").write_text("local e = engine_version\n")
for name, want in (("none", 1), ("uses", 1)):
    r = tiny9("pack", ne / (name + ".lua"), "--out", ne / ("o-" + name), "--force")
    info = json.loads(r.stdout)
    check(r.returncode == 0 and info["min_engine"] == want == cart_min(info["cart"]), f"pack: {name}.lua gets min_engine {want}, the same in the JSON and the header")
    ref = subprocess.run([sys.executable, str(ENGINE / "tools/pack.py"), "--type", "lua", "--id", "x", "--name", "X", str(ne / (name + ".lua")), str(ne / "ref.t9")], capture_output=True)
    check(ref.returncode == 0 and cart_min(ne / "ref.t9") == want, f"pack: tools/pack.py gives {name}.lua the same min_engine")
r = tiny9("pack", ne / "none.lua", "--out", ne / "o-part", "--blob-dir", ne / "blobs", "--force")
check(r.returncode == 0 and json.loads(r.stdout)["min_engine"] == 1, "pack: a game with a part has the version of this engine")
r = tiny9("pack", ne / "uses.lua", "--out", ne / "o-low", "--min-engine", 1)
check(r.returncode == 0 and json.loads(r.stdout)["min_engine"] == 1, "pack: --min-engine 1 is taken")
r = tiny9("pack", ne / "uses.lua", "--out", ne / "o-high", "--min-engine", 2)
check(r.returncode == 2 and "--min-engine" in r.stderr, "pack: --min-engine above this tool's engine is refused")
r = tiny9("check", ne / "uses.lua")
check("min engine: 1" in r.stdout and json.loads(tiny9("check", ne / "uses.lua", "--json").stdout)["min_engine"] == 1, "check: prints the computed min engine, text and JSON")
check("min engine:" not in tiny9("check", ne / "none.lua").stdout, "check: a program with no engine names prints no min engine")
wasm = ENGINE / "build" / "engine_prog.wasm"
if wasm.exists():
    check("min engine: 1" in tiny9("check", wasm).stdout, "check: a WASM program's imports give the min engine")

print("== check --sizes, the minimum screen and the layout lint")
SZ = WORK / "sizes"; SZ.mkdir(exist_ok=True)
FIXED = HEAD + "-- screen: min 400x240\nx = 0 function _update() x = (x + 3) % 200 end\nfunction _draw()\n  cls(0)\n  rect(0, 0, 399, 239, 7)\n  circfill(40 + x, 100, 10, 7)\n  print(\"SCORE 1234\", 360, 5, 7)\nend\n"
FLEX = HEAD + "-- screen: min 400x240\nW, H = SCREEN_W, SCREEN_H\nx = 0 function _update() x = (x + 3) % (W - 80) end\nfunction _draw()\n  cls(0)\n  rect(0, 0, W - 1, H - 1, 7)\n  circfill(40 + x, H / 2, 10, 7)\n  print(\"SCORE 1234\", W - 70, 5, 7)\nend\n"
(SZ / "fixed.lua").write_text(FIXED); (SZ / "flex.lua").write_text(FLEX)
r = tiny9("check", SZ / "fixed.lua", "--sizes", "--out", SZ / "fixed-out")
rep = json.loads((SZ / "fixed-out" / "sizes.json").read_text())
errs = [(z["width"], z["height"], f["kind"]) for z in rep["sizes"] for f in z["findings"] if f["level"] == "error"]
check(r.returncode == 1 and rep["pass"] is False and rep["errors"] == len(errs) > 0 and "RESULT: FAIL" in r.stdout, f"sizes: a game laid out at 400x240 fails with an error finding and exit 1 ({r.returncode}, {errs[:4]})")
check(any(k == "text-cut" for w, h, k in errs) and any(k == "empty-band" and w == 640 for w, h, k in errs), f"sizes: the text cut by the right edge and the empty band at 640x480 are errors ({errs})")
cut = [f for z in rep["sizes"] for f in z["findings"] if f["kind"] == "text-cut"]
check(cut and "fixed.lua:9 print()" in cut[0]["message"], f"sizes: a text finding names file:line and the call ({cut[:1]})")
sites = [x for z in rep["sizes"] for x in z["drawing_outside"]["sites"]]
check(any(x["line"] == 9 and x["call"] == "print" and x["text"] and x["partly"] > 0 and "SCORE" in x["source"] for x in sites), f"sizes: JSON gives the call site with its source line ({sites[:2]})")
check(all((SZ / "fixed-out" / f"size-{z['width']}x{z['height']}.png").exists() and z["screenshot"] for z in rep["sizes"]) and len(rep["sizes"]) >= 6, f"sizes: every size has a screenshot ({[(z['width'], z['height']) for z in rep['sizes']]})")
check(rep["sizes"][0]["width"] == 400 and rep["sizes"][0]["height"] == 240 and rep["minimum"] == {"w": 400, "h": 240, "declared": True} and rep["declared_screen"]["mode"] == "min", f"sizes: the first size is the declared minimum ({rep['minimum']})")
check(any(z["board"] == "esp32s3-st7305-400x300" for z in rep["sizes"]) and "esp32-ssd1306-128x64" in rep["skipped"], f"sizes: a real board that fits is run, one below the minimum is skipped ({rep['skipped'][:80]})")
r = tiny9("check", "--sizes", SZ / "flex.lua", "--out", SZ / "flex-out")
frep = json.loads((SZ / "flex-out" / "sizes.json").read_text())
check(r.returncode == 0 and frep["pass"] is True and frep["errors"] == 0 and "RESULT: PASS" in r.stdout, f"sizes: a game laid out from SCREEN_W and SCREEN_H passes (the game file after --sizes is not read as its list) {[f['message'] for z in frep['sizes'] for f in z['findings']][:3]}")
ALIGNED = HEAD + """-- screen: min 400x240
W, H = SCREEN_W, SCREEN_H
function _draw()
  cls(0)
  rect(0, 0, W - 1, H - 1, 7)
  texticons(true)
  print("RIGHT EDGE \u24b6", W - 2, 5, 7, "right")
  print("A LONG LINE IN THE MIDDLE\\nOF THE SCREEN", W / 2, 40, 7, ALIGN_CENTER)
  line(8, 90, W - 9, 90, 7, 9)
  circfill(W / 2, H * 3 // 4, 20 + frame() % 20, 7)
  EXTRA
end
"""
for name, extra, call, want in (("inside", "", None, []), ("left-edge", 'print("CENTERED TOO FAR", 20, 120, 7, "center")', "print", ["text-cut"]), ("right-at-0", 'print("ENDS HERE", 20, 120, 7, "right")', "print", ["text-cut"]),
                                ("wide-line", "line(2, 60, 2, 100, 7, 9)", "line", [])):
    (SZ / f"{name}.lua").write_text(ALIGNED.replace("EXTRA", extra))
    r = tiny9("check", SZ / f"{name}.lua", "--sizes", "min,640x480", "--out", SZ / f"{name}-out")
    arep = json.loads((SZ / f"{name}-out" / "sizes.json").read_text())
    kinds = sorted({f["kind"] for z in arep["sizes"] for f in z["findings"] if f["level"] == "error"}); out = {(x["line"], x["call"]) for z in arep["sizes"] for x in z["drawing_outside"]["sites"]}
    check(kinds == want and {c for _, c in out} == ({call} if call else set()) and len(out) == (1 if call else 0), f"sizes: the box of aligned text and of a wide line ({name}: {kinds} {out})")
r = tiny9("check", SZ / "flex.lua", "--sizes", "min,500x300,640x480", "--out", SZ / "list-out")
lrep = json.loads((SZ / "list-out" / "sizes.json").read_text())
check([(z["width"], z["height"]) for z in lrep["sizes"]] == [(400, 240), (500, 300), (640, 480)] and r.returncode == 0, f"sizes: LIST picks the sizes ({[(z['width'], z['height']) for z in lrep['sizes']]})")
r = tiny9("check", SZ / "flex.lua", "--sizes", "min,300x200,640x480", "--out", SZ / "list2-out")
lrep = json.loads((SZ / "list2-out" / "sizes.json").read_text())
check([z["width"] for z in lrep["sizes"]] == [400, 640] and "300x200" in lrep["skipped"], f"sizes: a size below the declared minimum is skipped ({lrep['skipped']})")
r = tiny9("check", SZ / "flex.lua", "--sizes", "min", "--frames", 100, "--keys", "0-30 right", "--out", SZ / "keys-out")
krep = json.loads((SZ / "keys-out" / "sizes.json").read_text())
check(r.returncode == 0 and [z["frames_run"] for z in krep["sizes"]] == [100], f"sizes: --frames and --keys apply to every size ({[z['frames_run'] for z in krep['sizes']]})")
def size_entry(out, w, h):
    z = [z for z in json.loads((SZ / out / "sizes.json").read_text())["sizes"] if z["width"] == w][0]
    return {k: v for k, v in z.items() if k != "screenshot"}, (SZ / out / f"size-{w}x{h}.png").read_bytes()
tiny9("check", SZ / "flex.lua", "--sizes", "480x320", "--out", SZ / "fresh-alone")
tiny9("check", SZ / "flex.lua", "--sizes", "400x240,500x300,640x480,480x320", "--out", SZ / "fresh-sweep")
alone, shot_alone = size_entry("fresh-alone", 480, 320); sweep, shot_sweep = size_entry("fresh-sweep", 480, 320)
check(alone == sweep and shot_alone == shot_sweep, f"sizes: 480x320 gives the same cost, findings and frame alone and after other sizes ({alone['chip']} / {sweep['chip']})")
check(sweep["board"] == "esp32s3-axs15231b-480x320" and sweep["board_kind"] == "catalog", f"sizes: a display that a catalog board has runs on that board ({sweep['board']})")
tiny9("check", SZ / "flex.lua", "--board", "esp32s3-axs15231b-480x320", "--out", SZ / "fresh-plain")
plain = json.loads((SZ / "fresh-plain" / "report.json").read_text())["chip"]
check(all(plain[k] == sweep["chip"][k] for k in ("avg_ms", "worst_ms", "worst_frame", "frames_over_budget")), f"sizes: the call wrappers of the sweep add no chip cost: the same numbers as a plain check on that board ({plain} / {sweep['chip']})")
res, _ = size_entry("fresh-sweep", 500, 300)
check(res["board_kind"] == "resized" and res["resized_from"] == "esp32s3-ls027b7dh01-400x240", f"sizes: any other display is the base board resized ({res['board_kind']})")
SMALL = "-- screen: min 128x64\nfunction _draw() cls(0) rectfill(0, 0, 20, 8, 7) end\n"
small_boards = [(m[1], int(m[2]) * 1024) for m in re.finditer(r"^(\S+)\s+128x64\s.*?pool (\d+) KB", tiny9("boards").stdout, re.M)]
check(len(small_boards) >= 2, f"sizes: the catalog has several boards with a 128x64 display ({small_boards})")
for size in sorted({len(SMALL)} | {pool + d for _, pool in small_boards for d in (-64, 64)}):
    f = SZ / f"pool{size}.lua"; f.write_text(SMALL + "-" * (size - len(SMALL)))
    tiny9("check", f, "--sizes", "128x64", "--out", SZ / "pool-out")
    got = json.loads((SZ / "pool-out" / "sizes.json").read_text())["sizes"][0]["board"]
    want = next((i for i, pool in small_boards if size <= pool), small_boards[0][0])
    check(got == want, f"sizes: of the boards with a 128x64 display the first that takes a program of {size} bytes runs it ({got}, expected {want})")
big = tiny9("run", SZ / "flex.lua", "--sizes")
check(big.returncode == 2 and "option of check" in big.stderr, "sizes: --sizes belongs to check")
lint = [w for w in json.loads(tiny9("check", SZ / "fixed.lua", "--json").stdout)["warnings"] if "screen size as a number" in w]
check(lint and "fixed.lua:7 (399)" in lint[0] and "fixed.lua:9" not in lint[0], f"lint: the literal 399 in a drawing call is a warning with file:line ({lint})")
check(not [w for w in json.loads(tiny9("check", SZ / "flex.lua", "--json").stdout)["warnings"] if "screen size as a number" in w], "lint: a game that keeps the size in `W, H = SCREEN_W, SCREEN_H` gets no layout warning")
LINT = {"small": "-- screen: min 128x64\nfunction _draw() cls(0) rectfill(0, 0, SCREEN_W - 64, 8, 7) end\n", "arith": "function _draw() cls(0) rectfill(0, 0, SCREEN_W - 64, 8, 7) print('a', SCREEN_W / 2 - 64, 4) end\n",
        "plain": "function _draw() cls(0) local n, m = 64, 400 rectfill(0, 0, 10 * 12, 8, 7) end\n"}
for name, text in LINT.items():
    (SZ / f"{name}.lua").write_text(HEAD + text)
    w = [w for w in json.loads(tiny9("check", SZ / f"{name}.lua", "--json", "--frames", 30).stdout)["warnings"] if "screen size as a number" in w]
    check(bool(w) == (name == "arith") and (name != "arith" or "arith.lua:3 (64)" in w[0] and "(64)" in w[0] and w[0].count("arith.lua") == 1), f"lint: {name}: {w}")
mn = SZ / "minpack.lua"; mn.write_text(HEAD + "-- screen: min 400x240\nfunction _draw() cls(0) end\n")
r = tiny9("pack", mn, "--out", SZ / "pk")
mcart = json.loads(r.stdout)["cart"]
subprocess.run([sys.executable, str(ENGINE / "tools/pack.py"), "--type", "lua", "--id", "minpack", "--name", "minpack", str(mn), str(SZ / "minref.t9")], capture_output=True, text=True)
mi = subprocess.run([sys.executable, str(ENGINE / "tools/pack.py"), "--info", mcart], capture_output=True, text=True)
check(tlv_set(mcart) == tlv_set(SZ / "minref.t9") and any(t == 2 and len(v) == 9 for t, v in tlv_set(mcart)) and cart_min(mcart) == 1 and "at least 400x240" in mi.stdout and "problems:   none" in mi.stdout, f"pack: `-- screen: min 400x240` is a 9-byte needs record with min_engine 1, the same from tiny9 pack and tools/pack.py ({mi.stdout[-300:]})")

CENTERED = HEAD + "-- screen: min 400x240\nx = 0 function _init() screen(400, 240, BORDER) end function _update() x = (x + 3) % 200 end\nfunction _draw()\n  cls(0)\n  rect(50, 20, 349, 219, 7)\n  circfill(60 + x, 100, 10, 7)\n  print(\"SCORE 1234\", 330, 5, 7)\nend\n"
for name, border in (("centered", ""), ("bordered", "5")):
    (SZ / f"{name}.lua").write_text(CENTERED.replace("BORDER", border or "0"))
    r = tiny9("check", SZ / f"{name}.lua", "--sizes", "min,480x320,640x480", "--out", SZ / f"{name}-out")
    crep = json.loads((SZ / f"{name}-out" / "sizes.json").read_text())
    check(r.returncode == 0 and crep["pass"] is True and len(crep["sizes"]) == 3 and not [f for z in crep["sizes"] for f in z["findings"] if f["level"] == "error"], f"sizes: screen(400, 240{', ' + border if border else ''}) on 480x320 and 640x480 passes, the centering margin is not judged ({[f['message'][:90] for z in crep['sizes'] for f in z['findings']][:3]})")

print(f"\n{len(fails)} failed" if fails else "\nall passed")
sys.exit(1 if fails else 0)
