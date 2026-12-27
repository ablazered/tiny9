"""Headless Chromium check of web/dist/index.html (phone viewport 390x844 @3x).
Run: ./t9 page-check (or python web/tests/check.py with a Python that has playwright)"""
import os
import pathlib
import re
import subprocess
import sys
import time

from playwright.sync_api import sync_playwright
from paste_check import Env, check_paste, W, LANG, LOCALE
from launcher_shelves import Nav, tr
from receive import check_receive
from versions_check import check_versions
from invert_check import check_invert
from hib_check import check_hib
from settings_check import check_settings
from kbd_check import check_kbd
from controls_check import check_controls
from device_check import check_device
from labels_check import check_labels
from boot_check import check_boot
from embed_check import check_embed
from image_check import check_image
from page_check import check_page
from any_cart_check import check_any_cart
from user_file_check import check_user_file
from ranged_check import check_ranged
from cover_check import check_cover
from page_i18n import check_page_i18n

from lib import OUT, PAGE, ROOT, expect, finish, frames, tap_key, watch_console, rafs
from board_check import check_board
from cart_fit_check import check_cart_fit
from float_same import check_float_same
from native_limits import check_native_limits


def overlaps(a: dict, b: dict) -> bool:
    return a["x"] < b["x"] + b["width"] - 0.5 and b["x"] < a["x"] + a["width"] - 0.5 and \
        a["y"] < b["y"] + b["height"] - 0.5 and b["y"] < a["y"] + a["height"] - 0.5


CANVAS_PNG = "document.getElementById('screen').toDataURL()"


# how long a check takes on a GitHub runner, 5 s when it is not here
SECONDS = {"cart fit": 110, "controls": 75, "mygame": 50, "i18n": 46, "paste": 40, "embed": 38, "native limits": 33, "programs": 29, "versions": 27, "device": 24, "launcher": 17,
           "labels": 14, "image": 14, "invert": 13, "page": 13, "board": 13, "chip": 12, "hib": 11, "any cart": 11, "settings": 9}

SAMPLES = {"lua": "lua-example", "wasm": "c-example"}


def check_program(ctx, name: str, errors: list[str]) -> None:
    page = ctx.new_page()
    watch_console(page, errors, f"{name}")
    page.goto(PAGE + f"?cart={SAMPLES[name]}")
    page.wait_for_function("window.tc !== undefined", timeout=8000)
    rafs(page, 30)
    h0 = page.evaluate(CANVAS_PNG)
    tap_key(page, "z")
    rafs(page, 12)
    h1 = page.evaluate(CANVAS_PNG)
    expect(h1 != h0, f"{name}: frame changes after A (a round started)")
    page.keyboard.down("ArrowRight")
    rafs(page, 24)
    h2 = page.evaluate(CANVAS_PNG)
    page.keyboard.up("ArrowRight")
    expect(h2 != h1, f"{name}: frame changes while RIGHT is held")
    page.screenshot(path=str(OUT / f"web-sample-{name}.png"))
    page.evaluate("tc.resetPerf()")
    page.wait_for_timeout(3000)
    perf = page.evaluate("tc.perf()")
    expect(perf["updates"] >= 80, f"{name}: {perf['updates'] / 3:.1f} updates/s in 3 s")
    print(f"     {name}: update+draw+present {perf['avg']:.3f} ms/frame average, {perf['worst']:.3f} ms worst")
    page.close()


INK = "() => { const s = new Uint8Array(tc.exports.memory.buffer, tc.exports.screen(), 6000); let n = 0; for (const b of s) for (let i = 0; i < 8; i++) n += (b >> i) & 1; return n; }"
LOAD = "([kind, src, id]) => tc.load(kind, new TextEncoder().encode(src), id)"


def check_error_programs(ctx) -> None:
    page = ctx.new_page()
    logged: list[str] = []
    page.on("console", lambda m: logged.append(m.text) if m.type == "error" else None)
    page.on("pageerror", lambda e: logged.append("pageerror " + str(e)))
    page.goto(PAGE + "?cart=c-example")
    page.wait_for_function("window.tc !== undefined", timeout=8000)
    cases = [("syntax", "function _init( end", "prog:1:"),
             ("runtime", "function _init() end function _update() end function _draw() end error('boom')", "boom"),
             ("loop", "function _init() end function _update() end function _draw() end while true do pcall(function() while true do end end) end", "time budget")]
    for name, src, want in cases:
        logged.clear()
        page.evaluate(LOAD, ["lua", src, "err-" + name])
        rafs(page, 24)
        shown = page.evaluate("tc.error()")
        expect(bool(shown) and want in shown, f"error program '{name}': tc.error() = {(shown or '')[:70]!r}")
        expect(page.evaluate(INK) > 60, f"error program '{name}': error text is drawn ({page.evaluate(INK)} ink pixels)")
        expect(any(want in m for m in logged), f"error program '{name}': error is in the console")
        page.screenshot(path=str(OUT / f"web-error-{name}.png"))
    page.evaluate(LOAD, ["lua", "function _init() save_put(0, 'x') end function _update() end function _draw() end", "savetest"])
    expect(page.evaluate("tc.error()") is None, "healthy program loads after the broken ones")
    page.evaluate("tc.flushSave()")
    expect(page.evaluate("localStorage.getItem('tc-save-v1:savetest')") is not None, "save is stored under the program id")
    expect(page.evaluate("localStorage.getItem('tc-save-v1:c-example')") is None, "the other program's save is not touched")
    page.close()


