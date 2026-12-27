#!/usr/bin/env python3
"""Tests of the console language in the CLI and the web page.

usage: python3 cli/tests/test_console.py [path/to/tiny9]

The web checks need web/dist/index.html (sh web/build.sh) and run in headless Chromium:
  PLAYWRIGHT_BROWSERS_PATH=<browsers dir> python cli/tests/test_console.py
Without Playwright, only the CLI checks run, and the script reports the skipped web checks."""
import os, re, subprocess, sys
from pathlib import Path

KIT = Path(__file__).resolve().parent.parent
ENGINE = KIT.parent / "engine"
TINY = sys.argv[1] if len(sys.argv) > 1 else str(KIT / "dist" / "tiny9-linux-x86_64")
WORK = KIT / "build" / "console-test"
WORK.mkdir(parents=True, exist_ok=True)
PAGE = KIT.parent / "web" / "dist" / "index.html"
fails = []

GAME = """-- name: Console test
-- id: console-test
x, hits, frames = 20, 0, 0
t = {n = 3, name = "box", 10, 20}
function _update()
  frames = frames + 1
  if btn(1) then x = x + 2 end
  if btn(0) then x = x - 2 end
  if btnp(4) then hits = hits + 1 end
end
function _draw()
  cls(0)
  rectfill(x, 100, x + 19, 119, 7)
  rectfill(0, 0, 399, 3, 7)
  print("HITS " .. hits, 8, 20, 7)
end
"""
(WORK / "game.lua").write_text(GAME)


def check(cond, what):
    print(("ok   " if cond else "FAIL ") + what)
    if not cond:
        fails.append(what)


def cli(script, **env):
    r = subprocess.run([TINY, "-c", script], capture_output=True, text=True, encoding="utf-8", cwd=WORK, env={**os.environ, **env}, timeout=120)
    return r.stdout, r.returncode


out, rc = cli("load game.lua; press right 10; peek x; peek frames; peek t")
check(rc == 0 and "loaded game.lua" in out, "load works")
check("\n40\n" in out and "\n10\n" in out and '{10, 20, n=3, name="box"}' in out, f"peek reads numbers and a table (x=40, frames=10): {out!r}")
out, _ = cli("load game.lua; run 5; poke x 100; peek x; run 2; peek x; peek hits")
check(re.search(r"poked x = 100\n> peek x\n100\n", out) is not None and out.rstrip().endswith("0"), "poke changes the game state")
out, rc = cli("load game.lua; poke x oops(; peek x")
check(rc == 1 and "error:" in out and "\n20\n" not in out, "a bad poke is an error and stops the script")

SCRIPT_SR = "load game.lua; press right 20; poke hits 7; save a; press left 15; peek x; peek hits; restore a; peek x; peek hits; run 0; press a 1; peek hits"
out, _ = cli(SCRIPT_SR)
lines = out.splitlines()
vals = [lines[i + 1] for i, l in enumerate(lines) if l.startswith("> peek")]
check(vals == ["30", "7", "60", "7", "8"], f"save/restore: {vals} (x after 15 frames left = 30, hits 7; restored 60 and 7; the A press makes 8)")
h1 = re.search(r"saved 'a' at frame 20", out) is not None
check(h1, "save reports the frame")
out2, _ = cli("load game.lua; press right 20; save a; run 0; press left+a 9; restore a; run 0")
hashes = re.findall(r"frame (\d+), screen ([0-9a-f]{8})", out2)
check(hashes[1][1] == hashes[-1][1] and hashes[-1][0] == "20", f"restore rebuilds the exact screen (hash {hashes[1][1]} == {hashes[-1][1]})")
out, rc = cli("load game.lua; restore nothing")
check(rc == 1 and "no save named" in out, "restore of an unknown name fails")
out, _ = cli("load game.lua; press right 5; record on; press right 10; poke hits 3; record off r1; reset; replay r1; peek x; peek hits")
check("recorded 2 commands as 'r1': press right 10; poke hits 3" in out, "record stores the commands")
tail = out.rstrip().splitlines()
check(tail[-1] == "3" and tail[-3] == "40", f"replay restarts at frame 0 and repeats the recording (x=40 after 10 frames right, hits=3): {tail[-4:]}")

