"""Check of a pasted game on the web page.
Standalone: PLAYWRIGHT_BROWSERS_PATH=<browsers dir> python web/tests/page_check.py"""
import pathlib

import lib  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parents[2] / "engine"
HOW = "-- how: Move the box\n-- controls: left/right=move A=jump\n"
GOOD = ("-- id: pc-good\n-- name: Check good\n" + HOW +
        "x, ticks = 20, 0\nfunction _update()\n  ticks = ticks + 1\n  if btn(1) then x = x + 2 end\n  if btn(0) then x = x - 2 end\n"
        "  if x > 360 then x = 0 end\n  if x < 0 then x = 360 end\nend\n"
        "function _draw()\n  cls(0)\n  rectfill(x, 100, x + 19, 119, 7)\n  print('SCORE ' .. ticks, 8, 8, 7)\nend\n")
BAD = {
    "syntax": ("pc-syntax", "-- id: pc-syntax\n" + HOW + "function _update()\n  x = 1\nfunction _draw()\n  cls(0)\nend\n", ["syntax error", "line"]),
    "runtime": ("pc-runtime", "-- id: pc-runtime\n" + HOW + "function _update()\n  error('boom')\nend\nfunction _draw()\n  cls(0)\n  rectfill(10, 10, 30, 30, 7)\nend\n", ["runtime error", "boom"]),
    "blank": ("pc-blank", "-- id: pc-blank\n" + HOW + "function _update() end\nfunction _draw()\n  cls(0)\nend\n", ["blank"]),
    "ignores input": ("pc-deaf", "-- id: pc-deaf\n" + HOW + "ticks = 0\nfunction _update() ticks = ticks + 1 end\nfunction _draw()\n  cls(0)\n  print('T ' .. ticks, 8, 8, 7)\nend\n", ["does not react to the input"]),
    "too slow": ("pc-slow", "-- id: pc-slow\n" + HOW + "x = 0\nfunction _update()\n  if btn(1) then x = x + 1 end\n  local s = 0\n  for i = 1, 100000 do s = s + i % 7 end\nend\n"
                 "function _draw()\n  cls(0)\n  rectfill(x % 300, 100, x % 300 + 19, 119, 7)\nend\n", ["too slow"]),
}
LONG = ("-- id: pc-long\n" + HOW + "x = 0\nfunction _update()\n  if btn(1) then x = x + 1 end\nend\n"
        "function _draw()\n  cls(0)\n  rectfill(x % 300, 100, x % 300 + 19, 119, 7)\n  print('Use the arrow keys to move the little square around the whole screen carefully', 4, 4, 7)\nend\n")


def verdict(pg, wait_ms=20000):
    pg.wait_for_function("() => { const s = document.getElementById('game-check').dataset.state; return s && s !== 'running'; }", timeout=wait_ms)
    return (pg.evaluate("document.getElementById('game-check').dataset.state"), pg.inner_text("#game-check-head"), pg.inner_text("#game-check-list"))


def copied(pg):
    pg.click("#game-check-copy")
    pg.wait_for_function("document.getElementById('game-check-text').value.length > 0")
    return pg.evaluate("document.getElementById('game-check-text').value")


