"""Checks the page in English and Russian and saves screenshots to build/page-i18n/.
Usage: PLAYWRIGHT_BROWSERS_PATH=<browsers dir> python web/tests/page_i18n.py"""
import base64
import pathlib
import re
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[2] / "engine" / "tools"))
import png  # noqa: E402
from paste_check import Env, LUA  # noqa: E402
from page_check import BAD, GOOD, LONG, verdict
from lib import rafs  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parents[2] / "engine"
PAGE = (ROOT.parent / "web/dist/index.html").as_uri()
OUT = ROOT / "build/page-i18n"
AUDIO = ROOT / "build/modem/web"
CYR = re.compile("[А-Яа-яЁё]")
NAME_OF_RU = re.compile("русский", re.I)       # The language button shows the Russian language name in Russian.
TEXTS = """() => { const out = [document.title];
  for (const el of document.querySelectorAll('#app *')) for (const a of ['aria-label', 'placeholder', 'title', 'alt']) if (el.getAttribute(a)) out.push(el.getAttribute(a));
  for (const id of ['panel', 'chip', 'tiny9-report']) out.push(document.getElementById(id).innerText);
  return out.join('\\n'); }"""
FAKE_PAD = """navigator.getGamepads = () => window.__pad ? [{ connected: true, mapping: window.__pad.mapping, id: window.__pad.id, buttons: [], axes: [0, 0] }] : [];"""


