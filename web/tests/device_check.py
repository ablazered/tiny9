import json
import math

from lib import OUT, ROOT
from lib import rafs  # noqa: E402
CASES = [("phone-390x844", 390, 844, 3, True), ("phone-landscape-844x390", 844, 390, 3, True), ("phone-430x932", 430, 932, 3, True),
         ("desktop-1280x800", 1280, 800, 1, False), ("desktop-1440x900", 1440, 900, 1, False), ("desktop-2560x1440", 2560, 1440, 1, False)]
DEVICE_U, SCREEN_U, U_MAX = 432, 400, 1.8                # Device width and screen width in layout units, and maximum scale. Same values as STACK_W, FIT_W and S_MAX in device.js.
BOXES = """() => { const box = s => { const r = document.querySelector(s).getBoundingClientRect(); return { x: r.x, y: r.y, w: r.width, h: r.height }; };
  const named = [...document.querySelectorAll('#device [data-btn]')].filter(e => !e.inert).map(e => [e.dataset.btn, box(`[data-btn=${e.dataset.btn}]`)]);
  return { dev: box('#device'), case: box('#case'), screen: box('#screen'), dpad: box('#dpad'), buttons: named, layout: document.getElementById('device').className, tilt: Object.fromEntries(['SELECT', 'START'].map(n => [n, getComputedStyle(document.querySelector(`[data-btn=${n}]`)).transform])), dpr: devicePixelRatio, scrollW: document.documentElement.scrollWidth, w: innerWidth, h: innerHeight }; }"""
LOAD = "() => tc.load('lua', new TextEncoder().encode('function _update() btn(6) btn(7) end function _draw() cls(0) print(\"RIGHT + A\", 150, 110, 7) end'), 'chk-pressed')"


def screen_width(dev_w, dpr) -> float:
    u = dev_w / DEVICE_U
    kx = math.floor(u * dpr + 1e-6)
    return SCREEN_U * kx / dpr if kx >= 1 and kx / dpr >= 0.9 * u else SCREEN_U * u


def sideways_width(w, h, pw, ph) -> float:
    """The least width of the screen on a phone on its side: the controls are beside it, so it takes at least half of the window or 65 % of its height."""
    return min(0.5 * w, 0.65 * h * pw / ph)


def overlap(a, b) -> bool:
    return a["x"] < b["x"] + b["w"] - 0.5 and b["x"] < a["x"] + a["w"] - 0.5 and a["y"] < b["y"] + b["h"] - 0.5 and b["y"] < a["y"] + a["h"] - 0.5


def check_layout(expect, name, b) -> None:
    bt = dict(b["buttons"])
    cx = lambda r: r["x"] + r["w"] / 2
    cy = lambda r: r["y"] + r["h"] / 2
    sc, dev, dp = b["screen"], b["dev"], b["dpad"]
    tol = 3
    expect(all(n in bt for n in ("X", "Y", "A", "B", "MENU", "SELECT", "START")), f"device {name}: X, Y, A, B, MENU, SELECT and START are all there ({sorted(bt)})")
    X, Y, A, B, M, S, T = (bt[n] for n in ("X", "Y", "A", "B", "MENU", "SELECT", "START"))
    expect(abs(cx(X) - cx(B)) < tol and abs(cy(Y) - cy(A)) < tol and cy(X) < cy(Y) < cy(B) and cx(Y) < cx(X) < cx(A),
           f"device {name}: A B X Y are a diamond: X top, Y left, A right, B bottom (X {cx(X):.0f},{cy(X):.0f} Y {cx(Y):.0f},{cy(Y):.0f} A {cx(A):.0f},{cy(A):.0f} B {cx(B):.0f},{cy(B):.0f})")
    expect(cx(dp) < cx(Y) and abs(cy(dp) - cy(Y)) < 8, f"device {name}: the D-pad is left of the diamond, at its height")
    expect(abs(cx(M) - (dev["x"] + dev["w"] / 2)) < tol and dp["x"] + dp["w"] <= M["x"] and M["x"] + M["w"] <= Y["x"], f"device {name}: MENU is on the center line, between the D-pad and the diamond")
    tilted = all(abs(v - c) < 0.02 for t in b["tilt"].values() for v, c in zip(map(float, t[7:-1].split(", ")[:4]), (0.7071, -0.7071, 0.7071, 0.7071)))
    expect(tilted, f"device {name}: SELECT and START are tilted 45 degrees, the right end higher {b['tilt']}")
    expect(cx(S) < cx(T) and cx(S) < cx(M) and abs(cy(S) - cy(T)) < tol, f"device {name}: SELECT left of START, side by side")
    expect("stack" in b["layout"], f"device {name}: the drawn case ({b['layout']})")
    if "wide" in b["layout"]:
        expect(abs(cy(S) - cy(M)) < tol and M["y"] >= sc["y"] + sc["h"], f"device {name}: SELECT, MENU and START are in one row under the screen")
        expect(dp["x"] + dp["w"] <= sc["x"] and Y["x"] >= sc["x"] + sc["w"], f"device {name}: the D-pad is left of the screen, the diamond right of it")
    else:
        expect(cy(S) > M["y"] + M["h"] - 2 and cy(M) < cy(S) and S["y"] > sc["y"] + sc["h"], f"device {name}: the pills are under MENU, MENU and the buttons under the screen")
    inside = all(P["x"] >= dev["x"] and P["x"] + P["w"] <= dev["x"] + dev["w"] and P["y"] + P["h"] <= dev["y"] + dev["h"] for P in (S, T))
    expect(inside, f"device {name}: SELECT and START are inside the case ({S}, {T}, case {dev})")
    r = dp["w"] / 2
    far = lambda P: math.hypot(max(P["x"] - cx(dp), 0, cx(dp) - P["x"] - P["w"]), max(P["y"] - cy(dp), 0, cy(dp) - P["y"] - P["h"]))
    expect(far(S) >= r and far(T) >= r, f"device {name}: SELECT and START clear of the D-pad (distance {far(S):.0f}, {far(T):.0f} from its center, radius {r:.0f})")