def check_page(env):
    expect = env.expect
    pg = env.page(env.page_url, "page-check")
    pg.evaluate("window.__gaps = []; let last = performance.now(); const tick = t => { window.__gaps.push(t - last); last = t; requestAnimationFrame(tick); }; requestAnimationFrame(tick)")

    env.paste(pg, GOOD, wait=0)
    state, head, _ = verdict(pg)
    pg.wait_for_function("tc.programId() === 'pc-good'", timeout=4000)
    spent = pg.inner_text("#game-check-time")
    expect(state == "ok" and head.startswith("✓") and pg.evaluate("tc.error()") is None, f"good game: {head!r} and it runs ({spent})")
    expect(not pg.is_visible("#game-check-copy") and not pg.is_visible("#game-check-play"), "good game: no copy and no play-anyway button")
    print(f"     good game: {spent}")
    gaps = pg.evaluate("window.__gaps")
    expect(len(gaps) > 10 and max(gaps) < 250, f"the check does not freeze the page ({len(gaps)} animation frames during the check, longest gap {max(gaps):.0f} ms)")
    pg.screenshot(path=str(lib.OUT / "page-check-ok.png"))

    for name, (gid, src, words) in BAD.items():
        env.paste(pg, src, wait=0)
        state, head, items = verdict(pg)
        shown = items.lower()
        text = copied(pg)
        expect(state == "bad" and head.startswith("⚠"), f"{name}: ⚠ and held back ({head!r})")
        expect(all(w in shown for w in words), f"{name}: the list names the problem ({items.splitlines()[:2]})")
        expect(text.startswith("Tiny9 check of my game") and "PROBLEMS" in text and all(w in text.lower() for w in words)
               and text.rstrip().endswith("send me the whole game file again."), f"{name}: copied report ({len(text)} chars) has the problem and the request")
        expect(pg.evaluate("tc.programId()") != gid, f"{name}: not started")
        expect(pg.is_visible("#game-check-play"), f"{name}: play-anyway button is there")
        if name == "syntax":
            expect("line" in text and "function _update()" in text, "syntax: the copied text has the line and its source")
            pg.screenshot(path=str(lib.OUT / "page-check-bad.png"))
        if name == "runtime":
            pg.click("#game-check-play")
            pg.wait_for_function("tc.programId() === 'pc-runtime'", timeout=4000)
            expect(True, "runtime: play anyway starts it")

    env.paste(pg, LONG, wait=0)
    state, head, items = verdict(pg)
    pg.wait_for_function("tc.programId() === 'pc-long'", timeout=4000)
    text = copied(pg)
    expect(state == "notes" and head.startswith("⚠") and "WARNINGS" in text and "long sentence" in text.lower(), f"long sentences: {head!r}, warning in the copied text")
    ragged = LONG.replace("pc-long", "pc-ragged").split("print(")[0] + "spr(sprite{'..##..', '.#..#.', '..##.'}, 10, 10)\nend\n"
    env.paste(pg, ragged, wait=0)
    state, head, items = verdict(pg)
    expect(state == "notes" and "different lengths" in items, f"ragged sprite rows: {head!r}, warning names the rows")
    pg.evaluate("TCCheck.limit.ms = 1500")
    env.paste(pg, BAD["too slow"][1].replace("100000", "4000000").replace("pc-slow", "pc-hang"), wait=0)
    state, head, items = verdict(pg)
    text = copied(pg)
    expect(state == "bad" and "did not finish" in text and pg.evaluate("tc.programId()") != "pc-hang", f"endless/very slow game: {head!r}, reported as not finished and held back")
    pg.evaluate("TCCheck.limit.ms = 30000")
    env.delete(pg, "pc-hang", "pc-ragged", "pc-good", *[v[0] for v in BAD.values()], "pc-long")
    pg.close()

    ru = env.ctx.browser.new_context(locale="ru-RU", viewport={"width": 390, "height": 844})
    rp = ru.new_page()
    rp.goto(env.page_url)
    rp.wait_for_function("window.tc !== undefined", timeout=8000)
    rp.fill("#game-code", BAD["runtime"][1])
    rp.click("#game-run")
    state, head, _ = verdict(rp)
    expect(head.startswith("⚠ Найден") and rp.inner_text("#game-check-time").startswith("проверено"), f"ru: headline {head!r}")
    expect(rp.inner_text("#game-check-copy").startswith("Скопировать") and copied(rp).startswith("Tiny9 check of my game"), "ru: button in Russian, copied text in English")
    ru.close()


if __name__ == "__main__":
    import lib
    lib.standalone(check_page, (390, 844), 2)
