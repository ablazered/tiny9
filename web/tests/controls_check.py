from lib import OUT
from device_check import screen_width
from lib import rafs  # noqa: E402
LOAD = "([kind, src, id]) => tc.load(kind, new TextEncoder().encode(src), id)"
PROBE = "function _draw() cls(0) for i = 0, 9 do if btn(i) then rectfill(i * 10, 0, i * 10 + 8, 8, 7) end end end"
ONLY = "function _update() if btn(%d) then end end function _draw() cls(0) end"
SEEN = """() => { const d = document.getElementById('screen').getContext('2d'); const r = [];
  for (let i = 0; i < 10; i++) r.push(d.getImageData(i * 10 + 4, 4, 1, 1).data[0] < 100 ? 1 : 0); return r.join(''); }"""
ON = "sel => [...document.querySelectorAll(sel)].filter(e => e.classList.contains('on')).map(e => e.dataset.lit || e.dataset.btn).sort().join(',')"
RECT = "sel => { const r = document.querySelector(sel).getBoundingClientRect(); return { x: r.x, y: r.y, w: r.width, h: r.height }; }"
OPACITY = "sel => +getComputedStyle(document.querySelector(sel)).opacity"
GAMEPAD = """([buttons, axes]) => { const b = Array.from({ length: 17 }, (_, i) => ({ pressed: buttons.includes(i), value: buttons.includes(i) ? 1 : 0 }));
  window.__pad = [{ connected: true, mapping: 'standard', id: 'Stub Pad (standard)', buttons: b, axes }]; }"""
STUB = "window.__pad = []; navigator.getGamepads = () => window.__pad;"


def frames_stop(page) -> bool:
    n1 = page.evaluate("tc.dbg(5)")
    rafs(page, 18)
    return page.evaluate("tc.dbg(5)") == n1


