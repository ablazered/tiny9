"""Checks the console embedded in an <iframe> and the links that open a game.
Standalone: python web/tests/embed_check.py"""
import re

import lib
from lib import OUT, PAGE, rafs, tap_key
from device_check import BOXES, check_layout, overlap, screen_width

GAMES = ["ksp", "mega-man-2", "sundial-isles", "kettle-wars", "night-shift", "captcha-the-flak", "liero", "rogue", "pole-chudes", "doom", "vlak", "ballerburg", "freecell", "offline-dino", "micropolis", "lua-example"]
BOARD = "esp32s3-st7305-400x300"
INK = "() => { const s = new Uint8Array(tc.exports.memory.buffer, tc.exports.screen(), 6000); let n = 0; for (const b of s) for (let i = 0; i < 8; i++) n += (b >> i) & 1; return n; }"
CANVAS_PNG = "document.getElementById('screen').toDataURL()"
TRACK_AUDIO = "(() => { const AC = window.AudioContext; window.__ac = []; window.AudioContext = class extends AC { constructor(...a) { super(...a); window.__ac.push(this); } }; })()"
LINK = "() => { const r = document.getElementById('embed-open').getBoundingClientRect(); return { x: r.x, y: r.y, w: r.width, h: r.height, href: document.getElementById('embed-open').href }; }"
INSIDE = "() => ({ sw: document.documentElement.scrollWidth, sh: document.documentElement.scrollHeight, w: innerWidth, h: innerHeight })"


def parent(ctx, name, frames):
    html = "".join(f'<iframe src="{PAGE}{q}" width="{w}" height="{h}" style="border:0;display:block;margin:0 0 10px"></iframe>' for q, w, h in frames)
    path = OUT / f"embed-parent-{name}.html"
    path.write_text(f"<!doctype html><body style='margin:0;background:#888'>{html}</body>")
    pg = ctx.new_page()
    pg.goto(path.as_uri())
    out = []
    for fr in pg.frames[1:]:
        fr.wait_for_function("window.tc !== undefined", timeout=8000)
        out.append(fr)
    for fr in out:
        rafs(fr, 20)
    return pg, out


def check_open_cart(env) -> None:
    expect = env.expect
    for game in GAMES:
        pg = env.page(PAGE + f"?cart={game}", f"embed open {game}")
        rafs(pg, 20)
        pid = pg.evaluate("tc.programId()")
        expect(pid != "launcher" and pg.evaluate("tc.error()") is None and pg.evaluate(INK) > 50 and not pg.locator("#note").is_visible(),
               f"?cart={game}: the game runs at once (program {pid!r}, {pg.evaluate(INK)} ink pixels, no notice)")
        pg.close()
    pg = env.page(PAGE + "?debug=1&cart=lua-example", "embed open in the console")
    pid = pg.evaluate("tc.programId()")
    expect(pid == "lua-example", f"?debug=1&cart=lua-example: the console runs the game (program {pid!r})")
    pg.close()
    for query in ("?cart=no-such-game", "?embed=1&cart=no-such-game"):
        pg = env.page(PAGE + query, "embed open missing")
        rafs(pg, 20)
        note = pg.inner_text("#note") if pg.locator("#note").is_visible() else ""
        expect(pg.evaluate("tc.programId()") == "launcher" and "no-such-game" in note and "\n" not in note.strip() and pg.locator("#device").is_visible() and pg.evaluate(INK) > 50,
               f"{query}: an unknown id shows the launcher and the notice {note!r}, the console is on the page")
        pg.close()


