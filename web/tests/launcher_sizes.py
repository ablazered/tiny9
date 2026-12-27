"""Checks the launcher, system menu and error screen on each board profile and writes screenshots to engine/build/verify/sizes/.
Run: PLAYWRIGHT_BROWSERS_PATH=<browsers dir> python web/tests/launcher_sizes.py"""
import pathlib
import sys

from playwright.sync_api import sync_playwright
from launcher_shelves import Nav, tr
from lib import rafs  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parents[2] / "engine"
PAGE = (ROOT.parent / "web/dist/index.html").as_uri()
OUT = ROOT / "build/verify/sizes"
BOARDS = {"esp32s3-ls027b7dh01-400x240": (400, 240), "esp32s3-st7305-384x168": (384, 168), "esp32s3-st7305-400x300": (400, 300), "esp32c3-st7567-128x64": (128, 64)}
VIEWS = {"desktop": {"width": 1280, "height": 900}, "phone": {"width": 390, "height": 844}}
problems: list[str] = []
CANVAS_PNG = "document.getElementById('screen').toDataURL()"


def expect(ok: bool, what: str) -> None:
    print(("ok   " if ok else "FAIL ") + what)
    if not ok:
        problems.append(what)


def tap(page, key: str) -> None:
    page.keyboard.down(key)
    rafs(page, 5)
    page.keyboard.up(key)
    rafs(page, 8)


def shot(page, board: str, view: str, name: str) -> None:
    rafs(page, 9)
    page.locator("#screen").screenshot(path=str(OUT / f"{board}-{view}-{name}.png"))


CARTS = ROOT / "build/sizes-carts"
LONG_DATA = "Длинное имя данных для проверки"


def make_carts() -> list[pathlib.Path]:
    import subprocess
    py = sys.executable
    out = [CARTS / "tgame.t9"]
    subprocess.run([py, str(ROOT / "tools/pack.py"), "--type", "lua", "--id", "tgame", "--name", "Тестовая игра", str(CARTS / "tgame.lua"), str(out[0])], check=True, capture_output=True)
    for i, name in enumerate(["Уровень 1", LONG_DATA, "Три", "Четыре", "Пять", "Шесть"]):
        o = CARTS / f"d{i}.t9"
        subprocess.run([py, str(ROOT / "tools/pack.py"), "--type", "data", "--name", name, "--target", "tgame", str(CARTS / "data.bin"), str(o)], check=True, capture_output=True)
        out.append(o)
    return out


def run_board(ctx, board: str, view: str, carts: list[pathlib.Path]) -> None:
    w, h = BOARDS[board]
    page = ctx.new_page()
    errors: list[str] = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.goto(PAGE)
    page.wait_for_function("window.tc !== undefined", timeout=8000)
    page.evaluate("localStorage.clear()")
    page.reload()
    page.wait_for_function("window.tc !== undefined", timeout=8000)
    rafs(page, 24)
    first = page.evaluate(CANVAS_PNG)
    page.evaluate(f"tc.setBoard('{board}')")
    rafs(page, 30)
    expect(page.evaluate("tc.programId()") == "launcher" and page.evaluate("tc.error()") is None, f"{board}: the launcher runs after the switch")
    expect(page.evaluate("[document.getElementById('screen').width, document.getElementById('screen').height]") == [w, h], f"{board}: canvas {w}x{h}")
    expect(board == "esp32s3-ls027b7dh01-400x240" or page.evaluate(CANVAS_PNG) != first, f"{board}: the launcher redrew at the new size")
    if not any(e["key"] == "p/tgame" for e in page.evaluate("tc.entries()")):
        for c in carts:
            page.set_input_files("#game-file", str(c))
            rafs(page, 15)
        rafs(page, 30)
        page.keyboard.press("Escape")
        rafs(page, 12)
        for _ in range(2):
            page.keyboard.press("ArrowDown")
            rafs(page, 8)
        tap(page, "z")
        rafs(page, 24)
    expect(page.evaluate("tc.programId()") == "launcher", f"{board}: the launcher runs after the install")
    nav = Nav(page, lambda pg, k: tap(pg, k))

    def snap(name: str) -> None:
        rafs(page, 12)
        shot(page, board, view, name)

    def has(name: str) -> str | None:
        return next((s["name"] for s in nav.shelves if any(e["name"] == name for e in s["items"])), None)

    snap("groups-first")
    page.screenshot(path=str(OUT / f"{board}-{view}-page.png"))
    nav.to(has("Rogue"), "Rogue")
    snap("card-api1")
    tap(page, "a")
    snap("help-api1")
    tap(page, "a")
    snap("info-api1")
    tap(page, "x")
    tap(page, "x")
    longest = max((e for s in nav.shelves for e in s["items"]), key=lambda e: len(e["name"]))
    nav.to(has(longest["name"]), longest["name"])
    snap("card-long")
    nav.to(tr(page, "Мои игры"), "Уровень 1")
    snap("card-user")
    tap(page, "a")
    snap("info-user")
    tap(page, "ArrowDown")
    snap("info-user-p2")
    tap(page, "z")
    snap("info-delete")
    tap(page, "x")
    tap(page, "x")
    chip = next(s for s in nav.shelves if s["name"] == "CHIP-8")
    nav.to("CHIP-8", chip["items"][0]["name"])
    snap("card-platform")
    tap(page, "ArrowLeft")
    nav.level = 0
    snap("groups-chip8")
    nav.to("Тестовая игра", LONG_DATA)
    tap(page, "a")
    snap("info-data")
    tap(page, "x")
    nav.to(tr(page, "Добавить игру"), tr(page, "Принять звуком"))
    snap("card-add")
    tap(page, "z")
    snap("rx")
    tap(page, "x")
    nav.to(tr(page, "Добавить игру"), tr(page, "Выбрать файл"))
    snap("card-file")
    for name, ups in (("console", 1), ("storage", 2), ("shortcuts", 3)):
        page.keyboard.press("Escape")
        rafs(page, 18)
        snap("sysmenu")
        for _ in range(ups):
            tap(page, "ArrowUp")
        tap(page, "z")
        snap(name)
        tap(page, "x")
    page.keyboard.press("Escape")
    rafs(page, 18)
    tap(page, "Enter")
    snap("settings-en")
    for _ in range(4):
        tap(page, "ArrowDown")
    tap(page, "Enter")
    snap("settings-ru")
    tap(page, "Enter")
    tap(page, "x")
    tap(page, "ArrowDown")
    tap(page, "Enter")
    snap("howto")
    tap(page, "x")
    page.keyboard.press("Escape")
    rafs(page, 12)
    prog = "function _init() error('something broke on purpose, a long message to wrap over several lines of the screen') end function _update() end function _draw() end"
    page.evaluate("([kind, src, id]) => tc.load(kind, new TextEncoder().encode(src), id)", ["lua", prog, "broken"])
    rafs(page, 30)
    snap("error")
    expect(not errors, f"{board}/{view}: no page errors {errors}")
    page.close()


def main() -> int:
    only = sys.argv[1:]
    carts = make_carts()
    with sync_playwright() as p:
        browser = p.chromium.launch()
        for view, vp in VIEWS.items():
            ctx = browser.new_context(viewport=vp, device_scale_factor=1)
            for board in BOARDS:
                if not only or board in only:
                    run_board(ctx, board, view, carts)
            ctx.close()
        browser.close()
    print("ALL OK" if not problems else f"{len(problems)} problem(s)")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