def check_phone(env, expect) -> None:
    page = env.page(env.page_url + "?cart=lua-example", "controls phone")
    page.evaluate(STUB)
    expect(all(page.evaluate(OPACITY, f"[data-btn={n}]") == 1 for n in "XYAB") and not page.evaluate("[...document.querySelectorAll('#face button')].some(e => e.inert)"), "controls: A, B, X and Y are always shown, whatever the program reads")
    page.screenshot(path=str(OUT / "web-controls-phone-2btn.png"))
    expect(page.evaluate("[...document.querySelectorAll('#device .k')].every(k => getComputedStyle(k).display === 'none')"), "controls: no key names on a phone")
    sels = ["[data-btn=X]", "[data-btn=Y]", "[data-btn=A]", "[data-btn=B]", "#dpad", "#menu-btn", "[data-btn=START]", "[data-btn=SELECT]", "#screen"]
    before = [page.evaluate(RECT, s) for s in sels]
    page.evaluate(LOAD, ["lua", "function _update() btn(6) btnp(7) end function _draw() cls(0) end", "chk-xy"])
    rafs(page, 18)
    page.screenshot(path=str(OUT / "web-controls-phone-xy.png"))
    after = [page.evaluate(RECT, s) for s in sels]
    expect(before == after, f"controls: a program that reads X and Y moves nothing {[s for s, a, b in zip(sels, before, after) if a != b]}")

    note = "[document.getElementById('note').hidden ? '' : document.getElementById('note').textContent, document.getElementById('device').classList.contains('point')]"
    expect(page.evaluate(note) == ["", False], "controls: no notice before a tap on the screen")
    page.tap("#screen")
    said, marked = page.evaluate(note)
    expect(said == page.evaluate("TCI18n.t('note.buttons')") and marked, f"controls: a tap on the screen names the buttons and marks them ({said!r}, marked {marked})")
    page.wait_for_function("document.getElementById('device').getAnimations({ subtree: true }).some(a => a.animationName === 'point' && a.currentTime > 200)")
    page.screenshot(path=str(OUT / "web-controls-phone-tap.png"))
    page.wait_for_function("!document.getElementById('device').classList.contains('point')", timeout=5000)

    small = page.evaluate("""() => [...document.querySelectorAll('[data-btn], #dpad')].filter(e => !e.inert).map(e => { const r = e.getBoundingClientRect();
        return [e.dataset.btn || e.dataset.lit || e.id, Math.round(r.width), Math.round(r.height), e.id === 'dpad' ? 110 : 44]; }).filter(([, w, h, min]) => w < min || h < min)""")
    expect(not small, f"controls: every target is at least 44 x 44 CSS px, the d-pad 110 x 110 {small}")
    inside = page.evaluate("""() => [...document.querySelectorAll('[data-btn], #dpad, #screen')].every(e => { const r = e.getBoundingClientRect();
        return r.left >= 0 && r.top >= 0 && r.right <= innerWidth && r.bottom <= innerHeight; })""")
    expect(inside, "controls: pad, buttons and screen are inside the 390 x 844 viewport")

    page.evaluate(LOAD, ["lua", PROBE, "chk-probe"])
    rafs(page, 18)
    lit = lambda: page.evaluate(ON, "#dpad [data-lit]")
    expect(lit() == "", "controls: nothing is lit when nothing is pressed")
    page.keyboard.down("ArrowRight")
    rafs(page, 9)
    expect(lit() == "RIGHT", f"controls: keyboard RIGHT lights only the right arm ({lit()})")
    page.screenshot(path=str(OUT / "web-controls-phone-right.png"))
    page.keyboard.down("ArrowUp")
    rafs(page, 9)
    expect(lit() == "RIGHT,UP", f"controls: keyboard UP+RIGHT lights two arms ({lit()})")
    page.screenshot(path=str(OUT / "web-controls-phone-upright.png"))
    page.keyboard.up("ArrowRight")
    page.keyboard.up("ArrowUp")
    rafs(page, 9)
    expect(lit() == "", "controls: released arms go dark")
    box = page.evaluate(RECT, "#dpad")
    cx, cy, half = box["x"] + box["w"] / 2, box["y"] + box["h"] / 2, box["w"] / 2
    for name, (fx, fy), want in (("left", (-.8, 0), "LEFT"), ("down", (0, .8), "DOWN"), ("up-left", (-.6, -.6), "LEFT,UP"), ("down-right", (.6, .6), "DOWN,RIGHT")):
        page.mouse.move(cx + fx * half, cy + fy * half)
        page.mouse.down()
        rafs(page, 9)
        expect(lit() == want and page.evaluate(SEEN)[:4] == {"LEFT": "1000", "DOWN": "0001", "LEFT,UP": "1010", "DOWN,RIGHT": "0101"}[want],
               f"controls: touch {name}: arms {lit()}, the program sees {page.evaluate(SEEN)[:4]}")
        page.mouse.up()
    page.mouse.move(cx + .8 * half, cy)
    page.mouse.down()
    page.mouse.move(cx, cy - .8 * half, steps=6)
    rafs(page, 9)
    expect(lit() == "UP", f"controls: sliding the finger moves the light to the up arm ({lit()})")
    page.mouse.up()
    round_ok = page.evaluate("""() => { const d = document.getElementById('dpad'), r = d.getBoundingClientRect(), cs = getComputedStyle(d);
        const hit = (fx, fy) => document.elementFromPoint(r.x + r.width / 2 + fx * r.width / 2, r.y + r.height / 2 + fy * r.height / 2);
        return cs.borderTopLeftRadius !== '0px' && hit(0.9, 0).closest('#dpad') !== null && hit(0.78, 0.78).closest('#dpad') === null && Math.abs(r.width - r.height) < 0.01; }""")
    expect(round_ok, "controls: the d-pad touch area is a disk (a point on its rim hits it, a corner of its box does not)")
    box = page.evaluate(RECT, "#dpad")
    cx, cy, half = box["x"] + box["w"] / 2, box["y"] + box["h"] / 2, box["w"] / 2
    page.mouse.move(cx + .12 * half, cy - .05 * half)
    page.mouse.down()
    rafs(page, 9)
    expect(lit() == "" and page.evaluate(SEEN)[:4] == "0000", f"controls: the center of the disk presses nothing ({lit()})")
    page.mouse.move(cx + .45 * half * .7071, cy - .45 * half * .7071)
    rafs(page, 9)
    expect(lit() == "RIGHT,UP" and page.evaluate(SEEN)[:4] == "0110", f"controls: touch at the up-right diagonal: arms {lit()}, the program sees {page.evaluate(SEEN)[:4]}")
    page.screenshot(path=str(OUT / "web-controls-phone-diag-touch.png"))
    page.mouse.move(cx + .85 * half * .7071, cy - .85 * half * .7071)
    rafs(page, 6)
    expect(lit() == "RIGHT,UP", f"controls: the diagonal holds near the rim ({lit()})")
    page.mouse.move(cx + .3 * half, cy - .8 * half, steps=3)
    rafs(page, 6)
    expect(lit() == "UP", f"controls: a finger 20 degrees right of up is UP only ({lit()})")
    page.mouse.move(cx + .8 * half, cy - .1 * half, steps=6)
    rafs(page, 6)
    expect(lit() == "RIGHT" and page.evaluate(SEEN)[:4] == "0100", f"controls: dragging from up to right passes the diagonal and ends on RIGHT ({lit()})")
    page.mouse.move(cx, cy)
    rafs(page, 6)
    expect(lit() == "", f"controls: dragging back to the center releases everything ({lit()})")
    page.mouse.up()
    cdp = page.context.new_cdp_session(page)
    a = page.evaluate(RECT, "[data-btn=A]")
    fingers = [{"x": cx + .6 * half * .7071, "y": cy - .6 * half * .7071, "id": 1}, {"x": a["x"] + a["w"] / 2, "y": a["y"] + a["h"] / 2, "id": 2}]
    cdp.send("Input.dispatchTouchEvent", {"type": "touchStart", "touchPoints": fingers})
    rafs(page, 9)
    expect(lit() == "RIGHT,UP" and page.evaluate(ON, "[data-btn]") == "A" and page.evaluate(SEEN)[:6] == "011010",
           f"controls: two fingers: the disk gives UP+RIGHT while A is held ({lit()}, {page.evaluate(ON, '[data-btn]')}, {page.evaluate(SEEN)[:6]})")
    page.screenshot(path=str(OUT / "web-controls-phone-multitouch.png"))
    cdp.send("Input.dispatchTouchEvent", {"type": "touchEnd", "touchPoints": [fingers[0]]})
    rafs(page, 9)
    expect(lit() == "" and page.evaluate(ON, "[data-btn]") == "A", f"controls: lifting the disk finger leaves A held ({lit()}, {page.evaluate(ON, '[data-btn]')})")
    cdp.send("Input.dispatchTouchEvent", {"type": "touchEnd", "touchPoints": [fingers[1]]})
    rafs(page, 6)
    page.evaluate(GAMEPAD, [[15], [0, 0]])
    rafs(page, 12)
    expect(lit() == "RIGHT" and page.evaluate(SEEN)[:4] == "0100", f"controls: gamepad d-pad right lights the right arm ({lit()})")
    page.evaluate(GAMEPAD, [[], [-0.9, -0.9]])
    rafs(page, 12)
    expect(lit() == "LEFT,UP" and page.evaluate(SEEN)[:4] == "1010", f"controls: the left stick past the dead zone lights two arms ({lit()})")
    page.evaluate(GAMEPAD, [[], [0.3, -0.4]])
    rafs(page, 12)
    expect(lit() == "", f"controls: the left stick inside the dead zone does nothing ({lit()})")
    page.evaluate(GAMEPAD, [[], [0, 0]])

    for keys, want, name in ((["z"], "0000100000", "Z = A (4)"), (["c"], "0000100000", "C = A"), (["n"], "0000100000", "N = A"),
                             (["x"], "0000010000", "X = B (5)"), (["v"], "0000010000", "V = B"), (["m"], "0000010000", "M = B"),
                             (["a"], "0000001000", "A = X (6)"), (["s"], "0000000100", "S = Y (7)"),
                             (["Enter"], "0000000010", "Enter = START (8)"), (["Shift"], "0000000001", "Shift = SELECT (9)"),
                             (["ArrowLeft", "ArrowDown"], "1001000000", "arrows = 0..3")):
        for k in keys:
            page.keyboard.down(k)
        rafs(page, 8)
        expect(page.evaluate(SEEN) == want, f"controls: {name}: the program sees {page.evaluate(SEEN)}")
        for k in keys:
            page.keyboard.up(k)
        rafs(page, 4)
    for btn, want, name in ((0, "0000010000", "pad 0 (bottom) = B"), (1, "0000100000", "pad 1 (right) = A"), (2, "0000000100", "pad 2 (left) = Y"),
                            (3, "0000001000", "pad 3 (top) = X"), (8, "0000000001", "pad 8 Back = SELECT"), (9, "0000000010", "pad 9 Start = START")):
        page.evaluate(GAMEPAD, [[btn], [0, 0]])
        rafs(page, 8)
        expect(page.evaluate(SEEN) == want, f"controls: {name}: the program sees {page.evaluate(SEEN)}")
    page.evaluate(GAMEPAD, [[0, 1, 2, 3, 8, 9, 12, 13, 14, 15], [0, 0]])
    rafs(page, 9)
    expect(page.evaluate(SEEN) == "1111111111", f"controls: all ten buttons together: {page.evaluate(SEEN)}")
    expect(page.evaluate(ON, "[data-btn]") == "A,B,SELECT,START,X,Y", f"controls: pad buttons are lit by the gamepad ({page.evaluate(ON, '[data-btn]')})")
    page.evaluate(GAMEPAD, [[], [0, 0]])
    rafs(page, 9)
    for how, act in (("Esc", lambda: page.keyboard.press("Escape")), ("the ≡ button", lambda: page.click("#menu-btn")),
                     ("pad Guide", lambda: (page.evaluate(GAMEPAD, [[16], [0, 0]]), rafs(page, 6), page.evaluate(GAMEPAD, [[], [0, 0]])))):
        act()
        rafs(page, 12)
        expect(frames_stop(page) and page.evaluate(SEEN) == "0000000000", f"controls: {how} opens the system menu, the game sees nothing")
        act()
        rafs(page, 18)
        expect(not frames_stop(page), f"controls: {how} again closes it")
    page.close()

    land = env.ctx.browser.new_context(viewport={"width": 844, "height": 390}, device_scale_factor=2, is_mobile=True, has_touch=True)
    lp = land.new_page()
    lp.goto(env.page_url + "?cart=lua-example")
    lp.wait_for_function("window.tc !== undefined", timeout=8000)
    rafs(lp, 24)
    inside = lp.evaluate("""() => [...document.querySelectorAll('[data-btn], #dpad, #screen')].every(e => { const r = e.getBoundingClientRect();
        return r.left >= 0 && r.top >= 0 && r.right <= innerWidth && r.bottom <= innerHeight; })""")
    expect(inside, "controls: landscape 844 x 390: pad, buttons and screen are inside the viewport")
    lp.screenshot(path=str(OUT / "web-controls-phone-landscape.png"))
    land.close()