def check_sizes(env) -> None:
    expect = env.expect
    ctx = env.ctx.browser.new_context(viewport={"width": 900, "height": 700})
    shape = {}
    for w, h in ((400, 500), (800, 600)):
        pg, (fr,) = parent(ctx, f"size-{w}", [("?embed=1&cart=lua-example", w, h)])
        name = f"embed {w}x{h}"
        b = fr.evaluate(BOXES)
        inside = fr.evaluate(INSIDE)
        shown = {s: fr.locator(s).is_visible() for s in ("#panel", "#lang", "#embed", "#rx-status", "#view", "#add", "#image", "#chip-box")}
        expect(not any(shown.values()), f"{name}: no side panel, settings row, paste, picture, receive or language parts are shown {shown}")
        dev = b["dev"]
        expect(dev["x"] >= -0.01 and dev["y"] >= -0.01 and dev["x"] + dev["w"] <= w + 0.01 and dev["y"] + dev["h"] <= h + 0.01 and inside["sw"] <= w and inside["sh"] <= h,
               f"{name}: the device is inside the frame, no scrollbars ({dev['x']:.0f}, {dev['y']:.0f}, {dev['w']:.0f} x {dev['h']:.0f}; page {inside['sw']} x {inside['sh']})")
        sc = b["screen"]
        expect(abs(sc["w"] / sc["h"] - 400 / 240) < 0.01 and sc["w"] >= 0.8 * min(w, 400), f"{name}: the screen is {sc['w']:.0f} x {sc['h']:.0f} CSS px, the panel's aspect, large for the frame")
        expect(not any(overlap(a, c) for i, (_, a) in enumerate(b["buttons"]) for _, c in b["buttons"][i + 1:]), f"{name}: no two buttons overlap")
        check_layout(expect, name, b)
        link = fr.evaluate(LINK)
        expect(fr.locator("#embed-open").is_visible() and link["x"] + link["w"] <= w and link["y"] + link["h"] <= h and "?cart=lua-example" in link["href"] and "embed" not in link["href"],
               f"{name}: the 'open full page' link is in the frame's corner and leads to the full page of the game ({link['href'].split('/')[-1]})")
        parts = [("screen", sc), ("dpad", b["dpad"])] + b["buttons"]
        expect(not any(overlap({"x": link["x"], "y": link["y"], "w": link["w"], "h": link["h"]}, r) for _, r in parts), f"{name}: the link does not cover the screen or a control")
        pg.screenshot(path=str(OUT / f"embed-{w}x{h}.png"))
        pg.close()
        pg, (fr,) = parent(ctx, f"board-{w}", [(f"?embed=1&cart=lua-example&board={BOARD}", w, h)])
        bb = fr.evaluate(BOXES)
        shape[w] = bb
        expect(fr.evaluate("tc.board().id") == BOARD and abs(bb["screen"]["w"] / bb["screen"]["h"] - 400 / 300) < 0.01, f"{name}: ?board= is honored, the window follows the panel's aspect 400x300")
        ref = b
        sbot = lambda x: x["screen"]["y"] + x["screen"]["h"]
        moved = {n: max(abs(bb["buttons"][i][1]["x"] - r["x"]), abs((bb["buttons"][i][1]["y"] - sbot(bb)) - (r["y"] - sbot(ref))), abs(bb["buttons"][i][1]["w"] - r["w"]), abs(bb["buttons"][i][1]["h"] - r["h"]))
                 for i, (n, r) in enumerate(ref["buttons"])}
        moved["dpad"] = max(abs(bb["dpad"]["x"] - ref["dpad"]["x"]), abs((bb["dpad"]["y"] - sbot(bb)) - (ref["dpad"]["y"] - sbot(ref))))
        expect(max(moved.values()) <= 1 and abs(bb["screen"]["w"] - ref["screen"]["w"]) <= 1 and abs(bb["screen"]["y"] - ref["screen"]["y"]) <= 1 and abs(bb["dev"]["w"] - ref["dev"]["w"]) <= 1,
               f"{name}: with another console model the case, the screen width and top and the buttons (from the bottom of the screen) are the same (largest difference {max(moved.values()):.2f} px)")
        expect(abs(sc["w"] - screen_width(b["dev"]["w"], 1)) <= 0.5, f"{name}: the screen is {sc['w']:.2f} CSS px wide, the width the rule gives for the device ({screen_width(b['dev']['w'], 1):.2f})")
        expect(bb["dev"]["y"] + bb["dev"]["h"] <= h + 0.01 and bb["dev"]["x"] + bb["dev"]["w"] <= w + 0.01, f"{name}: that console is inside the frame too")
        pg.close()
    ctx.close()


def check_input(env) -> None:
    expect = env.expect
    ctx = env.ctx.browser.new_context(viewport={"width": 560, "height": 660}, has_touch=True)
    ctx.add_init_script(TRACK_AUDIO)
    pg, (fr,) = parent(ctx, "input", [("?embed=1&cart=lua-example", 520, 620)])
    count = lambda: fr.evaluate("window.__ac.length")
    expect(count() == 0, "embed: no audio context before the first input")
    fr.locator("#screen").click()
    h0 = fr.evaluate(CANVAS_PNG)
    expect(count() == 0, "embed: a click on the screen alone starts no sound")
    expect(fr.evaluate("document.getElementById('note').hidden"), "embed: a mouse click on the screen shows no notice about the buttons")
    tap_key(pg, "z")
    rafs(fr, 15)
    expect(fr.evaluate(CANVAS_PNG) != h0, "embed: the key A, typed after a click, reaches the game in the frame")
    expect(count() == 1 and fr.evaluate("window.__ac[0].state") == "running", f"embed: the first key started the sound ({count()} audio context, {fr.evaluate('window.__ac[0].state') if count() else 'none'})")
    frame_no = lambda: fr.evaluate("tc.dbg(5)")
    fr.locator("[data-btn=MENU]").tap()
    rafs(fr, 15)
    f1 = frame_no()
    rafs(fr, 20)
    expect(frame_no() == f1, "embed: a tap on the drawn MENU button reaches the console (the game is frozen by its menu)")
    pg.close()
    pg, (fr,) = parent(ctx, "input-tap-first", [("?embed=1&cart=lua-example", 520, 620)])
    h0 = fr.evaluate(CANVAS_PNG)
    fr.locator("[data-btn=A]").tap()
    rafs(fr, 15)
    expect(fr.evaluate("window.__ac.length") == 1 and fr.evaluate(CANVAS_PNG) != h0, "embed: a first tap on A starts the round and the sound")
    pg.close()
    ctx.close()


