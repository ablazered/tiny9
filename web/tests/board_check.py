"""Checks board profiles in the web page.

Part of check.py. To run this check alone: python web/tests/board_check.py"""
import sys

from lib import PAGE, ROOT, booted, expect, frames, rafs
from lib import OUT
LOAD = "([kind, src, id]) => tc.load(kind, new TextEncoder().encode(src), id)"
SIZE = "(() => { const c = document.getElementById('screen'); return [c.width, c.height]; })()"
INK = "([x, y]) => { const d = document.getElementById('screen').getContext('2d').getImageData(x, y, 1, 1).data; return d[0] + d[1] + d[2] < 300 ? 1 : 0; }"
SETTING = "JSON.parse(localStorage.getItem('tc-settings-v1') || '{}').board"


def subprocess_variants(board):
    import subprocess
    return subprocess.run([sys.executable, str(ROOT.parent / "boards" / "tools" / "board_gen.py"), "--variants", str(ROOT.parent / "boards" / (board + ".json"))], capture_output=True, text=True, check=True).stdout


logs: list[str] = []


def fresh(ctx):
    page = ctx.new_page()
    page.on("console", lambda m: logs.append(m.text))
    errors: list[str] = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.goto(PAGE + "?debug=1")
    page.wait_for_function("window.tc !== undefined", timeout=8000)
    frames(page)
    return page, errors


OPEN_SETTINGS = "void 0"