a, _ = cli("load game.lua; run 2; screen")
b, _ = cli("load game.lua; run 2; screen")
check(a == b, "the text screen is stable between runs")
rows = [l for l in a.splitlines() if l.startswith("|")]
check(len(rows) == 60 and all(len(r) == 102 for r in rows), "screen is 100x60 characters in a frame")
check(rows[0].count("@") == 100 and rows[1].count(" ") == 0 or rows[0].strip("|").count("@") == 100, "a full-ink top bar of 4 px height is a row of @")
check(rows[25][1 + 5] == "@" or rows[25][1 + 5] != " ", "the player rectangle appears in the map")
f, _ = cli("load game.lua; run 2; screen full 0 0 20 6")
fr = [l for l in f.splitlines() if l.startswith("|")]
check(len(fr) == 6 and fr[0] == "|" + "#" * 20 + "|" and fr[4] == "|" + "." * 20 + "|", "screen full: one character per pixel, # = ink")
out, rc = cli("screen")
check(rc == 1 and "no game is loaded" in out, "screen without a game is an error")
out, _ = cli("load game.lua; run 3; shot s.png; pack", TINY9_PAGE="http://example.test/p.html")
check((WORK / "s.png").read_bytes()[:8] == b"\x89PNG\r\n\x1a\n" and "link (" in out and "http://example.test/p.html#cart=" in out and (WORK / "console-test.t9").exists(), "shot and pack write files and print the link")
out, _ = cli("load game.lua; report")
check("verdict: PASS" in out or "verdict: FAIL" in out, "report starts with a verdict")
r = subprocess.run([TINY], input="load game.lua\nrun 3\nexit\n", capture_output=True, text=True, cwd=WORK)
check("loaded game.lua" in r.stdout and "frame 3" in r.stdout, "tiny9 with no arguments reads commands from stdin")

try:
    from playwright.sync_api import sync_playwright
except ImportError:
    print("SKIP the web half: playwright is not importable (run with a Python that has playwright)")
    sys.exit(1 if fails else 0)
if not PAGE.exists():
    print("FAIL web/dist/index.html is missing: run sh web/build.sh")
    sys.exit(1)

check(subprocess.run([sys.executable, str(Path(__file__).resolve().parents[2] / "engine/tests/test_page_calls.py"), str(PAGE), TINY]).returncode == 0, "the calls of WASM programs on the page (tests/test_page_calls.py)")