def check_cart(ctx, key: str, press: tuple[str, ...], wait_ms: int, errors: list[str], gap_ms: int = 80) -> None:
    page = ctx.new_page()
    watch_console(page, errors, f"{key}")
    page.goto(PAGE + f"?cart={key}")
    page.wait_for_function("window.tc !== undefined", timeout=8000)
    rafs(page, 18)
    h0 = page.evaluate(CANVAS_PNG)
    for k in press:
        tap_key(page, k, gap_ms)
    rafs(page, max(1, round(wait_ms * 0.06)))
    h1 = page.evaluate(CANVAS_PNG)
    rafs(page, 30)
    h2 = page.evaluate(CANVAS_PNG)
    expect(page.evaluate("tc.error()") is None, f"cart {key}: no program error ({page.evaluate('tc.error()')})")
    expect(h1 != h0, f"cart {key}: picture changes after {'+'.join(press)}")
    expect(page.evaluate(INK) > 100, f"cart {key}: something is drawn ({page.evaluate(INK)} ink pixels)")
    expect(len({h0, h1, h2}) >= 2, f"cart {key}: picture is alive")
    page.screenshot(path=str(OUT / f"web-cart-{key}.png"))
    page.close()


def check_system_menu(ctx, errors: list[str]) -> None:
    page = ctx.new_page()
    watch_console(page, errors, f"sysmenu")
    page.goto(PAGE + "?cart=lua-example")
    page.wait_for_function("window.tc !== undefined", timeout=8000)
    rafs(page, 24)
    frame = lambda: page.evaluate("tc.dbg(5)")
    running = page.evaluate(CANVAS_PNG)
    f0 = frame()
    page.keyboard.press("Escape")
    rafs(page, 18)
    f1 = frame()
    rafs(page, 30)
    expect(frame() == f1, f"menu open (Esc): the game is frozen (frame {f1})")
    expect(f1 - f0 < 40, "menu opened right away")
    menu = page.evaluate(CANVAS_PNG)
    expect(menu != running, "menu is drawn over the game")
    page.screenshot(path=str(OUT / "web-sysmenu.png"))
    for _ in range(3):
        tap_key(page, "ArrowDown")
    tap_key(page, "Enter")
    page.screenshot(path=str(OUT / "web-sysmenu-settings.png"))
    tap_key(page, "ArrowLeft")
    expect(page.evaluate("tc.dbg(7)") == 9, f"volume 10 -> 9 with LEFT on the volume row ({page.evaluate('tc.dbg(7)')})")
    expect(page.evaluate("localStorage.getItem('tc-settings-v1')") == '{"volume":9}', "volume is stored in tc-settings-v1")
    tap_key(page, "x")
    for _ in range(3):
        tap_key(page, "ArrowUp")
    tap_key(page, "Enter")
    rafs(page, 18)
    expect(frame() > f1 + 5, f"Продолжить: the game goes on (frame {f1} -> {frame()})")
    page.click("#menu-btn")
    rafs(page, 18)
    f2 = frame()
    rafs(page, 18)
    expect(frame() == f2, "menu button opens the menu too")
    page.keyboard.press("Escape")
    rafs(page, 18)
    expect(frame() > f2 + 5, "Esc closes the menu")
    page.keyboard.press("Escape")
    rafs(page, 12)
    tap_key(page, "ArrowUp")
    tap_key(page, "ArrowUp")
    tap_key(page, "Enter")
    rafs(page, 12)
    help_png = page.evaluate(CANVAS_PNG)
    expect(help_png != menu, "Как играть: the core's help screen is drawn")
    page.screenshot(path=str(OUT / "web-help.png"))
    tap_key(page, "x")
    rafs(page, 12)
    expect(page.evaluate(CANVAS_PNG) != help_png, "B leaves the help screen")
    for _ in range(4):
        tap_key(page, "ArrowDown")
    tap_key(page, "Enter")
    page.wait_for_function("tc.programId() === 'launcher'", timeout=5000)
    expect("?cart=lua-example" in page.url, "К списку игр: the launcher runs in place, the page was not reloaded")
    page.close()
    fresh = ctx.new_page()
    fresh.add_init_script("localStorage.setItem('tc-settings-v1', '{\"volume\":3}')")
    fresh.goto(PAGE + "?cart=lua-example")
    fresh.wait_for_function("window.tc !== undefined", timeout=8000)
    expect(fresh.evaluate("tc.dbg(7)") == 3, f"stored volume 3 is loaded ({fresh.evaluate('tc.dbg(7)')})")
    fresh.close()


