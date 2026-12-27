from lib import OUT
from lib import rafs  # noqa: E402
LOAD = "([kind, src, id]) => tc.load(kind, new TextEncoder().encode(src), id)"
INK = "(() => { const d = document.getElementById('screen').getContext('2d').getImageData(%d, %d, 1, 1).data; return d[0] < 100 ? 1 : 0; })()"
# The bar is 20 + 60 * difficulty() px long. The pixel at x = 70 is inked from difficulty index 1, at x = 130 only at index 2.
PROGRAM = "-- difficulty: easy normal hard\nfunction _draw() cls(0) rectfill(0, 0, 20 + 60 * difficulty(), 40, 7) end"
PLAIN = "function _draw() cls(0) rectfill(0, 0, 20 + 60 * difficulty(), 40, 7) end"
STORED = "key => JSON.parse(localStorage.getItem('tc-settings-v1') || '{}')[key]"


def check_settings(env) -> None:
    expect, tap_key = env.expect, env.tap_key
    page = env.page(env.page_url, "settings")
    page.evaluate("localStorage.removeItem('tc-settings-v1')")
    bar = lambda: (page.evaluate(INK % (70, 10)), page.evaluate(INK % (130, 10)))
    menu = lambda: (page.keyboard.press("Escape"), rafs(page, 15))

    page.evaluate(LOAD, ["lua", PROGRAM, "set-a"])
    rafs(page, 18)
    expect(page.evaluate("tc.error()") is None and bar() == (1, 0), f"settings: a game with three names starts on the middle one, difficulty() = 1 {bar()}")
    menu()
    for _ in range(3):
        tap_key(page, "ArrowDown")
    tap_key(page, "Enter")
    tap_key(page, "ArrowRight")
    expect(page.evaluate(STORED, "diff:set-a") == 2, f"settings: the choice is stored under the program id ({page.evaluate(STORED, 'diff:set-a')})")
    menu()
    rafs(page, 15)
    expect(bar() == (1, 1), f"settings: difficulty() reads the new choice, index 2 {bar()}")
    page.reload()
    page.wait_for_function("window.tc !== undefined", timeout=8000)
    page.evaluate(LOAD, ["lua", PROGRAM, "set-a"])
    rafs(page, 18)
    expect(bar() == (1, 1), f"settings: the choice survives a reload {bar()}")
    page.evaluate(LOAD, ["lua", PROGRAM, "set-b"])
    rafs(page, 18)
    expect(bar() == (1, 0), f"settings: another game id starts on its own middle name {bar()}")

    menu()
    for _ in range(3):
        tap_key(page, "ArrowDown")
    tap_key(page, "Enter")
    for _ in range(2):
        tap_key(page, "ArrowDown")
    tap_key(page, "ArrowLeft")
    tap_key(page, "ArrowDown")
    tap_key(page, "ArrowLeft")
    tap_key(page, "ArrowLeft")
    expect(page.evaluate(STORED, "music") == 9 and page.evaluate(STORED, "sfx") == 8, f"settings: Музыка 9 and Звуки 8 are stored ({page.evaluate(STORED, 'music')}, {page.evaluate(STORED, 'sfx')})")
    expect(page.evaluate(STORED, "volume") is None, "settings: the overall volume was not touched")
    page.screenshot(path=str(OUT / "web-settings-menu.png"))
    menu()

    page.evaluate(LOAD, ["lua", PLAIN, "set-c"])
    rafs(page, 18)
    expect(bar() == (0, 0), f"settings: a game without names has difficulty() 0 {bar()}")
    menu()
    for _ in range(3):
        tap_key(page, "ArrowDown")
    tap_key(page, "Enter")
    tap_key(page, "ArrowLeft")
    expect(page.evaluate(STORED, "volume") == 9 and page.evaluate(STORED, "diff:set-c") is None, "settings: without names the first row of the Settings page is the overall volume, nothing stored for the game")
    page.evaluate("localStorage.removeItem('tc-settings-v1')")

    expect(page.evaluate("document.getElementById('pic-select').disabled && document.getElementById('pic-label').title !== ''"), "settings: Dithering is gray while a game without colors runs, with the reason in the tooltip")
    page.evaluate("async () => { await tc.load('lua', new TextEncoder().encode('g = array(SCREEN_W * SCREEN_H, \"u8\") function _draw() gray(g) for i = 0, 15 do rectfill(i * 20, 0, i * 20 + 19, 99, i % 8) end gray() end'), 'set-pic'); }")
    rafs(page, 18)
    names = page.evaluate("[...document.getElementById('pic-select').options].filter(o => !o.hidden).map(o => o.text)")
    expect(not page.evaluate("document.getElementById('pic-select').disabled") and len(names) == page.evaluate("tc.exports.pic_count()") and all(names), f"settings: a game with grays shows Dithering {names}")
    shot = lambda: page.evaluate("document.getElementById('screen').toDataURL()")
    first = shot()
    page.evaluate("() => { const s = document.getElementById('pic-select'); s.value = 0; s.dispatchEvent(new Event('change')); }")
    rafs(page, 18)
    expect(shot() != first and page.evaluate(STORED, "pic:set-pic") == 0, "settings: the choice on the page changes the picture and is stored for the game")
    page.keyboard.down("Escape"); rafs(page, 6)
    page.keyboard.press("ArrowRight"); rafs(page, 6)
    page.keyboard.up("Escape"); rafs(page, 12)
    expect(page.evaluate("[document.getElementById('pic-select').value, String(tc.exports.pic_get())]") == ["1", "1"], f"settings: a choice made on the console is shown on the page ({page.evaluate('tc.exports.pic_get()')})")
    page.evaluate("localStorage.removeItem('tc-settings-v1')")
    page.close()
