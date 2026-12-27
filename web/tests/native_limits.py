"""A runaway or hostile WASM program must stop with an error on the page, and the page must keep working.
Part of check.py. To run this test alone: python web/tests/native_limits.py"""
import base64
import subprocess
import sys

from lib import PAGE, ROOT, booted, expect, frames, tap_key, test_program  # noqa: E402
from lib import rafs  # noqa: E402


def leb(v: int) -> list[int]:
    out = []
    while True:
        b = v & 0x7F
        v >>= 7
        out.append(b | (0x80 if v else 0))
        if not v:
            return out


def sec(i: int, body: list[int]) -> list[int]:
    return [i, *leb(len(body)), *body]


def module(update: list[int], extra_funcs: list[list[int]] = (), mem_max: int | None = None) -> bytes:
    bodies = [[0, 0x0B], [0, *update, 0x0B], [0, 0x0B], *[[0, *f, 0x0B] for f in extra_funcs]]
    exports = [("memory", 2, 0), ("init", 0, 0), ("update", 0, 1), ("draw", 0, 2)]
    ex = [len(exports)]
    for name, kind, idx in exports:
        ex += [len(name), *name.encode(), kind, idx]
    mem = [1, 0, 1] if mem_max is None else [1, 1, 1, mem_max]
    code = [len(bodies)] + [x for b in bodies for x in (*leb(len(b)), *b)]
    return bytes([0, 0x61, 0x73, 0x6D, 1, 0, 0, 0, *sec(1, [1, 0x60, 0, 0]), *sec(3, [len(bodies), *[0] * len(bodies)]), *sec(5, mem), *sec(7, ex), *sec(10, code)])


CASES = {
    "endless loop": (module([0x03, 0x40, 0x0C, 0x00, 0x0B]), "time budget"),
    "endless recursion": (module([0x10, 3], [[0x10, 3, 0x01]]), "stack"),
    "memory.grow past the board's heap": (module([0x41, *leb(3000), 0x40, 0x00, 0x41, 0x7F, 0x47, 0x04, 0x40, 0x00, 0x0B]), None),
    "a trap": (module([0x00]), "wasm"),
}
def check_native_limits(browser) -> None:
    for native in (0, 1):
        for name, (wasm, want) in CASES.items():
            page = browser.new_page()
            page.goto(PAGE + f"?cart=api-tour&native={native}")
            page.wait_for_function("window.tc !== undefined", timeout=20000)
            page.evaluate("b64 => tc.load('wasm', Uint8Array.from(atob(b64), c => c.charCodeAt(0)), 'limit-test')", base64.b64encode(wasm).decode())
            rafs(page, 42)
            r = page.evaluate("() => ({ err: tc.error(), kind: tc.exports.native_unmetered(), frames: tc.perf().updates })")
            alive = page.evaluate("() => { const f = tc.perf().updates; return new Promise(r => setTimeout(() => r(tc.perf().updates >= f), 300)); }")
            expected = None if (want == "stack" and native == 0) else want
            ok = alive and ((r["err"] is None) if expected is None else (r["err"] is not None and expected in r["err"])) and r["kind"] == native
            expect(ok, f"native={native} {name}: kind {r['kind']}, error {r['err']!r}, page alive {alive}")
            page.close()
    for what, url, wasm, kind, line in (("zx-chopper-drop", "?cart=zx-chopper-drop", None, 2, "No estimate for emulators"),
                                        ("a plain WASM program on wasm3", "?cart=api-tour&native=0", module([]), 0, "chip:")):
        page = browser.new_page()
        page.add_init_script("localStorage.setItem('tc-settings-v1', JSON.stringify({chip: 2}))")
        page.goto(PAGE + url)
        page.wait_for_function("window.tc !== undefined", timeout=20000)
        if wasm:
            page.evaluate("b64 => tc.load('wasm', Uint8Array.from(atob(b64), c => c.charCodeAt(0)), 'plain-test')", base64.b64encode(wasm).decode())
        frames(page, 30, 20000)
        page.evaluate("tc.resetPerf()")
        page.wait_for_timeout(3000)
        r = page.evaluate("() => ({ line: tc.chip().text, kind: tc.exports.native_unmetered(), updates: tc.perf().updates, err: tc.error() })")
        ok = r["kind"] == kind and line in r["line"] and r["updates"] >= 150 and r["err"] is None
        expect(ok, f"ENFORCE {what}: kind {r['kind']}, line {r['line']!r}, {r['updates']} updates in 3 s")
        page.close()
    check_fast(browser)
    check_compiled(browser)