SAME = [
    "load game.lua; run 30; screen; report",
    "load game.lua; press right 12; peek x; peek t; poke hits 5; peek hits; save s; press a 3; restore s; peek hits; screen full 0 0 40 8; log",
    "load game.lua; run 3; shot a.png; pack; help; board esp32s3-st7305-384x168; screen; board esp32s3-ls027b7dh01-400x240; screen",
    "load game.lua; run 4; record on; press right 5; record off z; replay z; peek x",
    "load game.lua; press up+nosuch 4",
    "peek x",
]
base = PAGE.as_uri()
with sync_playwright() as p:
    b = p.chromium.launch()
    ctx = b.new_context(viewport={"width": 1100, "height": 900})
    page = ctx.new_page()
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    for s in SAME:
        page.goto(base + "?debug=1")
        page.wait_for_function("window.tiny9 !== undefined", timeout=15000)
        page.evaluate("t => window.tiny9.addFile('game.lua', t)", GAME)
        want, _ = cli(s, TINY9_PAGE=base)
        got = page.evaluate("s => window.tiny9.command(s)", s)
        check(got == want, f"web console prints the same text as `tiny9 -c`: {s[:60]!r}")
        if got != want:
            import difflib
            print("".join(list(difflib.unified_diff(want.splitlines(True), got.splitlines(True), "cli", "web"))[:30]))
        if "shot a.png" in s:
            check(page.evaluate("window.tiny9.outputs().png.bytes.length") > 100 and page.locator("#dbg-shot").is_visible(), "the web shot is offered as PNG bytes and shown in the panel")
    page.goto(base + "?debug=1")
    page.wait_for_function("window.tiny9 !== undefined", timeout=15000)
    page.evaluate("t => window.tiny9.addFile('game.lua', t)", GAME)
    page.evaluate("window.tiny9.command('load game.lua')")
    page.fill("#dbg-in", "run 5"); page.press("#dbg-in", "Enter")
    page.wait_for_function("document.getElementById('dbg-out').textContent.includes('frame 5')")
    page.press("#dbg-in", "ArrowUp")
    check(page.input_value("#dbg-in") == "run 5", "the up arrow recalls the previous command")
    page.fill("#dbg-watch-in", "x"); page.click("#dbg-watch-add")
    page.check("#dbg-text")
    page.click("#dbg-step")
    page.wait_for_function("document.getElementById('dbg-watch').textContent.includes('x = 20')")
    check(page.locator("#dbg-screen").is_visible() and "1 char = 4x4 px" in page.inner_text("#dbg-screen"), "the watch list and the text screen show in the panel")
    check(page.evaluate("window.tiny9.frame()") == 6, "the step button runs one frame")
    check(not errors, f"no page errors: {errors}")

    link, _ = cli("load game.lua; pack", TINY9_PAGE="")
    frag = re.search(r"link \(\d+ chars\): (#cart=\S+)", link).group(1)
    script = "run 10; press right 20; peek x; report"
    q = page.context.new_page()
    q.goto(base + "?debug=1&run=" + script.replace(" ", "+").replace(";", "%3B") + frag)
    q.wait_for_function("document.title.startsWith('PASS') || document.title.startsWith('FAIL')", timeout=20000)
    rep = q.inner_text("#tiny9-report")
    want, _ = cli("load game.lua; " + script)
    check(rep.split("verdict:", 1)[1].split("\n", 1)[1].startswith(want.split("verdict:", 1)[1].split("\n", 1)[1][:200]), "?run= writes the report text, same as the CLI")
    check("\n60\n" in rep and "verdict: PASS" in rep, f"?run= text has the peek value and the verdict: {rep[:200]!r}")
    check(q.title().startswith("PASS frame 30"), f"the tab title is the one-line verdict: {q.title()!r}")
    check(q.locator("#game-confirm").is_hidden(), "no question was asked for a game in a ?run= link")
    import threading, http.server
    class H(http.server.SimpleHTTPRequestHandler):
        def __init__(s, *a, **k): super().__init__(*a, directory=str(WORK), **k)
        def end_headers(s): s.send_header("Access-Control-Allow-Origin", "*"); super().end_headers()
        def log_message(s, *a): pass
    srv = http.server.ThreadingHTTPServer(("127.0.0.1", 0), H)
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    url = f"http://127.0.0.1:{srv.server_port}/game.lua"
    q2 = page.context.new_page()
    q2.goto(base + "?debug=1&run=" + f"load+{url}%3Brun+7%3Bpeek+frames")
    q2.wait_for_function("document.title.startsWith('PASS') || document.title.startsWith('FAIL')", timeout=20000)
    check("loaded game.lua" in q2.inner_text("#tiny9-report") and "\n7\n" in q2.inner_text("#tiny9-report"), "load <url> fetches the game and ?run= runs it")
    srv.shutdown()
    q3 = page.context.new_page()
    q3.goto(base)
    q3.wait_for_function("window.tc !== undefined")
    check(q3.evaluate("window.tiny9 === undefined") and q3.locator("#debug").is_hidden(), "no console without ?debug=1")
    b.close()

print("\nFAILED:" if fails else "\nALL OK", *fails, sep="\n")
sys.exit(1 if fails else 0)