def check_chip(ctx, errors: list[str]) -> None:
    plain = ctx.new_page()
    plain.goto(PAGE + "?cart=lua-example")
    plain.wait_for_function("window.tc !== undefined", timeout=8000)
    rafs(plain, 30)
    expect(plain.evaluate("tc.chip().mode") == 0 and not plain.locator("#chip-box").is_visible(), "chip speed is off by default: no line on the page")
    plain.close()
    for key, press in (("lua-example", ("z",)), ("liero", ("z", "z", "ArrowRight", "z"))):
        page = ctx.new_page()
        watch_console(page, errors, f"chip {key}")
        page.add_init_script("localStorage.setItem('tc-settings-v1', '{\"chip\":1}')")
        page.goto(PAGE + f"?cart={key}")
        page.wait_for_function("window.tc !== undefined", timeout=8000)
        rafs(page, 18)
        for k in press:
            tap_key(page, k, 300)
        rafs(page, 72)
        chip = page.evaluate("tc.chip()")
        expect(chip["mode"] == 1 and chip["text"].startswith(W("chip: ", "чип: ")) and W("ms/frame", "мс/кадр") in chip["text"] and W("fps of", "к/с из") in chip["text"],
               f"chip {key}: the line under the canvas: {chip['text']!r}")
        expect(page.locator("#chip-box").is_visible() and not page.locator("#chip").is_visible(), f"chip {key}: the fold is shown, closed")
        expect(chip["avg"] > 0.3, f"chip {key}: estimated {chip['avg']:.1f} ms/frame on average, last frame {chip['ms']:.1f} ms "
               f"(Lua {chip['lua']:.1f}, wasm {chip['wasm']:.1f}, drawing {chip['draw']:.1f}, audio {chip['audio']:.1f})")
        print(f"     chip {key}: {chip['avg']:.2f} ms/frame (window average), last {chip['ms']:.2f} ms; {chip['text']}")
        expect(page.evaluate("tc.error()") is None, f"chip {key}: no program error")
        if key == "liero":
            page.screenshot(path=str(OUT / "web-chip.png"))
        page.evaluate("localStorage.removeItem('tc-settings-v1')")
        page.close()
    page = ctx.new_page()
    page.goto(PAGE + "?cart=lua-example")
    page.wait_for_function("window.tc !== undefined", timeout=8000)
    rafs(page, 24)
    page.keyboard.press("Escape")
    rafs(page, 12)
    for _ in range(3):
        tap_key(page, "ArrowDown")
    tap_key(page, "Enter")
    for _ in range(5):
        tap_key(page, "ArrowDown")
    page.screenshot(path=str(OUT / "web-sysmenu-chip.png"))
    tap_key(page, "Enter")
    expect(page.evaluate("tc.chip().mode") == 1, "menu: A on the chip row switches to \"показать\"")
    tap_key(page, "ArrowRight")
    expect(page.evaluate("tc.chip().mode") == 2, "menu: RIGHT switches to \"как на чипе\"")
    expect('"chip":2' in page.evaluate("localStorage.getItem('tc-settings-v1')"), "the mode is stored in tc-settings-v1")
    page.keyboard.press("Escape")
    frames(page, 10)
    f0 = page.evaluate("tc.dbg(5)")
    page.wait_for_timeout(1000)
    f1 = page.evaluate("tc.dbg(5)")
    expect(page.evaluate("tc.error()") is None and 20 <= f1 - f0 <= 40, f"enforce: Lua Example (cheap) keeps its 30 updates/s ({f1 - f0} in 1 s)")
    page.evaluate("localStorage.removeItem('tc-settings-v1')")
    page.close()


def program_id(page) -> str:
    return page.evaluate("tc.programId()")


ABOVE_HINTS = "(() => { const b = tc.board(), st = (b.w + 7) >> 3, s = new Uint8Array(tc.exports.memory.buffer, tc.exports.screen(), st * (b.h - 12)); let h = 0; for (const x of s) h = (h * 31 + x) >>> 0; return h; })()"


def settled(page) -> int:
    rafs(page, 18)                   # Tile pictures load two per frame.
    return page.evaluate(ABOVE_HINTS)


CARD = "(() => { const b = tc.board(), st = (b.w + 7) >> 3, x0 = (b.w - Math.floor(b.w * 36 / 100) + 7) >> 3, s = new Uint8Array(tc.exports.memory.buffer, tc.exports.screen(), st * (b.h - 12)); let h = 0; for (let y = 0; y < b.h - 12; y++) for (let x = x0; x < st; x++) h = (h * 31 + s[y * st + x]) >>> 0; return h; })()"


def back_to_menu(page) -> None:
    page.keyboard.press("Escape")
    rafs(page, 12)
    for _ in range(2):
        tap_key(page, "ArrowDown")
    tap_key(page, "Enter")
    page.wait_for_function("tc.programId() === 'launcher'", timeout=3000)