def check_board(browser) -> None:
    ctx = browser.new_context(viewport={"width": 1280, "height": 900}, device_scale_factor=1)
    page, errors = fresh(ctx)
    expect(page.is_visible("#board-select"), "the console model picker is in the Console row of the panel")
    page.evaluate("localStorage.clear()")
    page.reload()
    page.wait_for_function("window.tc !== undefined", timeout=8000)
    page.evaluate(OPEN_SETTINGS)
    frames(page)
    expect(page.evaluate("tc.board().id") == "esp32s3-ls027b7dh01-400x240" and page.evaluate(SIZE) == [400, 240], "default: LS027B7DH01 400x240, canvas 400x240")
    page.screenshot(path=str(OUT / "web-board-default.png"))

    prog = "function _init() screen(128, 128) end function _update() end function _draw() cls(0) rect(0, 0, 127, 127) circfill(64, 64, 20) end"
    page.evaluate(LOAD, ["lua", prog, "fit128"])
    booted(page, "fit128")
    expect(page.evaluate("tc.error()") is None, "128x128 on the LS027B7DH01: runs")
    ink = lambda x, y: page.evaluate(INK, [x, y])
    expect(ink(136, 56) == 1 and ink(263, 183) == 1 and ink(135, 56) == 0 and ink(5, 5) == 0 and ink(264, 100) == 0, "128x128 on 400x240: x1, centered (offset 136, 56), paper borders")
    page.screenshot(path=str(OUT / "web-board-fit-128-on-ls027b7dh01.png"))

    page.select_option("#board-select", "esp32s3-st7305-384x168")
    page.wait_for_function("tc.board().id === 'esp32s3-st7305-384x168'", timeout=8000); frames(page)
    expect(page.evaluate("tc.board().id") == "esp32s3-st7305-384x168" and page.evaluate(SIZE) == [384, 168], "ST7305 384x168: canvas 384x168")
    expect(page.evaluate(SETTING) == "esp32s3-st7305-384x168", "the choice is stored in tc-settings-v1")
    page.evaluate(LOAD, ["lua", "function _init() end function _update() end function _draw() cls(0) rect(0, 0, width() - 1, height() - 1) print(width() .. 'x' .. height(), 20, 20) end", "full"])
    booted(page, "full")
    expect(ink(0, 0) == 1 and ink(383, 167) == 1, "384x168: the program's logical screen is the whole display")
    page.screenshot(path=str(OUT / "web-board-pro.png"))
    page.evaluate(LOAD, ["lua", "function _init() screen(400, 240) end function _update() end function _draw() end", "toobig"])
    err = None
    for _ in range(80):
        err = next((m for m in logs if "does not fit this display (384 x 168" in m), None)
        if err:
            break
        rafs(page, 3)
    expect(err is not None, "screen(400, 240) on 384x168: refused with a reason (" + repr(err) + ")")
    page.screenshot(path=str(OUT / "web-board-refused.png"))

    offered = page.eval_on_selector_all("#board-select option", "os => os.map(o => o.value)")
    expect("esp32-ssd1306-128x64" in offered and "esp32c3-st7567-128x64" not in offered, "one board per screen size is offered: " + repr(offered))
    page.select_option("#board-select", "esp32-ssd1306-128x64")
    page.wait_for_function("tc.board().id === 'esp32-ssd1306-128x64'", timeout=8000); frames(page)
    expect(page.evaluate("tc.board().id") == "esp32-ssd1306-128x64" and page.evaluate(SIZE) == [128, 64], "ESP32 + SSD1306 128x64: canvas 128x64")
    page.screenshot(path=str(OUT / "web-board-c3.png"))
    page.reload()
    page.wait_for_function("window.tc !== undefined", timeout=8000)
    page.evaluate(OPEN_SETTINGS)
    frames(page)
    expect(page.evaluate("tc.board().id") == "esp32-ssd1306-128x64" and page.evaluate(SIZE) == [128, 64], "the profile survives a reload")
    page.evaluate(LOAD, ["lua", "function _init() end function _update() end function _draw() cls(0) rect(0, 0, 127, 63) print('128x64', 30, 28) end", "c3"])
    booted(page, "c3")
    page.screenshot(path=str(OUT / "web-board-c3-program.png"))
    page.select_option("#board-select", "esp32s3-ls027b7dh01-400x240")
    page.wait_for_function("tc.board().id === 'esp32s3-ls027b7dh01-400x240'", timeout=8000); frames(page)
    expect(page.evaluate("tc.board().id") == "esp32s3-ls027b7dh01-400x240" and page.evaluate(SIZE) == [400, 240], "back to LS027B7DH01 400x240: 400x240")

    import json
    cat = json.loads(subprocess_variants("esp32-ssd1306"))["variants"][0]
    page.set_input_files("#board-file", files=[{"name": "t3.json", "mimeType": "application/json", "buffer": json.dumps({"variants": [cat]}).encode()}])
    page.wait_for_function("tc.board().id === 'esp32-ssd1306-128x64'", timeout=8000); frames(page)
    expect(page.evaluate("tc.board().id") == "esp32-ssd1306-128x64" and page.evaluate(SIZE) == [128, 64], "board file: the picker loads a board JSON and switches to it")
    expect("a full frame 23 ms" in page.inner_text("#board-info") and "esp32" in page.inner_text("#board-info"), "board file: the page shows the chip and the time of a full frame on the panel bus")
    bad = dict(cat, heap=4000000000)
    page.set_input_files("#board-file", files=[{"name": "big.json", "mimeType": "application/json", "buffer": json.dumps(bad).encode()}])
    page.wait_for_function("document.getElementById('board-info').textContent.includes('exceeds this build')", timeout=8000)
    expect("exceeds this build" in page.inner_text("#board-info") and page.evaluate("tc.board().id") == "esp32-ssd1306-128x64", "board file: a board over the build limits is refused with the reason, the running board stays")
    second = dict(json.loads(subprocess_variants("esp32s3-ls027b7dh01"))["variants"][0], variant="user-b", name="User B")
    page.set_input_files("#board-file", files=[{"name": "b.json", "mimeType": "application/json", "buffer": json.dumps({"variants": [second]}).encode()}])
    page.wait_for_function("tc.board().id === 'user-b'", timeout=8000); frames(page)
    now = page.evaluate("(() => { const b = tc.board(); return [b.id, b.w, b.h, tc.exports.board_num(b.index, 0), tc.exports.board_num(b.index, 1)]; })()")
    expect(now == ["user-b", 400, 240, 400, 240] and page.evaluate(SIZE) == [400, 240], f"two board files in a row: the second runs (core {now}, canvas {page.evaluate(SIZE)})")
    expect("400x240" in page.inner_text("#board-info") or "400" in page.inner_text("#board-info"), "two board files in a row: the info text is the second board's")
    again = dict(cat, variant="user-c")
    page.set_input_files("#board-file", files=[{"name": "c.json", "mimeType": "application/json", "buffer": json.dumps({"variants": [again]}).encode()}])
    page.wait_for_function("tc.board().id === 'user-c'", timeout=8000); frames(page)
    expect(page.evaluate("tc.board().id") == "user-c" and page.evaluate(SIZE) == [128, 64], "three board files in a row: each one runs")
    for name, text, why in (
        ("NaN", json.dumps(cat).replace('"heap": %d' % cat["heap"], '"heap": nan'), "number is expected"),
        ("a repeated key", json.dumps(cat).replace('"h": 64,', '"h": 64, "h": 64,', 1), "appears twice"),
        ("a bus clock of 1 Hz", json.dumps(dict(cat, bus_hz=1)), "bus clock"),
    ):
        assert text != json.dumps(cat), name
        page.set_input_files("#board-file", files=[{"name": "hostile.json", "mimeType": "application/json", "buffer": text.encode()}])
        page.wait_for_function("w => document.getElementById('board-info').textContent.includes(w)", arg=why, timeout=8000)
        expect(why in page.inner_text("#board-info") and page.evaluate("tc.board().id") == "user-c", f"board file with {name}: refused with the reason, the running board stays")
    page.select_option("#board-select", "esp32s3-ls027b7dh01-400x240")
    page.wait_for_function("tc.board().id === 'esp32s3-ls027b7dh01-400x240'", timeout=8000); frames(page)
    url = "data:application/json," + json.dumps(cat).replace(" ", "")
    page2 = ctx.new_page()
    page2.goto(PAGE + "?board=" + url.replace("#", "%23"))
    page2.wait_for_function("window.tc !== undefined", timeout=8000)
    frames(page2)
    expect(page2.evaluate("tc.board().id") == "esp32-ssd1306-128x64", "?board=<address>: the page runs the board the address returns")
    page2.close()

    saver = "function _init() end function _update() n = (n or 0) + 1 if n == 3 then save_put(0, 'hello') end end function _draw() end"
    page.evaluate(LOAD, ["lua", saver, "saver"])
    booted(page, "saver", 6)
    expect(page.evaluate("localStorage.getItem('tc-save-v1:saver')") is None, "save: not written at once (deferred)")
    page.wait_for_function("localStorage.getItem('tc-save-v1:saver') !== null", timeout=15000)
    expect(page.evaluate("localStorage.getItem('tc-save-v1:saver')") is not None, "save: written after the delay")
    page.evaluate(LOAD, ["lua", saver.replace("'hello'", "'world'"), "saver"])
    booted(page, "saver", 6)
    page.evaluate("tc.flushSave()")
    expect(page.evaluate("atob(localStorage.getItem('tc-save-v1:saver'))").startswith("world"), "save: tc.flushSave() writes at once")
    expect(not errors, f"no page errors {errors}")


if __name__ == "__main__":
    import lib
    from playwright.sync_api import sync_playwright
    with sync_playwright() as p:
        b = p.chromium.launch()
        check_board(b)
        b.close()
    lib.finish()