PROBE_HELD = """() => { window.__lost = 0; window.__watch = true; const f = () => { if (!document.querySelector('[data-btn=A]').classList.contains('on')) window.__lost++; if (window.__watch) requestAnimationFrame(f); }; requestAnimationFrame(f); }"""


def check_fingers(env, expect) -> None:
    for name, w, h, dpr in (("iPhone 390x664", 390, 664, 3), ("Android 360x640", 360, 640, 3), ("Pixel 448x860", 448, 860, 3), ("Android sideways 892x412", 892, 412, 2.6)):
        ctx = env.ctx.browser.new_context(viewport={"width": w, "height": h}, device_scale_factor=dpr, is_mobile=True, has_touch=True)
        page = ctx.new_page()
        page.on("pageerror", lambda e: env.errors.append(f"fingers {name}: {e}"))
        page.goto(env.page_url + "?cart=lua-example")
        page.wait_for_function("window.tc !== undefined", timeout=8000)
        page.evaluate(LOAD, ["lua", PROBE, "chk-probe"])
        rafs(page, 18)
        cdp = ctx.new_cdp_session(page)
        send = lambda kind, *pts: (cdp.send("Input.dispatchTouchEvent", {"type": kind, "touchPoints": [{"x": x, "y": y, "id": i} for i, x, y in pts]}), rafs(page, 6))
        on = lambda: page.evaluate(ON, "#device [data-btn], #dpad [data-lit]")
        mid = lambda sel: (lambda r: (r["x"] + r["w"] / 2, r["y"] + r["h"] / 2))(page.evaluate(RECT, sel))
        a, x, pad, unit = mid("[data-btn=A]"), mid("[data-btn=X]"), mid("#dpad"), page.evaluate(RECT, "[data-btn=A]")["w"] / 50
        to = lambda k: (1, a[0] + (x[0] - a[0]) * k, a[1] + (x[1] - a[1]) * k)
        send("touchStart", (1, *a))
        expect(on() == "A" and page.evaluate(SEEN) == "0000100000", f"fingers {name}: A is held ({on()}, the program sees {page.evaluate(SEEN)})")
        page.evaluate(PROBE_HELD)
        page.wait_for_timeout(30000 if name.startswith("Pixel") else 1500)
        expect(page.evaluate("window.__lost") == 0, f"fingers {name}: A stays held without a move ({page.evaluate('window.__lost')} frames lost)")
        send("touchStart", (1, *a), (2, pad[0] + 50 * unit, pad[1]))
        expect(on() == "A,RIGHT", f"fingers {name}: a second finger on the pad ({on()})")
        send("touchMove", (1, *a), (2, pad[0] + 50 * unit, pad[1] - 24 * unit))
        expect(on() == "A,RIGHT", f"fingers {name}: a direction holds a little past the edge of its sector ({on()})")
        send("touchMove", (1, *a), (2, pad[0] + 40 * unit, pad[1] - 40 * unit))
        expect(on() == "A,RIGHT,UP", f"fingers {name}: and changes at the diagonal ({on()})")
        page.evaluate("dispatchEvent(new Event('blur'))")
        rafs(page, 6)
        expect(on() == "A,RIGHT,UP", f"fingers {name}: the page loses the focus, the fingers stay ({on()})")
        page.evaluate("window.__watch = false")
        lost = page.evaluate("window.__lost")
        expect(lost == 0, f"fingers {name}: A was never let go while the other finger moved ({lost} frames)")
        send("touchMove", (1, *a), (2, *pad))
        path = []
        for k in (0.3, 0.5, 0.65, 1, 0.65, 0.5, 0.35, 0):
            send("touchMove", to(k), (2, *pad))
            path.append(on())
        expect(path == ["A", "A,X", "A,X", "X", "X", "A,X", "A,X", "A"], f"fingers {name}: the thumb rolls from A to X and back: both between them, no gap ({path})")
        send("touchMove", (1, a[0], a[1] + 70 * unit), (2, *pad))
        expect("A" in on().split(","), f"fingers {name}: a thumb that drifts off A into the empty case keeps it ({on()})")
        send("touchCancel")
        expect(on() == "", f"fingers {name}: canceled touches let everything go ({on()})")
        send("touchStart", (3, *to(0.5)[1:]))
        expect(on() == "A,X", f"fingers {name}: a finger that comes down between A and X presses both ({on()})")
        send("touchEnd")
        send("touchStart", (4, a[0] + 20 * unit, a[1] + 26 * unit))
        expect(on() == "A", f"fingers {name}: a finger beside the cap of A presses it ({on()})")
        send("touchEnd")
        expect(on() == "" and page.evaluate(SEEN) == "0000000000", f"fingers {name}: all lifted ({on()}, the program sees {page.evaluate(SEEN)})")
        edge = page.evaluate("""() => { const r = s => document.querySelector(s).getBoundingClientRect(), cap = r('[data-btn=A]'), u = cap.width / 50; return [innerWidth - cap.right + 2 * u, r('[data-lit=LEFT]').left]; }""")
        want = {360: 34, 390: 37}.get(w, 39)
        expect(min(edge) >= want, f"fingers {name}: the caps of A and LEFT are {edge[0]:.0f} and {edge[1]:.0f} px from the edges (want {want})")
        full = page.evaluate("[document.getElementById('full').hidden, document.getElementById('full').textContent]")
        expect(full == [False, page.evaluate("TCI18n.t('full.on')")], f"fingers {name}: the full screen button is offered {full}")
        page.screenshot(path=str(OUT / f"web-fingers-{w}.png"))
        row = page.evaluate(RECT, "#view")
        expect(row["y"] >= 0 and row["y"] + row["h"] <= h, f"fingers {name}: the row with the full screen button is in the window (bottom {row['y'] + row['h']:.1f} of {h})")
        was = page.evaluate(RECT, "#screen")
        page.evaluate("document.getElementById('full').click()") if page.evaluate("navigator.userActivation.isActive") else page.tap("#full")
        page.wait_for_function("document.body.classList.contains('full')", timeout=5000)
        rafs(page, 12)
        now = page.evaluate(RECT, "#screen")
        out = page.evaluate("""() => [...document.querySelectorAll('[data-btn], #dpad, #screen, #unfull')].filter(e => { const r = e.getBoundingClientRect(); return !r.width || r.left < 0 || r.top < 0 || r.right > innerWidth || r.bottom > innerHeight; }).map(e => e.id || e.dataset.btn)""")
        hit = page.evaluate("""() => { const all = [...document.querySelectorAll('[data-btn], #dpad, #win, #unfull')]; return all.filter(e => { const r = e.getBoundingClientRect(), t = document.elementFromPoint(r.x + r.width / 2, r.y + r.height / 2); return !e.contains(t); }).map(e => e.id || e.dataset.btn); }""")
        edge = page.evaluate("""() => { const r = s => document.querySelector(s).getBoundingClientRect(), cap = r('[data-btn=A]'), u = cap.width / 50; return [innerWidth - cap.right + 2 * u, r('[data-lit=LEFT]').left]; }""")
        expect(not out and not hit and min(edge) >= want, f"fingers {name}: full screen: all in the window {out}, nothing covered {hit}, the caps {edge[0]:.0f} and {edge[1]:.0f} px from the edges")
        expect(now["w"] >= was["w"] - 1, f"fingers {name}: full screen: the picture is {now['w']:.0f} px wide, {was['w']:.0f} before")
        page.screenshot(path=str(OUT / f"web-full-{w}.png"))
        send("touchStart", (5, *mid("[data-btn=A]")))
        expect(on() == "A", f"fingers {name}: full screen: A works ({on()})")
        send("touchEnd")
        page.tap("#unfull")
        page.wait_for_function("!document.body.classList.contains('full')", timeout=5000)
        rafs(page, 12)
        expect(page.evaluate(RECT, "#screen") == was, f"fingers {name}: the way out brings the page back")
        ctx.close()