def check_launcher(ctx, errors: list[str]) -> None:
    page = ctx.new_page()
    watch_console(page, errors, f"launcher")
    page.goto(PAGE)
    page.wait_for_function("window.tc !== undefined", timeout=8000)
    rafs(page, 30)
    expect(program_id(page) == "launcher" and page.evaluate("tc.error()") is None, f"no parameters: the launcher runs ({program_id(page)})")
    nav = Nav(page, tap_key)
    names = [s["name"] for s in nav.shelves]
    expect(len(names) >= 5 and "CHIP-8" in names and names[-1] == tr(page, "Добавить игру"), f"groups from the store, Add a game last: {names}")
    expect(page.locator("#game-file").count() == 1, "the file input of the box for pasted code is on the page")
    expect(not any(not e["builtin"] for e in page.evaluate("tc.entries()")), "no cart is installed before installing one")
    first = settled(page)
    expect(page.evaluate(INK) > 500, f"the groups are drawn ({page.evaluate(INK)} ink pixels)")
    page.screenshot(path=str(OUT / "web-launcher-page.png"))
    page.locator("#screen").screenshot(path=str(OUT / "web-launcher.png"))
    tap_key(page, "ArrowRight")
    second = settled(page)
    expect(second != first, "RIGHT: the games column of the group")
    tap_key(page, "ArrowLeft")
    expect(settled(page) == first, "LEFT: the groups column again, drawn identically")

    sample_shelf = next(s["name"] for s in nav.shelves if any(e["name"] == "Lua Example" for e in s["items"]))
    nav.to(sample_shelf, "Lua Example")
    sample_tile = settled(page)
    sample_card = page.evaluate(CARD)
    expect(sample_tile not in (first, second), "the Lua Example card differs from the others")
    tap_key(page, "z")
    page.wait_for_function("tc.programId() === 'lua-example'", timeout=3000)
    rafs(page, 18)
    expect(page.evaluate("tc.error()") is None and page.evaluate(INK) > 100, "A on Lua Example: Lua Example runs")
    back_to_menu(page)
    settled(page)
    expect(page.evaluate(CARD) == sample_card, "К списку игр: the launcher is back with the card of Lua Example (a Recent group above may move the columns)")
    nav.reload()

    chip_game = next(s for s in nav.shelves if s["name"] == "CHIP-8")["items"][0]["name"]
    nav.to("CHIP-8", chip_game)
    chip_tile = settled(page)
    page.locator("#screen").screenshot(path=str(OUT / "web-launcher-platform.png"))
    tap_key(page, "Shift")
    expect(settled(page) == chip_tile, "SELECT does nothing in the launcher")
    tap_key(page, "Enter")
    page.wait_for_function("tc.programId().startsWith('chip8/')", timeout=3000)
    rafs(page, 30)
    expect(page.evaluate("tc.error()") is None and page.evaluate(INK) > 100, f"START on {chip_game}: it runs on CHIP-8")
    back_to_menu(page)
    chip_tile = settled(page)
    nav.reload()
    expect(nav.level == 1 and nav.shelves[nav.si]["name"] == "CHIP-8", f"К списку игр: the CHIP-8 group with {chip_game} selected")

    tap_key(page, "a")
    help_png = settled(page)
    page.locator("#screen").screenshot(path=str(OUT / "web-launcher-help.png"))
    expect(help_png != chip_tile, "X: the How to play screen")
    tap_key(page, "a")
    info = settled(page)
    page.locator("#screen").screenshot(path=str(OUT / "web-launcher-info.png"))
    tap_key(page, "x")
    tap_key(page, "x")
    expect(info != help_png and info != chip_tile and settled(page) == chip_tile, "X again: the info screen, B twice: back to the games")
    page.keyboard.press("Escape")
    rafs(page, 12)
    page.locator("#screen").screenshot(path=str(OUT / "web-launcher-menu.png"))
    tap_key(page, "ArrowUp")
    tap_key(page, "z")
    console = settled(page)
    page.locator("#screen").screenshot(path=str(OUT / "web-launcher-console.png"))
    tap_key(page, "x")
    expect(console != chip_tile and settled(page) == chip_tile, "MENU, About this console: its screen, B: back")
    page.keyboard.press("Escape")
    rafs(page, 12)
    for _ in range(3):
        tap_key(page, "ArrowUp")
    tap_key(page, "z")
    keys_png = settled(page)
    page.locator("#screen").screenshot(path=str(OUT / "web-launcher-shortcuts.png"))
    tap_key(page, "x")
    expect(keys_png not in (console, chip_tile) and settled(page) == chip_tile, "MENU, Shortcuts: its screen, B: back")
    expect(page.evaluate("tc.error()") is None, "launcher: no program error")
    page.close()


def entries(page) -> list[list[str]]:
    return page.evaluate("tc.entries().map(e => [e.name, e.key])")


def pack_cart(name: str, *args: str, kind: str = "lua", id: str = "lua-example", src: str = "../examples/lua-example/main.lua") -> pathlib.Path:
    out = ROOT / "build/check" / name
    out.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run([sys.executable, str(ROOT / "tools/pack.py"), "--type", kind, "--id", id, *args, str(ROOT / src), str(out)], check=True, capture_output=True)
    return out


def install_file(page, path: pathlib.Path) -> tuple[int | None, str]:
    page.evaluate("delete document.getElementById('game-status').dataset.code; document.getElementById('game-status').textContent = ''")
    page.set_input_files("#game-file", str(path))
    page.wait_for_function("document.getElementById('game-status').textContent !== ''", timeout=5000)
    rafs(page, 18)
    code = page.get_attribute("#game-status", "data-code")
    return (None if code is None else int(code)), page.inner_text("#game-status")