def check_two_embeds(env) -> None:
    expect = env.expect
    ctx = env.ctx.browser.new_context(viewport={"width": 520, "height": 1300})
    pg, frames = parent(ctx, "two", [("?embed=1&cart=lua-example", 500, 600), ("?embed=1&cart=liero", 500, 600)])
    ids = lambda: [f.evaluate("tc.programId()") for f in frames]
    expect(ids() == ["lua-example", "liero"], f"two embeds: each runs its own game {ids()}")
    for f in frames:
        f.evaluate("tc.hibernate()")
    pg.reload()
    frames = [f for f in pg.frames[1:]]
    for f in frames:
        f.wait_for_function("window.tc !== undefined", timeout=8000)
        rafs(f, 10)
    expect(ids() == ["lua-example", "liero"], f"two embeds after a reload: each starts its own game again {ids()}")
    expect(all(not f.evaluate("indexedDB.databases().then(d => d.some(x => x.name.startsWith('tiny-console-hib')))") for f in frames), "two embeds: no hibernation database is opened")
    pg.close()
    ctx.close()


def check_snippet(env) -> None:
    expect = env.expect
    ctx = env.ctx.browser.new_context(viewport={"width": 1280, "height": 900})
    pg = ctx.new_page()
    pg.goto(PAGE + "?cart=ksp")
    pg.wait_for_function("window.tc !== undefined", timeout=8000)
    rafs(pg, 20)
    expect(pg.locator("#embed > summary").is_visible() and pg.inner_text("#embed > summary") == "Embed on a website", "full page: the Embed fold is in the panel")
    pg.click("#embed > summary")
    code = pg.input_value("#embed-code")
    m = re.fullmatch(r'<iframe src="([^"]*\?embed=1&amp;cart=ksp)" width="(\d+)" height="(\d+)"[^>]*></iframe>', code)
    expect(m is not None, f"full page: the code is an <iframe> of this page with embed=1 and the cart of the running game: {code}")
    pg.evaluate("tc.setBoard('%s')" % BOARD)
    rafs(pg, 6)
    expect(f"&amp;board={BOARD}" in pg.input_value("#embed-code"), "full page: the code names the console model when it is not the default one")
    pg.evaluate("tc.setBoard(0)")
    rafs(pg, 6)
    pg.evaluate("TCI18n.set('ru')")
    rafs(pg, 2)
    expect(bool(re.search("[А-Яа-я]", pg.evaluate("document.querySelector('#embed > summary').textContent"))) and bool(re.search("[А-Яа-я]", pg.evaluate("document.getElementById('embed-copy').textContent"))), "full page: the Embed fold is in Russian when the page is")
    pg.evaluate("TCI18n.set('en')")
    if m:
        w, h = int(m[2]), int(m[3])
        fp, (fr,) = parent(ctx, "snippet", [(m[1].replace("&amp;", "&")[len(PAGE):], w, h)])
        rafs(fr, 20)
        b = fr.evaluate(BOXES)
        expect(fr.evaluate("tc.programId()") != "launcher" and b["dev"]["y"] + b["dev"]["h"] <= h and b["dev"]["x"] + b["dev"]["w"] <= w,
               f"the pasted code works: the game of the snippet runs in a {w}x{h} frame and the console fits it")
        fp.close()
    pg.evaluate("tc.load('lua', new TextEncoder().encode('function _update() end function _draw() end'), 'mine-here')")
    rafs(pg, 6)
    expect("cart=" not in pg.input_value("#embed-code"), "full page: a game that only this browser holds is not named in the code")
    pg.close()
    ctx.close()


def check_embed(env) -> None:
    check_open_cart(env)
    check_sizes(env)
    check_input(env)
    check_two_embeds(env)
    check_snippet(env)


if __name__ == "__main__":
    lib.standalone(check_embed, (1280, 800), 1)