def check_case(env, name, w, h, dpr, touch) -> None:
    expect = env.expect
    ctx = env.ctx.browser.new_context(viewport={"width": w, "height": h}, device_scale_factor=dpr, is_mobile=touch, has_touch=touch)
    page = ctx.new_page()
    page.on("pageerror", lambda e: env.errors.append(f"device {name}: {e}"))
    page.goto(env.page_url + "?cart=lua-example")
    page.wait_for_function("window.tc !== undefined", timeout=8000)
    rafs(page, 30)
    b = page.evaluate(BOXES)
    sc, dev = b["screen"], b["dev"]
    wide = "wide" in b["layout"]
    expect(wide == (touch and w > h), f"device {name}: the controls are beside the screen only on a phone on its side ({b['layout']})")
    want = sideways_width(w, h, 400, 240) if wide else screen_width(dev["w"], dpr)
    expect((sc["w"] >= want if wide else abs(sc["w"] - want) <= 0.5) and abs(sc["h"] - sc["w"] * 240 / 400) <= 1,
           f"device {name}: the screen is {sc['w']:.2f} x {sc['h']:.2f} CSS px (want {want:.2f} wide for u = {dev['w'] / DEVICE_U:.3f}, height = width x 240/400)")
    expect(dev["x"] >= -0.01 and dev["x"] + dev["w"] <= w + 0.01 and dev["y"] >= -0.01 and dev["y"] + dev["h"] <= h + 0.01 and b["scrollW"] <= w,
           f"device {name}: the device is in the window ({dev['x']:.0f}, {dev['y']:.0f}, {dev['w']:.0f} x {dev['h']:.0f} in {w} x {h}; page width {b['scrollW']})")
    if touch and h > w:
        small = [(n, round(r["w"]), round(r["h"])) for n, r in b["buttons"] if r["w"] < 43.9 or r["h"] < 43.9]
        expect(not small and b["dpad"]["w"] >= 109.9 and b["dpad"]["h"] >= 109.9, f"device {name}: upright phone: every button is at least 44 CSS px, the d-pad 110 ({b['dpad']['w']:.0f}) {small}")
    elif touch:
        small = [(n, round(r["w"]), round(r["h"])) for n, r in b["buttons"] if n in "ABXY" and (r["w"] < 34.5 or r["h"] < 34.5)]
        expect(not small, f"device {name}: phone sideways: A B X Y are at least 35 CSS px {small}")
    parts = [("screen", b["screen"]), ("dpad", b["dpad"])] + b["buttons"]
    clash = [(p, q) for i, (p, a) in enumerate(parts) for q, c in parts[i + 1:] if overlap(a, c)]
    expect(not clash, f"device {name}: no two controls overlap {clash}")
    check_layout(expect, name, b)
    shown = page.evaluate("[...document.querySelectorAll('#device .k')].some(k => getComputedStyle(k).display !== 'none')")
    expect(shown == (not touch), f"device {name}: the key names on the case are shown with a keyboard and hidden on a phone ({shown})")
    page.screenshot(path=str(OUT / f"device-{name}.png"))
    if name in ("phone-390x844", "desktop-1440x900"):
        page.evaluate(LOAD)
        if touch:
            cdp = ctx.new_cdp_session(page)
            c = lambda r: (r["x"] + r["w"] / 2, r["y"] + r["h"] / 2)
            dx, dy = c(b["dpad"]); dx += b["dpad"]["w"] * 0.4
            ax, ay = c(dict(b["buttons"])["A"])
            pts = [{"x": dx, "y": dy, "id": 1}, {"x": ax, "y": ay, "id": 2}]
            cdp.send("Input.dispatchTouchEvent", {"type": "touchStart", "touchPoints": pts})
        else:
            page.keyboard.down("ArrowRight")
            page.keyboard.down("z")
        rafs(page, 12)
        lit = page.evaluate("[...document.querySelectorAll('#device .on')].map(e => e.dataset.lit || e.dataset.btn).sort().join(',')")
        expect(lit == "A,RIGHT", f"device {name}: RIGHT + A are pressed together and lit ({lit})")
        page.screenshot(path=str(OUT / f"device-pressed-{'phone' if touch else 'desktop'}.png"))
        if touch:
            cdp.send("Input.dispatchTouchEvent", {"type": "touchEnd", "touchPoints": []})
        else:
            page.keyboard.up("ArrowRight")
            page.keyboard.up("z")
    ctx.close()


