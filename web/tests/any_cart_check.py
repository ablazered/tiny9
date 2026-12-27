"""Test: the page gives every kind of installed or pasted cart a verdict and holds back broken ones.
Standalone: PLAYWRIGHT_BROWSERS_PATH=<browsers dir> python web/tests/any_cart_check.py"""
import pathlib

import lib  # noqa: E402
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2] / "engine"
sys.path.insert(0, str(ROOT.parent / "cli" / "tests"))
from carts import broken_carts      # noqa: E402
from image_check import GAME, WORK, blob_picture, convert_in_page, png_rgba      # noqa: E402
from page_check import copied, verdict      # noqa: E402

ISAAC = ROOT / "build/carts/isaac.t9"
TOUR = ROOT / "build/web-carts/api-tour.t9"
PONG = ROOT / "build/arduboy/carts/ab-pong.t9"
SNAKE = ROOT / "build/chip8/carts/snake.t9"
FAIL_WORDS = {"trap": ["unreachable"], "bigrom": ["too big"], "badrom": ["refused the cart data"], "noblob": ["no blob"]}


def last(pg):
    return pg.evaluate("(() => { const v = TCCheck.last(); return v && { text: v.text, problems: v.problems, warnings: v.warnings, ms: v.ms }; })()")


def fresh(pg):
    pg.evaluate("document.getElementById('game-status').textContent = ''; delete document.getElementById('game-check').dataset.state")


def load_file(pg, path):
    fresh(pg)
    pg.set_input_files("#game-file", str(path))


def check_any_cart(env):
    expect = env.expect
    out = ROOT / "build" / "anycart" / "page"
    broken = broken_carts(out)
    pg = env.page(env.page_url, "any-cart")

    WORK.mkdir(parents=True, exist_ok=True)
    ring = WORK / "ring-any.png"
    ring.write_bytes(png_rgba(64, 48, blob_picture))
    pg.evaluate("localStorage.removeItem('tc-images-v1')")
    convert_in_page(pg, ring, "pic", w=64, h=48, method="outline", trans="alpha", tw=16, th=16)
    pg.fill("#game-code", GAME % (64, 48, 64, 48))
    pg.click("#game-run")
    state, head, notes = verdict(pg)
    pg.wait_for_function("tc.programId() === 'imgtest'", timeout=8000)
    expect(state == "ok", f"Lua game with a page-imported picture: {head!r} and it runs ({notes!r})")
    fresh(pg)
    pg.fill("#game-code", GAME.replace("imgtest", "imgmiss").replace('data("pic")', 'data("nopic")') % (64, 48, 64, 48))
    pg.click("#game-run")
    state, head, items = verdict(pg)
    expect(state == "bad" and "no blob" in items and pg.evaluate("tc.programId()") != "imgmiss", f"Lua game naming a picture that was not imported: {head!r}, named and held back ({items.splitlines()[1][:80] if items else ''})")
    pg.evaluate("k => tc.storeDelete(k)", "p/imgtest")
    pg.evaluate("k => tc.storeDelete(k)", "p/imgmiss")

    for label, path, pid, kind in (("The Binding of Isaac (Lua cart, 25 blobs)", ISAAC, None, "with 25 data blobs"), ("API tour (Lua cart, 18 parts)", TOUR, None, "with 18 parts"),
                                   ("Arduboy Pong (WASM cart)", PONG, "ab-pong", 'WASM cart "Pong"'),
                                   ("CHIP-8 Snake (ROM data cart)", SNAKE, "chip8/Snake", 'data cart "Snake" for the program chip8')):
        load_file(pg, path)
        state, head, items = verdict(pg, 45000)
        v = last(pg)
        too_slow = state == "bad" and v["problems"] == 1 and "too slow on the esp32s3-ls027b7dh01-400x240 chip model" in v["text"]     # CHIP-8 Snake exceeds the frame budget of the board model, so a too-slow verdict also passes.
        expect((state in ("ok", "notes") and v["problems"] == 0 or too_slow) and kind in v["text"], f"{label}: {head!r} ({v['ms'] / 1000:.1f} s); the report names the kind")
        if pid and not too_slow:
            pg.wait_for_function("i => tc.programId() === i", arg=pid, timeout=8000)
            expect(pg.evaluate("tc.error()") is None, f"{label}: started")
        if state == "notes":
            expect(copied(pg).startswith("Tiny9 check of my game (") and kind in copied(pg), f"{label}: the copied text names the kind")
    pg.screenshot(path=str(lib.OUT / "page-check-any.png"))

    for name, path in broken.items():
        load_file(pg, path)
        state, head, items = verdict(pg, 45000)
        text = copied(pg)
        expect(state == "bad" and all(w in text for w in FAIL_WORDS[name]) and text.startswith("Tiny9 check of my game"), f"broken {name}: {head!r}; the copied report names it ({items.splitlines()[1][:90] if items else ''})")
        expect(pg.is_visible("#game-check-play") and pg.evaluate("tc.programId()") not in ("trap", "noblob"), f"broken {name}: held back, Play anyway is there")
    for key in ("p/trap", "p/noblob", "d/chip8/Big ROM", "d/chip8/Bad ROM"):
        pg.evaluate("k => tc.storeDelete(k)", key)
    pg.close()


if __name__ == "__main__":
    import lib
    lib.standalone(check_any_cart, (390, 844), 2)
