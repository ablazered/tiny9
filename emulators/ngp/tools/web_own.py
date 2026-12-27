"""Test the page with the user's own files in headless Chromium. The exit code is 1 on a failure.

Usage: web_own.py [OUTDIR]
T9_PAGE names the page (default: web/dist/index.html). Python with playwright is required."""
import os
import pathlib
import random
import sys
import tempfile

from playwright.sync_api import sync_playwright

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent.parent
PAGE = pathlib.Path(os.environ.get("T9_PAGE", ROOT / "web/dist/index.html")).resolve().as_uri()
OUT = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp())
OUT.mkdir(parents=True, exist_ok=True)


def rom(size: int, code: bytes) -> bytes:
    r = bytearray(b"\xff" * size)
    r[:64] = (b" LICENSED BY SNK CORPORATION\x40\0\x20\0" + bytes(3) + b"\x10").ljust(64, b"\0")
    r[0x40:0x40 + len(code)] = code
    return bytes(r)


stop = b"\x68\xfe"
color = lambda lo, hi: bytes([0xF1, 0xE0, 0x83, 0x02, lo, hi])
save = bytes([0xC7, 0x31, 3, 8, 0xC7, 0x30, 3, 0, 0xC7, 0x35, 3, 33, 0xF9,
              0xC7, 0x31, 3, 6, 0xC7, 0x30, 3, 0, 0xD7, 0x34, 3, 1, 0, 0xE7, 0x3C, 3, 0, 0x40, 0, 0, 0xE7, 0x38, 3, 0, 0xA0, 0x1F, 0, 0xF9])
white = color(0xFF, 0x0F) + stop
black = color(0, 0) + bytes([0xF1, 0, 0x40, 0, 0x5A]) + save + stop
files = {"save.ngc": rom(0x20000, bytes([0xC2, 0x00, 0xA0, 0x3F, 0x3F, 0x5A, 0x6E, len(white)]) + white + black)}
big = bytearray(random.Random(1).randbytes(4 << 20))
big[:0x100] = rom(0x100, white)
files["big.ngc"] = bytes(big)
files["even.ngc"] = rom(4 << 20, white)
files["bios.ngp"] = bytes(65536)
files["look.ngc"] = rom(0x20000, bytes([0xC2, 0x02, 0xFF, 0xFF, 0x3F, 0xFF, 0x6E, len(white)]) + white + color(0, 0) + stop)      # FFFF02h is the third byte of the reset vector: FF in a BIOS, 0 in the empty BIOS.
for name, data in files.items():
    (OUT / name).write_bytes(data)
bad = []


def check(ok, what):
    print("PASS" if ok else "FAIL", what)
    if not ok:
        bad.append(what)


with sync_playwright() as p:
    b = p.chromium.launch()
    def fresh():
        page = b.new_context(viewport={"width": 800, "height": 700}).new_page()
        page.on("pageerror", lambda e: bad.append(str(e)))
        return page

    g = fresh()

    def press(k):
        g.keyboard.down(k); g.wait_for_timeout(120); g.keyboard.up(k); g.wait_for_timeout(700)

    def open_file(name):
        g.goto(PAGE); g.wait_for_function("window.tc !== undefined", timeout=8000); g.wait_for_timeout(800)
        g.locator("#game-file").set_input_files(str(OUT / name)); g.wait_for_timeout(2500)
        press("z"); g.wait_for_timeout(2500)
        if g.evaluate("tc.programId()") != "ngp/" + name.split(".")[0]:
            press("z")
        g.wait_for_timeout(3000)
        g.locator("#screen").screenshot(path=str(OUT / (name + ".png")))
        light = g.evaluate("(() => { const c = document.querySelector('#screen'), d = c.getContext('2d').getImageData(c.width / 2 - 20, c.height / 2 - 20, 40, 40).data; let n = 0; for (let i = 0; i < d.length; i += 4) n += d[i] > 128; return n / 1600; })()")
        state = g.evaluate("[tc.programId(), tc.error()]")
        g.evaluate("tc.flushSave(); tc.hibernateForget()")
        return light, state

    light, state = open_file("save.ngc"); check(light < 0.1 and state == ["ngp/save", None], f"the first start finds no save ({light:.2f} {state})")
    light, state = open_file("save.ngc"); check(light > 0.9 and state == ["ngp/save", None], f"after a reload of the page the save is there ({light:.2f} {state})")
    light, state = open_file("big.ngc"); check(light > 0.9 and state == ["ngp/big", None], f"a ROM of 4 MiB runs ({light:.2f} {state})")
    g = fresh()                   # The database write of a large cart's program snapshot can be unfinished at this point.
    light, state = open_file("even.ngc"); check(light > 0.9 and state == ["ngp/even", None], f"a ROM of 4 MiB that deflates to a few KB runs ({light:.2f} {state})")
    light, state = open_file("look.ngc"); check(light > 0.9 and state[1] is None, f"a game reads the BIOS of the program ({light:.2f} {state})")
    light, state = open_file("bios.ngp"); check(state == ["ngp/bios", None], f"a BIOS is taken into the store ({state})")
    light, state = open_file("look.ngc"); check(light < 0.1 and state[1] is None, f"then the same game reads that one ({light:.2f} {state})")
    b.close()
print("web own:", "FAILED " + "; ".join(bad) if bad else "OK")
sys.exit(1 if bad else 0)
