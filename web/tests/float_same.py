"""Checks that the engine's float functions give the same bits on the web page, on other hosts and on a board.
Run alone: python web/tests/float_same.py"""
from lib import PAGE, ROOT, expect


def check_float_same(browser) -> None:
    page = browser.new_page()
    log: list[str] = []
    page.on("console", lambda m: log.append(m.text))
    page.goto(PAGE + "?cart=api-tour")
    page.wait_for_function("window.tc !== undefined", timeout=20000)
    page.evaluate("s => tc.load('lua', new TextEncoder().encode(s), 'float-same')", (ROOT / "tests/float_same.lua").read_text(encoding="utf-8"))
    page.wait_for_function("tc.programId() === 'float-same' && tc.dbg(5) > 40", timeout=20000)
    got = [line[line.index("SAME"):].strip() for line in log if "SAME" in line]
    want = (ROOT / "tests/float_same.expected").read_text(encoding="utf-8").splitlines()
    expect(got == want, f"float functions: {len(want)} lines as in tests/float_same.expected" + "".join(f"; {g!r}, want {w!r}" for g, w in zip(got, want) if g != w))
    page.close()


if __name__ == "__main__":
    import lib
    from playwright.sync_api import sync_playwright
    with sync_playwright() as p:
        b = p.chromium.launch()
        check_float_same(b)
        b.close()
    lib.finish()