def check_desktop(env, expect) -> None:
    ctx = env.ctx.browser.new_context(viewport={"width": 1440, "height": 900}, device_scale_factor=1)
    page = ctx.new_page()
    page.on("pageerror", lambda e: env.errors.append(f"controls desktop: {e}"))
    page.goto(env.page_url + "?cart=lua-example")
    page.wait_for_function("window.tc !== undefined", timeout=8000)
    rafs(page, 24)
    page.evaluate(STUB)
    visible = lambda sel: page.evaluate("sel => { const e = document.querySelector(sel); return !!e && e.getClientRects().length > 0 && getComputedStyle(e).display !== 'none'; }", sel)
    expect(page.evaluate("document.body.classList.contains('keys') && document.getElementById('app').classList.contains('side')"), "desktop: 1440 x 900 with a mouse: keyboard layout, the menu column beside the device")
    expect(visible("#dpad") and visible("#face") and visible("#menu-btn") and visible("[data-btn=SELECT]"), "desktop: the drawn device has the d-pad, the face buttons, MENU, SELECT and START")
    hints = page.evaluate("""() => Object.fromEntries([...document.querySelectorAll('#device .k')].map(e => [(e.closest('[data-btn], #dpad').dataset.btn || 'DPAD'), e.textContent]))""")
    want = {"DPAD": hints.get("DPAD"), "A": "Z", "B": "X", "X": "A", "Y": "S", "START": "Enter", "SELECT": "Shift", "MENU": "Esc"}
    expect(hints == want and hints["DPAD"], f"desktop: the key names are next to the buttons on the case {hints}")
    outside = page.evaluate("""() => [...document.querySelectorAll('#device [data-btn] .k')].filter(k => { const b = k.closest('[data-btn]').getBoundingClientRect(), r = k.getBoundingClientRect(), cx = r.x + r.width / 2, cy = r.y + r.height / 2;
        return getComputedStyle(k).display === 'none' || (cx > b.x && cx < b.x + b.width && cy > b.y && cy < b.y + b.height); }).map(k => k.closest('[data-btn]').dataset.btn)""")
    expect(not outside, f"desktop: every key name is shown beside its cap, not on it ({outside})")
    c, dev = page.evaluate(RECT, "#screen"), page.evaluate(RECT, "#device")
    want = screen_width(dev["w"], 1)
    expect(abs(c["w"] - want) <= 0.5 and abs(c["h"] - c["w"] * 240 / 400) <= 1, f"desktop: the canvas is {c['w']:.1f} x {c['h']:.1f} (want {want:.1f} wide, height = width x 240/400)")
    expect(dev["x"] >= 0 and dev["y"] >= 0 and dev["x"] + dev["w"] <= 1440 - 360 and dev["y"] + dev["h"] <= 900, f"desktop: the whole device is in the window, left of the 360 px menu column ({dev})")
    panel = page.evaluate(RECT, "#panel")
    expect(panel["x"] >= dev["x"] + dev["w"] and panel["x"] + panel["w"] <= 1440, "desktop: the menu column is right of the device")
    expect(abs(dev["x"] - (1440 - panel["x"] - panel["w"])) <= 1 and panel["x"] - dev["x"] - dev["w"] <= 48.5, f"desktop: the console and the panel are centered together (device {dev}, panel {panel})")
    expect(page.evaluate("getComputedStyle(document.getElementById('screen')).imageRendering") in ("pixelated", "crisp-edges"), "desktop: the canvas is scaled without smoothing")
    page.screenshot(path=str(OUT / "web-controls-desktop.png"))
    lit = lambda: page.evaluate(ON, "#device [data-lit], #device [data-btn]")
    page.keyboard.down("z")
    page.keyboard.down("ArrowRight")
    rafs(page, 9)
    expect(lit() == "A,RIGHT", f"desktop: pressed keys light up on the device ({lit()})")
    bg = lambda s: page.evaluate("s => { const e = document.querySelector(s); return getComputedStyle(e, e.classList.contains('pill') ? '::before' : '::after').backgroundColor; }", s)
    expect(bg("[data-btn=A]") != bg("[data-btn=B]"), "desktop: a pressed button looks different")
    page.screenshot(path=str(OUT / "web-controls-desktop-keys.png"))
    page.keyboard.up("z")
    page.keyboard.up("ArrowRight")
    page.keyboard.down("Escape")
    rafs(page, 9)
    expect(lit() == "MENU", f"desktop: Esc lights the MENU button ({lit()})")
    page.keyboard.up("Escape")
    page.keyboard.press("Escape")
    rafs(page, 9)
    expect(all(page.evaluate(OPACITY, f"[data-btn={n}]") == 1 for n in "XYAB"), "desktop: A, B, X and Y are all shown")
    page.screenshot(path=str(OUT / "web-controls-desktop-xy.png"))
    page.evaluate(STUB)
    page.evaluate(GAMEPAD, [[1], [0, 0]])
    rafs(page, 12)
    expect("A" in page.evaluate(ON, "#device [data-btn]").split(",") and "Stub Pad" in page.evaluate("document.getElementById('pad-status').textContent"),
           "desktop: a gamepad lights the device and is named")
    page.evaluate("window.__pad = [{ connected: true, mapping: '', id: 'Odd Pad', buttons: [], axes: [] }]")
    rafs(page, 12)
    expect("Odd Pad" in page.evaluate("document.getElementById('pad-status').textContent"), "desktop: a pad without the standard mapping is reported")
    page.evaluate("window.__pad = []")
    page.keyboard.press("Backspace")
    rafs(page, 9)
    page.keyboard.down("Backspace")
    rafs(page, 9)
    expect(lit() == "MENU", f"desktop: Backspace lights the MENU button ({lit()})")
    page.keyboard.up("Backspace")
    page.click("#full")
    page.wait_for_function("document.body.classList.contains('full')", timeout=5000)
    rafs(page, 12)
    f = page.evaluate(RECT, "#screen")
    expect(not visible("#dpad") and (abs(f["w"] - 1440) <= 1 or abs(f["h"] - 900) <= 1), f"desktop: full screen shows only the picture, as large as the window ({f})")
    page.click("#unfull")
    page.wait_for_function("!document.body.classList.contains('full')", timeout=5000)
    page.fill("#game-code", "-- draft")
    page.reload()
    page.wait_for_function("window.tc !== undefined", timeout=8000)
    expect(page.input_value("#game-code") == "-- draft", "desktop: the code in the box is kept over a reload")
    page.set_viewport_size({"width": 1000, "height": 500})
    rafs(page, 12)
    c2, dev2 = page.evaluate(RECT, "#screen"), page.evaluate(RECT, "#device")
    expect(abs(c2["w"] - screen_width(dev2["w"], 1)) <= 0.5 and c2["w"] < c["w"], f"desktop: a smaller window gets a smaller screen by the same rule ({c2['w']:.1f} px)")
    ctx.close()


def check_controls(env) -> None:
    expect = env.expect
    check_phone(env, expect)
    check_fingers(env, expect)
    check_desktop(env, expect)


if __name__ == "__main__":
    import lib
    from playwright.sync_api import sync_playwright
    from paste_check import Env
    errors: list[str] = []
    with sync_playwright() as p:
        browser = p.chromium.launch()
        ctx = browser.new_context(viewport={"width": 390, "height": 844}, device_scale_factor=3, is_mobile=True, has_touch=True)
        check_controls(Env(ctx, lib.PAGE, lib.expect, lib.tap_key, errors))
        lib.expect(not errors, f"no page errors {errors}")
        browser.close()
    lib.finish()
