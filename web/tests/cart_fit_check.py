"""Checks that large games run on large boards, and that the C3 refuses them and states the reason.
Run alone: python web/tests/cart_fit_check.py"""
from lib import PAGE, expect, frames  # noqa: E402

GAMES = ("isaac", "liero", "rogue", "pole-chudes", "ksp", "mega-man-2", "sundial-isles", "kettle-wars", "night-shift", "vlak", "ballerburg", "freecell", "micropolis")
RUNS_ON = ("esp32s3-ls027b7dh01-400x240", "esp32s3-st7305-400x300", "esp32s3-st7305-384x168")
TOO_SMALL = "esp32c3-st7567-128x64"
C_GAMES, NO_WASM = ("kettle-wars", "night-shift", "micropolis"), "WASM does not run on this device"      # The C3 does not run WASM, so a C game is refused for this reason before the game's requirements are read.


def run_on(browser, board: str, cart: str):
    ctx = browser.new_context(viewport={"width": 1280, "height": 900})
    page = ctx.new_page()
    errors: list[str] = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.goto(PAGE)
    page.evaluate("b => localStorage.setItem('tc-settings-v1', JSON.stringify({board: b}))", board)
    page.goto(PAGE + "?cart=" + cart)
    page.wait_for_function("window.tc !== undefined && tc.programId() !== undefined", timeout=8000)
    frames(page, 30, 20000)
    result = (page.evaluate("tc.board().id"), page.evaluate("tc.error()"), page.evaluate("tc.programId()"), errors)
    ctx.close()
    return result


def check_cart_fit(browser) -> None:
    for cart in GAMES:
        got, err, prog, errors = run_on(browser, TOO_SMALL, cart)
        expect(got == TOO_SMALL and err is not None and (NO_WASM in err if cart in C_GAMES else " KB " in err or "screen of at least" in err), f"{TOO_SMALL}: {cart} refused with the reason: {err!r}")
        expect(not errors, f"{TOO_SMALL}: {cart}: no page errors {errors}")
        for board in RUNS_ON:
            got, err, prog, errors = run_on(browser, board, cart)
            expect(got == board and err is None and prog == cart, f"{board}: {cart} runs (error {err!r}, program {prog!r})")
            expect(not errors, f"{board}: {cart}: no page errors {errors}")


if __name__ == "__main__":
    import lib
    from playwright.sync_api import sync_playwright
    with sync_playwright() as p:
        b = p.chromium.launch()
        check_cart_fit(b)
        b.close()
    lib.finish()
