"""Headless Chromium check of Mega Drive ROM files.
Needs a Python with playwright and a Chromium. usage: python3 tools/web_check.py PAGE.html OUTDIR ROM..."""
import pathlib
import sys

from playwright.sync_api import sync_playwright

PAGE, OUT, ROMS = pathlib.Path(sys.argv[1]).resolve().as_uri(), pathlib.Path(sys.argv[2]), sys.argv[3:]
OUT.mkdir(parents=True, exist_ok=True)
bad: list[str] = []
with sync_playwright() as p:
    b = p.chromium.launch(args=["--autoplay-policy=no-user-gesture-required"])
    for rom in map(pathlib.Path, ROMS):
        page = b.new_context(viewport={"width": 800, "height": 700}).new_page()
        page.on("pageerror", lambda e, g=rom.name: bad.append(f"{g}: {e}"))
        page.goto(PAGE)
        page.wait_for_function("window.tc !== undefined", timeout=8000)
        page.wait_for_timeout(500)
        page.evaluate("([n, d]) => tc.offerFile(Uint8Array.from(atob(d), c => c.charCodeAt(0)), n, 'megadrive')", [rom.name, __import__("base64").b64encode(rom.read_bytes()).decode()])
        page.wait_for_function("tc.programId() !== 'launcher'", timeout=20000)
        page.wait_for_timeout(500)
        page.locator("#screen").screenshot(path=str(OUT / f"{rom.stem}-notices.png"))
        page.keyboard.press("z", delay=100)            # the licenses
        page.wait_for_timeout(2500)
        f0, t0, loud = page.evaluate("tc.dbg(5)"), page.evaluate("performance.now()"), 0
        for step in range(8):
            page.wait_for_timeout(1000)
            page.keyboard.press("Enter" if step < 4 else "ArrowRight", delay=120)
            page.keyboard.press("x", delay=120)
            loud = max(loud, page.evaluate("tc.dbg(6)"))
            if step in (1, 7):
                page.locator("#screen").screenshot(path=str(OUT / f"{rom.stem}-{step}.png"))
        f1, t1 = page.evaluate("tc.dbg(5)"), page.evaluate("performance.now()")
        print(f"{rom.name}: program {page.evaluate('tc.programId()')}, error {page.evaluate('tc.error()')}, {(f1 - f0) * 1000 / (t1 - t0):.1f} console frames/s, loudest sample {loud}")
        if page.evaluate("tc.error()"):
            bad.append(f"{rom.name}: {page.evaluate('tc.error()')}")
        page.close()
    b.close()
print("web check:", "FAILED " + "; ".join(bad) if bad else "OK")
sys.exit(1 if bad else 0)