BOARDS = [("esp32s3-ls027b7dh01-400x240", 400, 240), ("esp32s3-st7305-400x300", 400, 300), ("esp32s3-st7305-384x168", 384, 168), ("esp32-ssd1306-128x64", 128, 64)]
ASPECT_CASES = [("phone-390x844", 390, 844, 3, True), ("phone-landscape-844x390", 844, 390, 3, True), ("phone-430x932", 430, 932, 3, True), ("desktop-1280x800", 1280, 800, 1, False), ("desktop-1920x1080", 1920, 1080, 1, False)]
ASPECT_OUT = ROOT / "build/device-aspect"
PARTS = ("dpad", "X", "Y", "A", "B", "MENU", "SELECT", "START")
AB = """() => { const r = s => { const b = document.querySelector(s).getBoundingClientRect(); return [b.x, b.y, b.width, b.height]; };
  const o = { dpad: r('#dpad'), canvas: r('#screen'), dev: r('#device'), case: r('#case'), layout: document.getElementById('device').className };
  for (const n of ['X', 'Y', 'A', 'B', 'MENU', 'SELECT', 'START']) o[n] = r(`[data-btn=${n}]`);
  return o; }"""
TALL = "esp32s3-st7305-400x300"
REPORT = ASPECT_OUT / "measured.json"