HALVES = """() => { const c = document.getElementById('screen'), g = c.getContext('2d');
  return [1, 3].map(q => g.getImageData(c.width * q >> 2, c.height >> 1, 1, 1).data[0] < 128 ? 1 : 0); }"""


def check_fast(browser) -> None:
    wasm = base64.b64encode(test_program("fast_prog").read_bytes()).decode()
    for chip, want in ((None, 1), (0, 1), (1, 0), (2, 0)):
        page = browser.new_page()
        if chip is not None:
            page.add_init_script(f"localStorage.setItem('tc-settings-v1', JSON.stringify({{chip: {chip}}}))")
        page.goto(PAGE + "?cart=api-tour")
        page.wait_for_function("window.tc !== undefined", timeout=20000)
        page.evaluate("b64 => tc.load('wasm', Uint8Array.from(atob(b64), c => c.charCodeAt(0)), 'fast-test')", wasm)
        booted(page, "fast-test", 3)
        got = page.evaluate(HALVES)
        expect(got == [want, want] and page.evaluate("tc.error()") is None, f"has('fast') with the chip setting {chip}: init and update see {got}, want {want}")
        if chip == 0:
            page.keyboard.press("Escape")
            rafs(page, 12)
            for key in ("ArrowDown",) * 3 + ("Enter",) + ("ArrowDown",) * 5 + ("Enter",):
                tap_key(page, key)
            mode = page.evaluate("tc.chip().mode")
            page.keyboard.press("Escape")
            frames(page, 10)
            got = page.evaluate(HALVES)
            expect(mode == 1 and got == [1, 1], f"has('fast') after the chip setting changed to {mode} while the program runs: {got}, still 1")
        page.close()


def check_compiled(browser) -> None:
    WORK = ROOT / "build/compiled-check"
    WORK.mkdir(parents=True, exist_ok=True)
    for flag, chip, kind, want in ((True, 0, 1, 1), (True, 2, 1, 1), (False, 0, 0, 1), (False, 2, 0, 0)):
        cart = WORK / f"fast-{int(flag)}.t9"
        subprocess.run([sys.executable, str(ROOT / "tools/pack.py"), "--type", "wasm", "--id", "fastprog", "--name", "Fast", *(["--compiled"] if flag else []), str(test_program("fast_prog")), str(cart)], check=True, capture_output=True)
        page = browser.new_page()
        page.add_init_script(f"localStorage.setItem('tc-settings-v1', JSON.stringify({{chip: {chip}}}))")
        page.goto(PAGE + "?cart=api-tour")
        page.wait_for_function("window.tc !== undefined", timeout=20000)
        kept = page.evaluate("""async b64 => { const b = await TCCart.rewrite(Uint8Array.from(atob(b64), c => c.charCodeAt(0)), { version: 7 });
          const e = tc.exports, at = e.prog_alloc(b.length); new Uint8Array(e.memory.buffer).set(b, at); e.boot_cart(at, b.length); return TCCart.parse(b).xflags; }""", base64.b64encode(cart.read_bytes()).decode())
        booted(page, "fastprog", 3)
        got = page.evaluate(HALVES)
        r = page.evaluate("() => ({ kind: tc.exports.native_unmetered(), err: tc.error() })")
        expect(kept == int(flag) and r == {"kind": kind, "err": None} and got == [want, want], f"--compiled {flag}, chip setting {chip}: xflags {kept}, {r}, has('fast') {got}, want {want}")
        page.close()


if __name__ == "__main__":
    import lib
    from playwright.sync_api import sync_playwright
    with sync_playwright() as p:
        b = p.chromium.launch()
        check_native_limits(b)
        b.close()
    lib.finish()
