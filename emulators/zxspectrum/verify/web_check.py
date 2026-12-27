"""Headless Chromium check of the ZX Spectrum games in web/dist/index.html.
The check saves screenshots into OUTDIR and reports console errors, page errors and emulation speed.
Run from emulators/zxspectrum with a Python that has playwright and a Chromium:
  python3 verify/web_check.py OUTDIR [id ...]"""
import json
import pathlib
import sys

from playwright.sync_api import sync_playwright

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent.parent
PAGE = (ROOT / "web/dist/index.html").as_uri()
OUT = pathlib.Path(sys.argv[1])
OUT.mkdir(parents=True, exist_ok=True)
GAMES = [g["id"] for g in json.loads((HERE.parent / "games.json").read_text())["games"]]
ONLY = sys.argv[2:] or GAMES
bad: list[str] = []

with sync_playwright() as p:
    b = p.chromium.launch()
    for gid in ONLY:
        ctx = b.new_context(viewport={"width": 800, "height": 600})
        page = ctx.new_page()
        page.on("pageerror", lambda e, g=gid: bad.append(f"{g}: {e}"))
        page.on("console", lambda m, g=gid: bad.append(f"{g}: {m.text}") if m.type == "error" else None)
        page.goto(PAGE + f"?cart=zx-{gid}")
        page.wait_for_function("window.tc !== undefined", timeout=8000)
        page.wait_for_timeout(500)
        page.locator("#screen").screenshot(path=str(OUT / f"{gid}-notices.png"))   # The license pages come first. A (the z key) starts the game.
        f0 = page.evaluate("tc.exports.con_frame()")
        t0 = page.evaluate("performance.now()")
        for step in range(6):
            page.wait_for_timeout(1000)
            for key in ("ArrowRight", "z"):
                page.keyboard.down(key); page.wait_for_timeout(120); page.keyboard.up(key)
            if step in (2, 5):
                page.locator("#screen").screenshot(path=str(OUT / f"{gid}-{step}.png"))
        f1 = page.evaluate("tc.exports.con_frame()")
        t1 = page.evaluate("performance.now()")
        fps = (f1 - f0) * 1000 / (t1 - t0)
        print(f"{gid}: program {page.evaluate('tc.programId()')}, error {page.evaluate('tc.error()')}, {fps:.1f} console frames/s (60 = full speed)")
        if page.evaluate("tc.error()"):
            bad.append(f"{gid}: tc.error")
        ctx.close()
    b.close()
print("web check:", "FAILED " + "; ".join(bad) if bad else "OK")
sys.exit(1 if bad else 0)
