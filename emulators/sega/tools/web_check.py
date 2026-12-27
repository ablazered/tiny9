"""Check the Sega games in web/dist/index.html (or the page named by T9_PAGE) in headless Chromium.
Reports screenshots (saved to OUTDIR), console and page errors, and speed in console frames per second (60 = full speed).
Requires Python with playwright, and Chromium.
usage: python3 tools/web_check.py OUTDIR [id ...]   (run in emulators/sega, after web/build.sh)"""
import json
import os
import pathlib
import sys

from playwright.sync_api import sync_playwright

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent.parent
PAGE = pathlib.Path(os.environ.get("T9_PAGE", ROOT / "web/dist/index.html")).resolve().as_uri()
OUT = pathlib.Path(sys.argv[1])
OUT.mkdir(parents=True, exist_ok=True)
GAMES = [g["id"] for g in json.loads((HERE.parent / "games.json").read_text())["games"] if g.get("page", True)]
ONLY = sys.argv[2:] or GAMES
bad: list[str] = []

with sync_playwright() as p:
    b = p.chromium.launch()
    for gid in ONLY:
        ctx = b.new_context(viewport={"width": 800, "height": 700})
        page = ctx.new_page()
        page.on("pageerror", lambda e, g=gid: bad.append(f"{g}: {e}"))
        page.on("console", lambda m, g=gid: bad.append(f"{g}: {m.text}") if m.type == "error" else None)
        page.goto(PAGE + f"?cart=sega-{gid}")
        page.wait_for_function("window.tc !== undefined", timeout=8000)
        page.wait_for_timeout(500)
        page.locator("#screen").screenshot(path=str(OUT / f"{gid}-notices.png"))     # The license pages come first. A (the z key) starts the game.
        page.keyboard.down("z"); page.wait_for_timeout(100); page.keyboard.up("z")
        page.wait_for_timeout(400)
        f0 = page.evaluate("tc.dbg(5)")
        t0 = page.evaluate("performance.now()")
        for step in range(8):
            page.wait_for_timeout(1000)
            for key in ("x", "ArrowRight", "z"):
                page.keyboard.down(key); page.wait_for_timeout(120); page.keyboard.up(key)
            if step in (2, 7):
                page.locator("#screen").screenshot(path=str(OUT / f"{gid}-{step}.png"))
        f1 = page.evaluate("tc.dbg(5)")
        t1 = page.evaluate("performance.now()")
        print(f"{gid}: program {page.evaluate('tc.programId()')}, error {page.evaluate('tc.error()')}, {(f1 - f0) * 1000 / (t1 - t0):.1f} console frames/s (60 = full speed)")
        if page.evaluate("tc.error()"):
            bad.append(f"{gid}: tc.error")
        ctx.close()
    b.close()
print("web check:", "FAILED " + "; ".join(bad) if bad else "OK")
sys.exit(1 if bad else 0)
