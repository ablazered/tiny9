import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2] / "engine"
PAGE = (ROOT.parent / "web/dist/index.html").as_uri()
OUT = ROOT / "build/verify/page"
OUT.mkdir(parents=True, exist_ok=True)
problems: list[str] = []


def test_program(name: str) -> pathlib.Path:
    out = ROOT / "build/launch" / f"{name}.wasm"
    if not out.exists():
        subprocess.run(["sh", str(ROOT / "tools/build_wasm_prog.sh"), str(ROOT / "tests" / f"{name}.c"), str(out)], check=True, capture_output=True)
    return out
QUIET = ("ScriptProcessorNode is deprecated",)       # ScriptProcessorNode is used for audio on purpose, so its deprecation warning is expected


# web/hib.js stores one snapshot per origin, so each page load gets a new database. window.name 't9-keep-hib' keeps that database on reload.
ISOLATE_HIB = """(() => {
  const open = IDBFactory.prototype.open, fresh = Math.random().toString(36).slice(2);
  const suffix = () => {                       // read when the page opens its database: the page's own init scripts have run by then
    if (!window.name.startsWith('t9-keep-hib')) return fresh;
    if (!window.name.includes(':')) window.name += ':' + fresh;      // window.name stays with the tab through its reloads and loads
    return window.name.split(':')[1];
  };
  IDBFactory.prototype.open = function (name, ...rest) { return open.call(this, name === 'tiny9-hib' ? name + '-' + suffix() : name, ...rest); };
})()"""


OPEN_MORE = "document.addEventListener('DOMContentLoaded', () => { for (const d of document.querySelectorAll('#panel details:not(#chip-box)')) d.open = true; const st = document.createElement('style'); st.textContent = '#share[hidden] { display: block !important; }'; document.head.append(st); })"


def _isolating(new_context):
    def wrapped(self, *args, **kwargs):
        ctx = new_context(self, *args, **kwargs)
        ctx.add_init_script(ISOLATE_HIB)
        ctx.add_init_script(OPEN_MORE)
        return ctx
    return wrapped


from playwright.sync_api import Browser  # noqa: E402
Browser.new_context = _isolating(Browser.new_context)

# The default polling of wait_for_function (once per animation frame) can miss short deadlines on a loaded machine.
from playwright.sync_api import Page  # noqa: E402
_wait_for_function = Page.wait_for_function


def _polled(self, expression, *args, **kwargs):
    kwargs.setdefault("polling", 100)
    return _wait_for_function(self, expression, *args, **kwargs)


Page.wait_for_function = _polled


def expect(ok: bool, what: str) -> None:
    print(("ok   " if ok else "FAIL ") + what)
    if not ok:
        problems.append(what)


def rafs(page, n: int) -> None:
    page.evaluate("""n => new Promise(done => { const stop = setTimeout(done, 10000); const step = () => { if (--n <= 0) { clearTimeout(stop); done(); } else requestAnimationFrame(step); }; requestAnimationFrame(step); })""", n)


def frames(page, n: int = 2, timeout: int = 8000) -> None:
    start = page.evaluate("tc.dbg(5)")
    page.wait_for_function("f => tc.dbg(5) >= f", arg=start + n, timeout=timeout)


def booted(page, program_id: str, n: int = 2, timeout: int = 8000) -> None:
    page.wait_for_function("i => tc.programId() === i", arg=program_id, timeout=timeout)
    frames(page, n, timeout)


def tap_key(page, key: str, gap_ms: int = 80) -> None:
    page.keyboard.down(key)
    rafs(page, 5)
    page.keyboard.up(key)
    rafs(page, max(1, round(gap_ms * 0.06)))


def watch_console(page, errors: list[str], tag: str = "") -> None:
    pre = f"{tag}: " if tag else ""
    page.on("console", lambda m: errors.append(pre + m.text) if m.type in ("error", "warning") and not any(q in m.text for q in QUIET) else None)
    page.on("pageerror", lambda e: errors.append(f"{pre}{e}"))


def finish() -> None:
    print("ALL OK" if not problems else f"{len(problems)} problem(s)")
    sys.exit(1 if problems else 0)


def standalone(check, viewport=(390, 844), scale: int = 2) -> None:
    from playwright.sync_api import sync_playwright
    from paste_check import Env
    errors: list[str] = []
    with sync_playwright() as p:
        browser = p.chromium.launch()
        ctx = browser.new_context(viewport={"width": viewport[0], "height": viewport[1]}, device_scale_factor=scale)
        check(Env(ctx, PAGE, expect, tap_key, errors))
        expect(not errors, f"no page errors {errors}")
        browser.close()
    finish()