def check_blob_cart(page) -> None:
    out = ROOT / "build/check"
    big = out / "blob_big.bin"
    big.write_bytes(bytes((i * 31 + i // 251) % 256 for i in range(1 << 20)))
    (out / "blob_small.bin").write_bytes(b"tail")
    cart = pack_cart("blob_big.t9", "--name", "Blob big", "--blob", f"big={big}", "--blob", f"small={out / 'blob_small.bin'}", id="blobbig", src="tests/blob_big.lua")
    code, text = install_file(page, cart)
    expect(code == 0, f"a cart with a 1 MB blob installs: result {code} ({text})")
    if page.is_visible("#game-check-play"):
        page.click("#game-check-play")
        page.wait_for_function("tc.programId() === 'blobbig'", timeout=4000)
    expect(program_id(page) == "blobbig" and page.evaluate("tc.error()") is None, f"it launches and its reads are right ({page.evaluate('tc.error()')})")
    rafs(page, 18)
    expect(page.evaluate(INK) >= 1, "its program finished the checks (pixel 0,0 is set only after them)")
    expect(["Blob big", "p/blobbig"] in entries(page), "it is in the catalog")
    r = page.evaluate("tc.storeDelete('p/blobbig')")
    expect(r["code"] == 0, f"delete the blob cart: {r}")


def check_install(ctx, errors: list[str]) -> None:
    v2 = pack_cart("brk2.t9", "--name", "Lua Example v2", "--version", "2")
    w5 = pack_cart("chk-wasm5.t9", "--name", "Wasm 5", "--version", "5", kind="wasm", id="chk-wasm", src="build/c-example/c-example.wasm")
    w3 = pack_cart("chk-wasm3.t9", "--name", "Wasm 3", "--version", "3", kind="wasm", id="chk-wasm", src="build/c-example/c-example.wasm")
    broken = ROOT / "build/check/broken.t9"
    broken.write_bytes(w5.read_bytes()[:-5])
    page = ctx.new_page()
    page.on("console", lambda m: errors.append(f"install: {m.text}") if m.type in ("error", "warning") else None)
    page.on("pageerror", lambda e: errors.append(f"install: {e}"))
    page.goto(PAGE)
    page.wait_for_function("window.tc !== undefined", timeout=8000)
    code, text = install_file(page, v2)
    expect(code == 1, f"install Lua Example v2: result {code} ({text})")
    expect(program_id(page) == "lua-example" and page.evaluate("tc.error()") is None, "the installed cart launches")
    links = entries(page)
    expect(["Lua Example v2", "p/lua-example"] in links and ["Lua Example", "lua-example"] not in links, "the catalog shows Lua Example v2 instead of the built-in Lua Example")
    code, text = install_file(page, v2)
    expect(code == 2, f"the same cart again: result {code} ({text})")
    code, text = install_file(page, w5)
    expect(code == 0 and program_id(page) == "chk-wasm", f"a WASM cart: installed and launched ({code}, {text})")
    check_blob_cart(page)
    code, text = install_file(page, w3)
    expect(code == -7, f"an older version of a WASM cart is refused by the core: result {code} ({text})")
    code, text = install_file(page, pack_cart("newer.t9", "--name", "Newer", "--min-engine", "2", id="chk-newer"))
    expect(code == -2 and re.search("newer version of Tiny9|новая версия Tiny9", text) is not None, f"a game for a later engine is refused with a plain sentence: result {code} ({text})")
    code, text = install_file(page, broken)
    expect(code is None and W("damaged", "повреждён") in text, f"a truncated file is refused with a plain sentence: {text!r}")
    expect(["Lua Example v2", "p/lua-example"] in entries(page) and ["Wasm 5", "p/chk-wasm"] in entries(page), "refusals leave the installed carts in place")
    page.evaluate("tc.storeDelete('p/chk-wasm')")
    page.goto(PAGE + "?cart=p%2Flua-example")
    page.wait_for_function("window.tc !== undefined", timeout=8000)
    rafs(page, 30)
    expect(page.evaluate("tc.error()") is None, "installed Lua Example v2 launches without a program error")
    expect(page.evaluate(INK) > 100, f"installed Lua Example v2 draws ({page.evaluate(INK)} ink pixels)")
    page.close()

    again = ctx.new_page()
    again.on("console", lambda m: errors.append(f"install reload: {m.text}") if m.type in ("error", "warning") else None)
    again.goto(PAGE)
    again.wait_for_function("window.tc !== undefined", timeout=8000)
    expect(["Lua Example v2", "p/lua-example"] in entries(again), "after reload Lua Example v2 is still in the catalog")
    again.goto(PAGE + "?cart=api-tour")
    again.wait_for_function("window.tc !== undefined", timeout=8000)
    r = again.evaluate("tc.storeDelete('p/lua-example')")
    expect(r["code"] == 0, f"delete the installed cart: {r}")
    again.goto(PAGE)
    again.wait_for_function("window.tc !== undefined", timeout=8000)
    expect(["Lua Example", "lua-example"] in entries(again), "after deleting, the built-in Lua Example is back in the catalog")
    again.close()


GAME_OK = "-- id: chk-good\n-- name: Check Good\n-- how: Move the box\n-- controls: left/right=move\nlocal x = 0\nfunction _update() x = (x + (btn(1) and 3 or 1)) % 380 end\nfunction _draw() cls(0) color(7) rectfill(x, 100, x + 19, 119) print('ok', 10, 10) end\n"
GAME_BAD = "-- id: chk-bad\nfunction _init() end\nfunction _update() end\nlocal t = {}\nt.x = t.y + {}\nfunction _draw() cls(0) end\n"
GAME_SLOW = "-- id: chk-slow\nfunction _update60() local s = 0 for i = 1, 150000 do s = s + i end end\nfunction _draw() cls(0) end\n"


def check_mygame(ctx, errors: list[str]) -> None:
    try:
        ctx.grant_permissions(["clipboard-read", "clipboard-write"])
    except Exception as e:
        print("     clipboard permission:", str(e)[:60])
    page = ctx.new_page()
    page.on("pageerror", lambda e: errors.append(f"mygame: {e}"))
    page.goto(PAGE)
    page.wait_for_function("window.tc !== undefined", timeout=8000)
    rafs(page, 18)
    entry = lambda pg, key: next((e for e in pg.evaluate("tc.entries()") if e["key"] == key), None)
    status = lambda pg: pg.inner_text("#game-status")
    panel = lambda pg: pg.is_visible("#game-error")

    def run(pg, src: str, wait: int = 700) -> None:
        Env.paste(pg, src, wait, play_anyway=True)

    pg = page
    pg.click("#game-code")
    pg.keyboard.type("zz xa")
    expect(pg.input_value("#game-code") == "zz xa", f"typing into the code field is not swallowed ({pg.input_value('#game-code')!r})")
    run(pg, GAME_OK)
    expect(pg.evaluate("tc.programId()") == "chk-good" and pg.evaluate("tc.error()") is None, f"pasted program runs: {status(pg)}")
    expect(pg.evaluate(INK) > 50 and not panel(pg), f"pasted program draws ({pg.evaluate(INK)} ink pixels), no error panel")
    e = entry(pg, "p/chk-good")
    expect(bool(e) and e["name"] == "Check Good" and e["type"] == 2, f"installed as a user Lua cart with the name from the comment: {e}")
    pg.screenshot(path=str(OUT / "web-game-ok.png"))

    run(pg, GAME_BAD)
    expect(panel(pg), "runtime error: the panel is shown")
    code, ai = pg.inner_text("#game-error-code"), pg.input_value("#game-ai-text")
    expect("t.x = t.y + {}" in code and "attempt to perform arithmetic" in code and "> " in code, f"panel shows the message and the source lines: {code!r}")
    expect("5" in pg.inner_text("#game-error-title"), f"panel title has the line number: {pg.inner_text('#game-error-title')!r}")
    expect("stack traceback" in pg.inner_text("#game-error-trace"), "panel shows the traceback")
    expect(ai.startswith("My game for the Tiny9 console fails with: attempt to perform arithmetic on a table value") and "at line 5: t.x = t.y + {}. Fix it and send the whole file again." in ai,
           f"text for the AI: {ai!r}")
    pg.click("#game-copy")
    rafs(pg, 18)
    try:
        copied = pg.evaluate("navigator.clipboard.readText()")
        expect(copied == ai, "the copy button puts the AI text on the clipboard")
    except Exception:
        expect(pg.inner_text("#game-copy-status").startswith(W("Copied", "Скопировано")), f"copy button: {pg.inner_text('#game-copy-status')!r}")
    pg.screenshot(path=str(OUT / "web-game-error.png"))

    run(pg, "-- id: chk-syn\nfunction _init( end\n")
    expect(panel(pg) and "2" in pg.inner_text("#game-error-title") and "function _init( end" in pg.inner_text("#game-error-code"),
           f"syntax error: the panel shows line 2 and its text ({pg.inner_text('#game-error-title')!r})")

    v0 = entry(pg, "p/chk-bad")["version"]
    run(pg, GAME_BAD.replace("t.x = t.y + {}", "t.x = 1"))
    expect(not panel(pg) and pg.evaluate("tc.error()") is None and pg.evaluate("tc.programId()") == "chk-bad", "the fixed program runs, the panel is gone")
    expect(entry(pg, "p/chk-bad")["version"] == v0 + 1, f"re-running changed code bumps the version ({v0} -> {entry(pg, 'p/chk-bad')['version']})")
    run(pg, GAME_BAD.replace("t.x = t.y + {}", "t.x = 1"))
    expect(entry(pg, "p/chk-bad")["version"] == v0 + 1, "re-running the same code keeps the version")

    run(pg, GAME_SLOW, 1500)
    expect(panel(pg) and W("Too slow", "Слишком медленно") in pg.inner_text("#game-error-title") and "too slow" in pg.input_value("#game-ai-text"),
           f"slow program: notice with a text for the AI ({pg.inner_text('#game-error-title')!r}: {pg.input_value('#game-ai-text')[:90]!r})")
    pg.screenshot(path=str(OUT / "web-game-slow.png"))

    pg.evaluate("localStorage.removeItem('tc-autogame-v1')")
    run(pg, "function _init() end function _update() end function _draw() cls(0) print('first', 4, 4) end")
    first = pg.evaluate("tc.programId()")
    run(pg, "function _init() end function _update() end function _draw() cls(0) print('second', 4, 4) end")
    second = pg.evaluate("tc.programId()")
    ids = [x["key"] for x in pg.evaluate("tc.entries()") if x["key"].startswith("p/my-")]
    expect(first.startswith("my-") and second.startswith("my-") and first != second and ids == ["p/" + second], f"games without -- id: get a hash id, only the latest is kept ({first} {second} {ids})")

    pick = ROOT / "build" / "chk-file.lua"
    pick.write_text("-- id: chk-file\n-- name: Файл-игра Ж\nfunction _init() end function _update() end function _draw() cls(0) print('file', 4, 4) end\n", encoding="utf-8")
    pg.evaluate("document.getElementById('game-status').textContent = ''")
    pg.set_input_files("#game-file", str(pick))
    Env.settle(pg)
    rafs(pg, 48)
    e = entry(pg, "p/chk-file")
    expect(bool(e) and e["name"] == "Файл-игра Ж" and pg.evaluate("tc.programId()") == "chk-file", f"file picker: runs and installs a non-ASCII name: {e}")

    lua = OUT / "picked-game.lua"
    lua.write_text("-- id: chk-picked\n" + (ROOT / "../examples/lua-example/main.lua").read_text(encoding="utf-8"), encoding="utf-8")
    for how, touch in (("key", False), ("touch", True)):
        own = ctx.browser.new_context(viewport={"width": 390, "height": 844} if touch else {"width": 1280, "height": 800}, has_touch=touch, is_mobile=touch, locale="en-US")
        home = own.new_page()
        watch_console(home, errors, f"pick {how}")
        home.on("filechooser", lambda _: None)            # Playwright intercepts the file dialog only some time after the first listener is added. Add a listener well before the press.
        home.goto(PAGE)
        home.wait_for_function("window.tc !== undefined", timeout=8000)
        rafs(home, 24)
        Nav(home, tap_key).to(tr(home, "Добавить игру"), tr(home, "Выбрать файл"))
        home.wait_for_function("!navigator.userActivation.isActive", timeout=15000)     # Key presses count as user activation for some seconds. Wait for the activation to expire, so that the next press must open the dialog by itself.
        home.locator("#screen").screenshot(path=str(OUT / f"web-launcher-add-{how}.png"))
        with home.expect_file_chooser(timeout=8000) as chosen:
            if touch:
                home.locator("[data-btn=A]").tap()
            else:
                home.keyboard.press("z", delay=80)
        chosen.value.set_files(str(lua))
        home.wait_for_function("tc.programId() === 'chk-picked'", timeout=20000)
        expect(home.evaluate("tc.error()") is None, f"launcher, Choose a file, by {how}: the dialog opens and the chosen game runs")
        own.close()

    big = (ROOT / "build" / "lua" / "liero.lua").read_text(encoding="utf-8")
    run(pg, "-- id: chk-liero\n" + big, 1200)
    expect(pg.evaluate("tc.programId()") == "chk-liero" and pg.evaluate("tc.error()") is None, f"a 100 KB program runs ({status(pg)})")
    pg.click("#game-share")
    rafs(pg, 30)
    url = pg.input_value("#game-share-url")
    print(f"     share link of a {len(big)} byte game: {len(url)} chars; {status(pg)}")
    expect(url.startswith(PAGE + "#cart=") and len(url) < 64000, "the share link of a 100 KB game fits under 64000 chars")
    noise = "-- id: chk-noise\nlocal t = {" + ",".join(str(i * 2654435761 % 4294967291) for i in range(20000)) + "}\n"
    pg.fill("#game-code", noise)
    pg.click("#game-share")
    rafs(pg, 30)
    expect(W("too big for a link", "слишком большая для ссылки") in status(pg) and status(pg).count(W(" B", " Б")) >= 2, f"a too big cart gives no link and says why: {status(pg)!r}")

    pg.fill("#game-code", GAME_OK)
    pg.click("#game-share")
    rafs(pg, 24)
    url = pg.input_value("#game-share-url")
    expect(pg.evaluate("tc.storeDelete('p/chk-good')")["code"] >= 0 and entry(pg, "p/chk-good") is None, "the cart is deleted before the round trip")
    other = ctx.new_page()
    other.on("pageerror", lambda e: errors.append(f"mygame link: {e}"))
    other.goto(url)
    other.wait_for_function("window.tc !== undefined", timeout=8000)
    rafs(other, 36)
    expect(other.is_visible("#game-confirm") and "Check Good" in other.inner_text("#game-confirm-text"), f"link: asks before installing ({other.inner_text('#game-confirm-text')!r})")
    expect(entry(other, "p/chk-good") is None and other.evaluate("tc.programId()") == "launcher", "link: nothing installed before the answer")
    other.screenshot(path=str(OUT / "web-game-confirm.png"))
    tap_key(other, "x")
    rafs(other, 18)
    expect(not other.is_visible("#game-confirm") and entry(other, "p/chk-good") is None and W("canceled", "отмен") in status(other), "link: B declines, nothing installed")
    other.goto(url)
    other.wait_for_function("window.tc !== undefined", timeout=8000)
    rafs(other, 30)
    tap_key(other, "z")
    rafs(other, 54)
    expect(other.evaluate("tc.programId()") == "chk-good" and other.evaluate("tc.error()") is None and other.evaluate(INK) > 50, "link: A installs and launches the shared game")
    expect(entry(other, "p/chk-good") is not None and "#" not in other.evaluate("location.href"), "link: the cart is in the catalog, the fragment is cleared")
    other.screenshot(path=str(OUT / "web-game-shared.png"))
    other.goto("about:blank")
    other.close()

    for key in [x["key"] for x in pg.evaluate("tc.entries()") if x["key"].startswith("p/chk-") or x["key"].startswith("p/my-")]:
        pg.evaluate("k => tc.storeDelete(k)", key)
    pg.evaluate("localStorage.removeItem('tc-autogame-v1')")
    pg.close()


with sync_playwright() as p:
    browser = p.chromium.launch()
    print(f"language of this run: {LANG}")
    ctx = browser.new_context(locale=LOCALE, viewport={"width": 390, "height": 844}, device_scale_factor=3,
                              is_mobile=True, has_touch=True)
    page = ctx.new_page()
    errors: list[str] = []
    watch_console(page, errors)
    page.goto(PAGE + "?cart=lua-example")
    page.wait_for_function("window.tc !== undefined", timeout=5000)
    rafs(page, 24)
    dbg = lambda i: page.evaluate(f"tc.dbg({i})")
    expect(dbg(5) > 5, f"frames are advancing (frame={dbg(5)})")

    box = page.locator("[data-btn=A]").bounding_box()
    title = page.evaluate(CANVAS_PNG)
    page.evaluate("tc.dbg(6)")
    page.mouse.move(box["x"] + box["width"] / 2, box["y"] + box["height"] / 2)
    page.mouse.down()
    rafs(page, 8)
    page.mouse.up()
    rafs(page, 8)
    expect(page.evaluate(CANVAS_PNG) != title, "the on-screen A button starts a round")
    page.evaluate("tc.pull(2048)")
    peak = dbg(6)
    expect(peak > 1000, f"audio peak while it plays = {peak}")
    page.screenshot(path=str(OUT / "web-x1.png"))

    boxes = page.evaluate("""() => [...document.querySelectorAll('[data-btn],[data-dpad],#screen')].filter(e => !e.inert).map(e => {
        const r = e.getBoundingClientRect(); return {n: e.dataset.btn || e.id || 'dpad', x: r.x, y: r.y, width: r.width, height: r.height}; })""")
    inside = all(b["x"] >= 0 and b["y"] >= 0 and b["x"] + b["width"] <= 390 and b["y"] + b["height"] <= 844 for b in boxes)
    expect(inside, "screen, d-pad and buttons are inside the 390x844 viewport")
    clash = [(a["n"], b["n"]) for i, a in enumerate(boxes) for b in boxes[i + 1:] if overlaps(a, b)]
    expect(not clash, f"no overlapping controls {clash}")

    def programs():
        for prog in ("lua", "wasm"):
            check_program(ctx, prog, errors)
            check_cart(ctx, "br8kout", ("z",), 1200, errors)
        check_cart(ctx, "pole-chudes", ("Enter", "z", "z", "z"), 4000, errors, gap_ms=300)
        check_cart(ctx, "liero", ("z", "z", "ArrowRight", "z"), 1500, errors, gap_ms=300)

    in_env = lambda check: lambda: check(Env(ctx, PAGE, expect, tap_key, errors))
    CHECKS = {
        "programs": programs, "chip": lambda: check_chip(ctx, errors), "launcher": lambda: check_launcher(ctx, errors), "install": lambda: check_install(ctx, errors),
        "receive": lambda: check_receive(p, expect, tap_key, errors), "system menu": lambda: check_system_menu(ctx, errors), "invert": in_env(check_invert), "hib": in_env(check_hib),
        "settings": in_env(check_settings), "kbd": in_env(check_kbd), "controls": in_env(check_controls), "device": in_env(check_device), "labels": in_env(check_labels),
        "boot": in_env(check_boot), "embed": in_env(check_embed), "error programs": lambda: check_error_programs(ctx), "mygame": lambda: check_mygame(ctx, errors),
        "paste": in_env(check_paste), "page": in_env(check_page), "any cart": in_env(check_any_cart), "user file": in_env(check_user_file), "ranged": in_env(check_ranged),
        "cover": in_env(check_cover), "versions": in_env(check_versions), "image": in_env(check_image), "i18n": lambda: check_page_i18n(p, expect, tap_key, errors),
        "board": lambda: check_board(browser), "cart fit": lambda: check_cart_fit(browser), "native limits": lambda: check_native_limits(browser), "float same": lambda: check_float_same(browser),
    }
    # T9_PAGE_PART=2/4: the second of four parts that take about the same time (the CI runs them side by side)
    part, parts = map(int, os.environ.get("T9_PAGE_PART", "1/1").split("/"))
    load = [0] * parts
    for name in sorted(CHECKS, key=lambda n: -SECONDS.get(n, 5)):
        at = load.index(min(load))
        load[at] += SECONDS.get(name, 5)
        if at != part - 1:
            CHECKS[name] = None
    for name, check in CHECKS.items():
        if check:
            t0 = time.monotonic()
            check()
            print(f"     {name}: {time.monotonic() - t0:.0f} s", flush=True)

    expect(not errors, f"no console errors/warnings {errors}")
    browser.close()

finish()