def ramp_png(w=16, h=16) -> bytes:
    return png.encode(w, h, [bytes(x * 255 // (w - 1) for x in range(w))] * h)


class Lang:
    def __init__(self, browser, lang, expect, tap_key, errors, wide=False):
        self.lang, self.expect, self.tap_key = lang, expect, tap_key
        size = {"width": 1440, "height": 900} if wide else {"width": 430, "height": 900}
        self.ctx = browser.new_context(locale="ru-RU" if lang == "ru" else "en-US", viewport=size, permissions=["clipboard-read", "clipboard-write"])
        self.ctx.add_init_script(FAKE_PAD)
        self.env = Env(self.ctx, PAGE, expect, tap_key, errors)
        self.strings = None

    def open(self, query=""):
        pg = self.env.page(PAGE + query, f"i18n {self.lang}")
        self.strings = pg.evaluate("TCI18n.strings()")
        return pg

    def shot(self, pg, name, check=True):
        OUT.mkdir(parents=True, exist_ok=True)
        rafs(pg, 9)
        pg.screenshot(path=str(OUT / f"{self.lang}-{name}.png"), full_page=True)
        text = pg.evaluate(TEXTS)
        if self.lang == "en":
            self.expect(not CYR.search(NAME_OF_RU.sub("", text)), f"en {name}: no Russian on the page" + (f" ({[l for l in text.splitlines() if CYR.search(NAME_OF_RU.sub('', l))][:3]})" if CYR.search(NAME_OF_RU.sub("", text)) else ""))
        else:
            left = [s["en"] for s in self.strings.values() if s["en"] != s["ru"] and len(s["en"]) > 4 and s["en"] in text]
            self.expect(not left, f"ru {name}: no English sentence of the table on the page" + (f" ({left[:3]})" if left else ""))
        return text

    def say(self, pg, ident="game-status"):
        return pg.inner_text("#" + ident)


def states(L: Lang, browser):
    env, expect, ru = L.env, L.expect, L.lang == "ru"
    word = (lambda en, rus: rus if ru else en)
    pg = L.open()
    pg.evaluate("document.querySelectorAll('#panel details:not([hidden])').forEach(d => { d.open = true; })")
    expect(pg.evaluate("document.documentElement.lang") == L.lang and pg.evaluate("document.title") == "Tiny9", f"{L.lang}: page language from the browser, tab title")
    expect(pg.evaluate("tc.exports.lang_get()") == (1 if ru else 0), f"{L.lang}: the console speaks the same language")
    L.shot(pg, "01-launch")
    expect(word("Add a game", "Добавить игру") in pg.evaluate(TEXTS), f"{L.lang}: the panel is in {L.lang}")

    cases = {"empty": ("", word("Nothing to run", "Запускать нечего")), "unknown": ("hello world", word("This is not a game", "Это не игра")), "link": ("file://x", word("not supported", "не подходит")),
             "base64": (base64.b64encode(b"TCRT" + bytes(20)).decode(), word("game in base64", "Tiny9 в base64")), "net": ("http://127.0.0.1:1/x.lua", word("Could not load", "Не удалось загрузить"))}
    for name, (text, want) in cases.items():
        pg.fill("#game-code", text); pg.click("#game-run")
        pg.wait_for_function("document.getElementById('game-status').textContent.length > 0 && !/^(Loading|Загрузка)/.test(document.getElementById('game-status').textContent)", timeout=8000)
        expect(want in L.say(pg), f"{L.lang} paste {name}: {L.say(pg)!r}")
        L.shot(pg, f"02-paste-{name}")
    pg.click("#game-share")
    expect(word("Nothing to share", "нечем поделиться") in L.say(pg), f"{L.lang}: share with no game says so")

    env.paste(pg, GOOD, wait=0); verdict(pg); pg.wait_for_function("tc.programId() === 'pc-good'", timeout=4000)
    expect(pg.inner_text("#game-check-head").startswith("✓") and word("Started", "Запущено") in L.say(pg) and word("checked in", "проверено за") in pg.inner_text("#game-check-time"), f"{L.lang} check ok: {pg.inner_text('#game-check-head')!r} / {L.say(pg)!r}")
    L.shot(pg, "03-check-ok")
    pg.click("#game-share")
    pg.wait_for_function("document.getElementById('game-status').textContent.includes('" + word("Link copied", "Ссылка скопирована") + "')", timeout=4000)
    L.shot(pg, "04-share-link")
    pg.click("#game-share-text")
    pg.wait_for_function("document.getElementById('game-status').textContent.includes('" + word("Text copied", "Текст скопирован") + "')", timeout=4000)
    L.shot(pg, "05-share-text")
    env.paste(pg, LONG, wait=0); verdict(pg)
    expect(word("Playable · ", "Можно играть · ") in pg.inner_text("#game-check-head"), f"{L.lang} check notes: {pg.inner_text('#game-check-head')!r}")
    pg.click("#game-check-copy"); pg.wait_for_function("document.getElementById('game-check-status').textContent !== ''")
    L.shot(pg, "06-check-notes")
    gid, src, _ = BAD["runtime"]
    env.paste(pg, src, wait=0); verdict(pg)
    expect(word("Game not launched", "Игра не запущена") in L.say(pg) and pg.inner_text("#game-check-play") == word("Play anyway", "Всё равно запустить"), f"{L.lang} check problems: held, {L.say(pg)!r}")
    L.shot(pg, "07-check-problems")
    env.paste(pg, "-- id: pc-load\n-- how: x\n-- controls: y\nerror('does not load')\nfunction _draw() cls(0) end\n", wait=0); verdict(pg)
    pg.click("#game-check-play"); pg.wait_for_function("!document.getElementById('game-error').hidden", timeout=6000)
    expect(word("Error on line", "Ошибка в строке") in pg.inner_text("#game-error-title"), f"{L.lang} error panel: {pg.inner_text('#game-error-title')!r}")
    pg.click("#game-copy"); pg.wait_for_function("document.getElementById('game-copy-status').textContent !== ''")
    L.shot(pg, "08-error-panel")
    pg.evaluate("localStorage.setItem('tc-settings-v1', JSON.stringify({chip: 2}))"); pg.reload(); pg.wait_for_function("window.tc !== undefined")
    pg.evaluate("document.querySelectorAll('#panel details:not([hidden])').forEach(d => { d.open = true; })")
    gid, src, _ = BAD["too slow"]
    env.paste(pg, src, wait=0); verdict(pg); pg.click("#game-check-play")
    pg.wait_for_function("!document.getElementById('game-error').hidden", timeout=15000)
    expect(word("Too slow for the chip", "Слишком медленно для платы") in pg.inner_text("#game-error-title"), f"{L.lang} slow-frame panel: {pg.inner_text('#game-error-code')!r}")
    L.shot(pg, "09-slow-frame")
    expect(word("chip:", "чип:") in pg.evaluate("tc.chip().text"), f"{L.lang} chip line: {pg.evaluate('tc.chip().text')!r}")
    pg.evaluate("localStorage.removeItem('tc-settings-v1')")

    c1 = env.cart(pg, "i18n-c", "I18N cart", "ONE", 1); c2 = env.cart(pg, "i18n-c", "I18N cart", "TWO", 2)
    pg.fill("#game-code", env.b32(pg, c1)); pg.click("#game-run"); pg.wait_for_selector("#game-confirm:not([hidden])")
    expect(word("Install", "Установить") in pg.inner_text("#game-confirm-text") and pg.inner_text("#game-opt-yes") == word("A: Yes", "A: Да"), f"{L.lang} install question: {pg.inner_text('#game-confirm-text')!r}")
    L.shot(pg, "10-install-ask")
    L.tap_key(pg, "z"); pg.wait_for_function("tc.programId() === 'i18n-c'", timeout=6000)
    env.paste(pg, "-- id: i18n-c\n-- name: I18N cart\n-- how: x\n-- controls: y\nfunction _draw() cls(0) end\n", wait=0); pg.wait_for_function("document.getElementById('game-status').textContent !== ''", timeout=20000)
    pg.fill("#game-code", env.b32(pg, c2)); pg.click("#game-run"); pg.wait_for_selector("#game-confirm:not([hidden])")
    L.tap_key(pg, "z"); pg.wait_for_selector("#game-opt-copy", timeout=6000)
    L.shot(pg, "11-clash")
    expect(pg.inner_text("#game-opt-copy") == word("Install as a copy", "Оставить обе"), f"{L.lang} clash buttons: {pg.inner_text('#game-confirm-buttons')!r}")
    L.tap_key(pg, "x"); pg.wait_for_function("document.getElementById('game-confirm').hidden")
    expect(word("canceled", "отменена") in L.say(pg), f"{L.lang} cancel: {L.say(pg)!r}")
    env.delete(pg, "i18n-c", "pc-good", "pc-long", "pc-runtime", "pc-slow", "pc-load")

    pg.evaluate("location.hash = '#picture'"); pg.wait_for_selector("#image[open]", timeout=4000)
    pg.set_input_files("#image-file", {"name": "x.png", "mimeType": "image/png", "buffer": b"not a picture"})
    pg.wait_for_function("document.getElementById('image-status').textContent !== ''")
    L.shot(pg, "12-image-bad")
    pg.set_input_files("#image-file", {"name": "ramp.png", "mimeType": "image/png", "buffer": ramp_png()})
    pg.wait_for_function("!document.getElementById('image-add').disabled", timeout=6000)
    expect(word("pixels", "пикселей") in pg.inner_text("#image-status"), f"{L.lang} image info: {pg.inner_text('#image-status')!r}")
    pg.click("#image-add"); pg.wait_for_function("document.getElementById('image-status').textContent.includes('ramp')")
    L.shot(pg, "13-image-added")
    pg.evaluate("localStorage.removeItem('tc-images-v1')")

    pg.set_input_files("#game-file", {"name": "x.wav", "mimeType": "audio/wav", "buffer": b"not sound"})
    pg.wait_for_function("document.getElementById('rx-status').textContent !== ''", timeout=6000)
    expect(word("Could not read", "Не удалось прочитать") in pg.inner_text("#rx-status"), f"{L.lang} rx bad file: {pg.inner_text('#rx-status')!r}")
    L.shot(pg, "14-rx-bad")
    pg.evaluate("window.__pad = { mapping: 'standard', id: 'Test pad' }"); pg.wait_for_function("document.getElementById('pad-status').textContent.includes('Test pad')", timeout=4000)
    expect(word("Gamepad: Test pad", "Геймпад: Test pad") in pg.inner_text("#pad-status"), f"{L.lang} gamepad status: {pg.inner_text('#pad-status')!r}")
    pg.evaluate("window.__pad = { mapping: '', id: 'Odd pad' }"); pg.wait_for_function("!document.getElementById('pad-status').textContent.includes('Test pad')", timeout=4000)
    L.shot(pg, "15-gamepad")
    pg.evaluate("window.__pad = null")
    pg.close()

    pg = L.open("?debug=1")
    env.paste(pg, GOOD, wait=0); pg.wait_for_function("tc.programId() === 'pc-good'", timeout=6000)
    pg.wait_for_function("document.getElementById('dbg-frame').textContent.trim() !== ''", timeout=6000)
    pg.click("#dbg-pause"); pg.wait_for_function("document.getElementById('dbg-pause').textContent === '" + word("Resume", "Продолжить") + "'", timeout=4000)
    expect(pg.inner_text("#dbg-pause") == word("Resume", "Продолжить") and word("frame", "кадр") in pg.inner_text("#dbg-frame"), f"{L.lang} debug: {pg.inner_text('#dbg-pause')!r}, {pg.inner_text('#dbg-frame')!r}")
    L.shot(pg, "16-debug")
    pg.close()


def switch(browser, expect, tap_key, errors):
    L = Lang(browser, "en", expect, tap_key, errors)
    pg = L.open()
    pg.click("[data-lang=ru]"); pg.wait_for_function("document.documentElement.lang === 'ru' && tc.exports.lang_get() === 1", timeout=4000)
    stored = pg.evaluate("JSON.parse(localStorage.getItem('tc-settings-v1')).lang")
    expect(stored == 1 and pg.evaluate("tc.exports.lang_get()") == 1 and pg.evaluate("document.documentElement.lang") == "ru" and CYR.search(pg.inner_text("#game-run")) is not None,
           f"switch to Russian: stored {stored}, the console speaks Russian, the buttons are Russian")
    pg.fill("#game-code", ""); pg.click("#game-run")
    said = pg.inner_text("#game-status")
    pg.click("[data-lang=en]"); pg.wait_for_function("document.documentElement.lang === 'en' && tc.exports.lang_get() === 0", timeout=4000)
    expect(CYR.search(said) and not CYR.search(pg.inner_text("#game-status")) and pg.evaluate("tc.exports.lang_get()") == 0, f"a status line already on the screen follows the switch ({said!r} -> {pg.inner_text('#game-status')!r})")
    pg.evaluate("tc.exports.lang_set(1)"); pg.wait_for_function("document.documentElement.lang === 'ru'", timeout=3000)
    expect(pg.evaluate("JSON.parse(localStorage.getItem('tc-settings-v1')).lang") == 1, "the console's Language row moves the page")
    pg.reload(); pg.wait_for_function("window.tc !== undefined")
    expect(pg.evaluate("document.documentElement.lang") == "ru", "a stored language beats an English browser")
    pg.close(); L.ctx.close()
    ctx = browser.new_context(locale="ru-RU")
    pg = Env(ctx, PAGE, expect, tap_key, errors).page(PAGE, "i18n legacy")
    expect(pg.evaluate("document.documentElement.lang") == "ru" and pg.evaluate("localStorage.getItem('tc-settings-v1')") is None, "a Russian browser starts in Russian and stores nothing until the player chooses")
    ctx.close()


def received(browser, expect, tap_key, errors):
    from receive import make_signals, open_page, receive_and_install, VIEWPORT
    if not make_signals():
        return
    ctx = browser.new_context(**VIEWPORT)
    page = open_page(ctx, errors, "received check")
    receive_and_install(page, expect, tap_key, "check", 120000, lambda: page.set_input_files("#game-file", str(AUDIO / "brk-rx-F.ogg")))
    page.wait_for_function("document.getElementById('game-check').dataset.state && document.getElementById('game-check').dataset.state !== 'running'", timeout=20000)
    state = page.evaluate("document.getElementById('game-check').dataset.state")
    if page.evaluate("document.documentElement.lang") == "ru":
        page.click("[data-lang=en]"); page.wait_for_function("document.documentElement.lang === 'en'", timeout=4000)
    expect(page.inner_text("#game-check-from") == "Received by sound: \"Lua Example (приём)\"" and state in ("ok", "notes") and page.is_visible("#game-check-copy") == (state == "notes"),
           f"received cart is checked: {page.inner_text('#game-check-from')!r} {page.inner_text('#game-check-head')!r} {page.inner_text('#game-check-list')!r}")
    page.screenshot(path=str(OUT / "en-17-received.png"), full_page=True)
    page.click("[data-lang=ru]"); page.wait_for_function("document.documentElement.lang === 'ru'", timeout=4000)
    expect(page.inner_text("#game-check-from") == "Игра принята по звуку: «Lua Example (приём)»", f"the line about the received cart follows the switch: {page.inner_text('#game-check-from')!r}")
    page.screenshot(path=str(OUT / "ru-17-received.png"), full_page=True)
    ctx.close()


def check_page_i18n(p, expect, tap_key, errors):
    browser = p.chromium.launch()
    for lang in ("en", "ru"):
        L = Lang(browser, lang, expect, tap_key, errors)
        states(L, browser)
        L.ctx.close()
    for lang in ("en", "ru"):
        L = Lang(browser, lang, expect, tap_key, errors, wide=True)
        pg = L.open(); env = L.env
        env.paste(pg, GOOD, wait=0); verdict(pg); pg.wait_for_function("tc.programId() === 'pc-good'", timeout=4000); rafs(pg, 36)
        pg.screenshot(path=str(OUT / f"page-{lang}.png"))
        env.delete(pg, "pc-good")
        L.ctx.close()
    switch(browser, expect, tap_key, errors)
    received(browser, expect, tap_key, errors)
    browser.close()


if __name__ == "__main__":
    from playwright.sync_api import sync_playwright
    import lib
    errs: list[str] = []
    with sync_playwright() as p:
        check_page_i18n(p, lib.expect, lib.tap_key, errs)
    lib.expect(not errs, f"no console errors {errs}")
    lib.finish()
