import pathlib

from playwright.sync_api import TimeoutError as PlaywrightTimeout

from launcher_shelves import Nav, tr
import subprocess

from paste_check import W, LOCALE

ROOT = pathlib.Path(__file__).resolve().parents[2] / "engine"
PAGE = (ROOT.parent / "web/dist/index.html").as_uri()
from lib import OUT  # noqa: E402
from lib import rafs  # noqa: E402
AUDIO = ROOT / "build/modem/web"
VENV_PY = ROOT.parent / "audio-modem/.venv/bin/python"
SIGNALS = ("brk-rx.t9", "brk-rx-F.ogg", "brk-rx-A.wav", "brk-rx-1984.t9", "brk-rx-1984-F.ogg")
CANVAS = "document.getElementById('screen').toDataURL()"
STATUS = "document.getElementById('rx-status').textContent"
VIEWPORT = dict(locale=LOCALE, viewport={"width": 390, "height": 844}, device_scale_factor=3, is_mobile=True, has_touch=True)


def make_signals() -> bool:
    script = ROOT.parent / "web/tests/make_modem_audio.py"
    if all((AUDIO / n).exists() and (AUDIO / n).stat().st_mtime > script.stat().st_mtime for n in SIGNALS):
        return True
    if not VENV_PY.exists():
        print(f"skip receive checks: no test signals in {AUDIO} and no modem reference to make them")
        return False
    subprocess.run([str(VENV_PY), "-W", "ignore", str(script), str(AUDIO)], check=True, capture_output=True)
    return True


def open_page(ctx, errors, tag, query=""):
    page = ctx.new_page()
    page.on("console", lambda m: errors.append(f"{tag}: {m.text}")
            if m.type in ("error", "warning") and "ScriptProcessorNode is deprecated" not in m.text else None)
    page.on("pageerror", lambda e: errors.append(f"{tag}: {e}"))
    page.goto(PAGE + query)
    page.wait_for_function("window.tc !== undefined", timeout=8000)
    rafs(page, 30)
    return page


def names(page) -> list[str]:
    return page.evaluate("tc.entries().map(e => e.name)")


def screen(page, name: str) -> None:
    page.locator("#screen").screenshot(path=str(OUT / f"web-modem-{name}.png"))


def receive_and_install(page, expect, tap_key, tag: str, timeout_ms: int, source, file_source: bool = True, name: str = "Lua Example (приём)", program: str = "lua-example") -> None:
    Nav(page, tap_key).to(tr(page, "Добавить игру"), tr(page, "Принять звуком"))
    rafs(page, 18)
    card = page.evaluate(CANVAS)
    screen(page, f"{tag}-card")
    tap_key(page, "z")
    listening = page.evaluate(CANVAS)
    expect(listening != card, f"{tag}: A on the Принять звуком tile opens the receiver screen")
    screen(page, f"{tag}-listen")
    if file_source:
        page.evaluate("TCReceive.pace.budgetMs = 0.1")    # One 0.2 s block per frame makes the progress visible
    source()
    if file_source:
        page.wait_for_function(f"/{W("Receiving:", "Приём:")} \\d+ /.test({STATUS})", timeout=timeout_ms)
    try:
        page.wait_for_function(f"l => {CANVAS} !== l", arg=listening, timeout=timeout_ms)
        progress = True
    except PlaywrightTimeout:
        progress = False
    expect(progress, f"{tag}: the receiver screen shows progress")
    screen(page, f"{tag}-progress")
    page.evaluate("TCReceive.pace.budgetMs = 8")
    page.wait_for_function(f"/{W("received", "принята")}/.test({STATUS})", timeout=timeout_ms)
    rafs(page, 24)
    expect(W("Game received", "принята") in page.evaluate(STATUS), f"{tag}: the page reports the cart received ({page.evaluate(STATUS)})")
    asking = page.evaluate(CANVAS)
    screen(page, f"{tag}-confirm")
    expect(name not in names(page), f"{tag}: nothing is installed before the answer")
    tap_key(page, "z")
    rafs(page, 18)
    expect(page.evaluate(CANVAS) != asking, f"{tag}: A on the question shows the result")
    screen(page, f"{tag}-result")
    expect(name in names(page), f"{tag}: the catalog has {name}")
    tap_key(page, "z")
    rafs(page, 18)
    screen(page, f"{tag}-installed")
    tap_key(page, "z")
    page.wait_for_function("tc.programId() === '" + program + "'", timeout=4000)
    rafs(page, 18)
    expect(page.evaluate("tc.error()") is None and page.evaluate(f"{CANVAS}.length") > 2000, f"{tag}: the received {name} runs")


def check_receive(p, expect, tap_key, errors: list[str]) -> None:
    if not make_signals():
        return
    browser = p.chromium.launch()
    for tag, wav in (("F", "brk-rx-F.ogg"), ("A", "brk-rx-A.wav")):
        ctx = browser.new_context(**VIEWPORT)
        page = open_page(ctx, errors, f"receive {tag}")
        expect(page.locator("#game-file").count() == 1, f"{tag}: the page has the file input")
        receive_and_install(page, expect, tap_key, tag, 120000, lambda: page.set_input_files("#game-file", str(AUDIO / wav)))
        ctx.close()

    ctx = browser.new_context(**VIEWPORT)
    page = open_page(ctx, errors, "receive 1984")                # A cart of exactly 1984 bytes: the file ends with the last packet, so the decoder's delay must be flushed
    receive_and_install(page, expect, tap_key, "F1984", 120000, lambda: page.set_input_files("#game-file", str(AUDIO / "brk-rx-1984-F.ogg")), name="Rx 1984", program="rx-1984")
    ctx.close()

    check_game_then_cancel(browser, expect, tap_key, errors)
    browser.close()
    check_microphone(p, expect, tap_key, errors)


def check_game_then_cancel(browser, expect, tap_key, errors) -> None:
    ctx = browser.new_context(**VIEWPORT)
    page = open_page(ctx, errors, "receive game", "?cart=lua-example")
    expect(page.evaluate("tc.programId()") == "lua-example", "a game runs before the file is chosen")
    page.evaluate("TCReceive.pace.budgetMs = 0.1")
    page.set_input_files("#game-file", str(AUDIO / "brk-rx-F.ogg"))
    page.wait_for_function("tc.programId() === 'launcher'", timeout=5000)
    page.wait_for_function(f"/{W("Receiving:", "Приём:")} \\d+ /.test({STATUS})", timeout=20000)
    tap_key(page, "x")
    page.wait_for_function(f"/{W("canceled", "отменён")}/.test({STATUS})", timeout=5000)
    expect("Lua Example (приём)" not in names(page), "B cancels the reception: nothing installed")
    ctx.close()


def check_microphone(p, expect, tap_key, errors) -> None:
    browser = p.chromium.launch(args=["--use-fake-ui-for-media-stream", "--use-fake-device-for-media-stream",
                                      f"--use-file-for-fake-audio-capture={AUDIO / 'brk-rx-A.wav'}"])
    ctx = browser.new_context(permissions=["microphone"], **VIEWPORT)
    page = open_page(ctx, errors, "receive mic")
    receive_and_install(page, expect, tap_key, "mic", 180000, lambda: None, file_source=False)
    ctx.close()
    browser.close()
