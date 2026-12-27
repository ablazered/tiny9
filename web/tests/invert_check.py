"""Checks color inversion in the page: the user's setting is XORed with the program's invert() setting."""

from lib import OUT
from lib import rafs  # noqa: E402
LOAD = "([kind, src, id]) => tc.load(kind, new TextEncoder().encode(src), id)"
DARK = "(() => { const d = document.getElementById('screen').getContext('2d').getImageData(%d, %d, 1, 1).data; return d[0] < 100 ? 1 : 0; })()"
PROGRAM = "function _draw() cls(0) rectfill(100, 100, 200, 200, 7) end"
PROGRAM_INVERTED = "function _draw() invert(true) cls(0) rectfill(100, 100, 200, 200, 7) end"
PAPER = (395, 150)                                         # the right column of the launcher, never under the cursor
STORED = "JSON.parse(localStorage.getItem('tc-settings-v1') || '{}').invert"


def toggle_invert(page, tap_key, rows_above_settings: int) -> None:
    page.keyboard.press("Escape")
    rafs(page, 15)
    for _ in range(rows_above_settings):
        tap_key(page, "ArrowDown")
    tap_key(page, "Enter")
    for _ in range(3):
        tap_key(page, "ArrowDown")
    tap_key(page, "Enter")
    page.keyboard.press("Escape")
    rafs(page, 18)


def check_invert(env) -> None:
    expect, tap_key = env.expect, env.tap_key
    dark = lambda pg, x=0, y=0: pg.evaluate(DARK % (x, y))

    page = env.page(env.page_url, "invert launcher")
    base = page.evaluate("document.getElementById('screen').toDataURL()")
    expect(page.query_selector("#invert-btn") is None, "invert: the page has no invert button (the setting lives in the system menu)")
    expect(dark(page, *PAPER) == 0, "invert: off by default, the launcher paper is light")
    tap_key(page, "i")
    rafs(page, 12)
    expect(dark(page, *PAPER) == 0, "invert: the I key does nothing on the page any more")
    toggle_invert(page, tap_key, 0)
    expect(dark(page, *PAPER) == 1, "invert: the Settings row inverts the launcher")
    expect(page.evaluate("document.getElementById('screen').toDataURL()") != base, "invert: the picture changed")
    expect(page.evaluate(STORED) == 1, f"invert: stored in tc-settings-v1 ({page.evaluate(STORED)})")
    page.screenshot(path=str(OUT / "web-invert-launcher.png"))
    page.reload()
    page.wait_for_function("window.tc !== undefined", timeout=8000)
    rafs(page, 24)
    expect(dark(page, *PAPER) == 1, "invert: the setting survives a reload and applies to the launcher")
    toggle_invert(page, tap_key, 0)
    expect(dark(page, *PAPER) == 0 and page.evaluate(STORED) == 0, "invert: the Settings row switches it off")
    page.close()

    demo = env.page(env.page_url + "?cart=lua-example", "invert demo")
    demo.evaluate("localStorage.setItem('tc-settings-v1', '{\"invert\":1}')")
    demo.reload()
    demo.wait_for_function("window.tc !== undefined", timeout=8000)
    rafs(demo, 36)
    expect(dark(demo) == 1 and demo.evaluate("tc.error()") is None, "invert: a stored setting applies to a program too")
    demo.screenshot(path=str(OUT / "web-invert-lua-example.png"))
    toggle_invert(demo, tap_key, 3)
    expect(dark(demo) == 0 and demo.evaluate(STORED) == 0, "invert: the Settings row of a game's menu switches it off")
    demo.close()

    prog = env.page(env.page_url, "invert program")
    prog.evaluate("localStorage.removeItem('tc-settings-v1')")
    prog.evaluate(LOAD, ["lua", PROGRAM, "inv-a"])
    rafs(prog, 18)
    expect(dark(prog, 5, 5) == 0 and dark(prog, 150, 150) == 1, "invert: a program without invert() is shown normally")
    prog.evaluate(LOAD, ["lua", PROGRAM_INVERTED, "inv-b"])
    rafs(prog, 18)
    expect(dark(prog, 5, 5) == 1 and dark(prog, 150, 150) == 0, "invert: invert(true) in the program inverts the output")
    toggle_invert(prog, tap_key, 3)
    expect(dark(prog, 5, 5) == 0 and dark(prog, 150, 150) == 1, "invert: program on + user on = normal (XOR)")
    prog.evaluate(LOAD, ["lua", PROGRAM, "inv-c"])
    rafs(prog, 18)
    expect(dark(prog, 5, 5) == 1 and dark(prog, 150, 150) == 0, "invert: a new launch resets the program's setting, the user's stays")
    prog.evaluate("localStorage.removeItem('tc-settings-v1')")
    prog.close()