def check_aspect(env) -> None:
    expect = env.expect
    ASPECT_OUT.mkdir(parents=True, exist_ok=True)
    table = {}
    for name, w, h, dpr, touch in ASPECT_CASES:
        ctx = env.ctx.browser.new_context(viewport={"width": w, "height": h}, device_scale_factor=dpr, is_mobile=touch, has_touch=touch)
        page = ctx.new_page()
        page.on("pageerror", lambda e, n=name: env.errors.append(f"aspect {n}: {e}"))
        page.goto(env.page_url + "?cart=lua-example")
        page.wait_for_function("window.tc !== undefined", timeout=8000)
        rafs(page, 30)
        rows = {}
        for bid, pw, ph in BOARDS:
            page.evaluate("id => { const s = document.getElementById('board-select'); s.value = id; s.dispatchEvent(new Event('change')); }", bid)
            rafs(page, 20)
            rows[bid] = page.evaluate(AB)
            page.screenshot(path=str(ASPECT_OUT / f"{name}-{bid}.png"))
        ref = rows[BOARDS[0][0]]
        sbot = lambda m: m["canvas"][1] + m["canvas"][3]
        for bid, pw, ph in BOARDS:
            m = rows[bid]
            c, d, k = m["canvas"], m["dev"], m["case"]
            same = {"u (device width)": d[2] - ref["dev"][2], "case x": k[0] - ref["case"][0], "case width": k[2] - ref["case"][2], "screen x": c[0] - ref["canvas"][0],
                    "screen width": c[2] - ref["canvas"][2], "case top": k[1] - ref["case"][1], "screen top": c[1] - ref["canvas"][1],
                    "case below the screen": (k[1] + k[3] - sbot(m)) - (ref["case"][1] + ref["case"][3] - sbot(ref))}
            wide = "wide" in m["layout"]
            if wide:                                       # The controls beside the screen stay where they are, and the screen is centered between them.
                same = {"case x": k[0] - ref["case"][0], "case width": k[2] - ref["case"][2], "case height": k[3] - ref["case"][3], "screen center": c[0] + c[2] / 2 - w / 2}
            bad = {n: round(v, 2) for n, v in same.items() if abs(v) > 1}
            expect(not bad, f"aspect {name} {bid}: the same scale, case width, screen width and top as on {BOARDS[0][0]} within 1 px (differences {bad})")
            moved = {n: [round(m[n][0] - ref[n][0], 2), round((m[n][1] - sbot(m)) - (ref[n][1] - sbot(ref)), 2), round(m[n][2] - ref[n][2], 2), round(m[n][3] - ref[n][3], 2)] for n in PARTS}
            if wide:
                moved = {n: [round(m[n][i] - ref[n][i], 2) for i in range(4)] for n in ("dpad", "X", "Y", "A", "B")} | {n: [round(m[n][0] - ref[n][0], 2), round((m[n][1] - sbot(m)) - (ref[n][1] - sbot(ref)), 2)] for n in ("MENU", "SELECT", "START")}
            moved = {n: v for n, v in moved.items() if any(abs(x) > 1 for x in v)}
            expect(not moved, f"aspect {name} {bid}: every button has the same box, its offset from the bottom of the screen the same, within 1 px (x, y from the screen bottom, w, h: {moved})")
            want = sideways_width(w, h, pw, ph) if wide else screen_width(d[2], dpr)
            expect((c[2] >= want if wide else abs(c[2] - want) <= 0.5) and abs(c[3] - c[2] * ph / pw) <= 1,
                   f"aspect {name} {bid}: the screen is {c[2]:.2f} x {c[3]:.2f} CSS px: {want:.2f} wide, height = width x {ph}/{pw} = {c[2] * ph / pw:.2f}")
            expect(abs((c[2] / c[3]) / (pw / ph) - 1) <= 0.01, f"aspect {name} {bid}: the canvas {c[2]:.2f} x {c[3]:.2f} CSS px has the panel's aspect {pw}x{ph} (ratio {c[2] / c[3]:.4f}, want {pw / ph:.4f})")
            expect(m["layout"] == ref["layout"], f"aspect {name} {bid}: the same layout ({m['layout']})")
            bottom = max(d[1] + d[3], k[1] + k[3], max(m[n][1] + m[n][3] for n in PARTS))
            expect(c[0] >= 0 and c[0] + c[2] <= w + 0.01 and c[1] >= d[1] and d[0] >= 0 and d[0] + d[2] <= w + 0.01 and d[1] >= -0.01 and bottom <= h + 0.01,
                   f"aspect {name} {bid}: the device with its controls is inside the window ({d}, bottom {bottom:.1f} in {w} x {h})")
        t = rows[TALL]
        u = t["dev"][2] / DEVICE_U
        tb = max(t["dev"][1] + t["dev"][3], t["case"][1] + t["case"][3])
        expect(u >= U_MAX - 0.001 or tb >= 0.9 * h or t["dev"][2] >= 0.9 * w,
               f"aspect {name}: u = {u:.3f} is the largest at which the 4:3 model fits: it reaches the window height or width, or u is {U_MAX} (bottom {tb:.0f} of {h}, width {t['dev'][2]:.0f} of {w})")
        table[name] = {bid: {k: [round(v, 2) for v in rows[bid][k]] for k in (*PARTS, "canvas", "case")} | {"layout": rows[bid]["layout"]} for bid, _, _ in BOARDS}
        ctx.close()
    REPORT.write_text(json.dumps(table, indent=1))


def check_device(env) -> None:
    for case in CASES:
        check_case(env, *case)
    check_aspect(env)


if __name__ == "__main__":
    import lib
    lib.standalone(check_device, (1280, 800), 1)
