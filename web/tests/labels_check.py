"""Checks that the labels printed on the drawn case overlap neither each other nor the controls, bezel or case edge."""

import math

from lib import OUT
from lib import rafs  # noqa: E402

SIZES = [("phone-390x844", 390, 844, 3, True), ("phone-landscape-844x390", 844, 390, 3, True), ("phone-430x932", 430, 932, 3, True), ("desktop-1280x800", 1280, 800, 1, False),
         ("desktop-1440x900", 1440, 900, 1, False), ("desktop-2560x1440", 2560, 1440, 1, False), ("embed-400x500", 400, 500, 1, False), ("embed-800x600", 800, 600, 1, False)]

SHAPES = """() => {
  const R = e => { const r = e.getBoundingClientRect(); return { x: r.x, y: r.y, w: r.width, h: r.height }; };
  const shown = e => e.offsetParent !== null && getComputedStyle(e).display !== 'none' && getComputedStyle(e).visibility !== 'hidden';
  const px = v => parseFloat(v) || 0;
  const dev = document.getElementById('device'), face = document.getElementById('face'), dpad = document.getElementById('dpad');
  const u = R(face).w / 150;
  const center = e => { const r = R(e); return [r.x + r.w / 2, r.y + r.h / 2]; };
  const caps = [];
  for (const b of dev.querySelectorAll('#face .round, #menu-btn, .pill')) {
    if (!shown(b)) continue;
    const pseudo = b.classList.contains('pill') ? '::before' : '::after', d = px(getComputedStyle(b, pseudo).width);
    caps.push({ name: b.dataset.btn, c: center(b), r: d / 2 + u });          // + the cap edge under it
  }
  const arms = [...dpad.querySelectorAll('.cross i')].map(R);
  const rings = [[dpad, '::before'], [face, '::before']].map(([e, p]) => ({ c: center(e), r: px(getComputedStyle(e, p).width) / 2, line: 1.5 * u, glow: u }));
  const win = R(document.getElementById('win')), bez = 5 * u;
  const cs = getComputedStyle(document.getElementById('case')), cr = R(document.getElementById('case'));
  const labels = [...dev.querySelectorAll('.k, .pill span, #menu-btn span')].filter(shown).map(e => ({ text: e.textContent, box: R(e) }));
  const letters = [...dev.querySelectorAll('#face .round span')].filter(shown).map(e => ({ name: e.closest('[data-btn]').dataset.btn, box: R(e) }));
  return { u, caps, arms, rings, bezel: { x: win.x - bez, y: win.y - bez, w: win.w + 2 * bez, h: win.h + 2 * bez },
           shell: { ...cr, r: px(cs.borderTopLeftRadius), edge: 1.5 * u }, labels, letters, layout: dev.className };
}"""


MODEL = """() => {
  const R = s => { const r = document.querySelector(s).getBoundingClientRect(); return { x: r.x, y: r.y, w: r.width, h: r.height }; };
  // the case, the bezel and the screen keep their top; the controls move down with the bottom of the screen, so they are compared after a shift by the screen's height
  const sc = R('#screen'), c = R('#case'), win = R('#win'), u = R('#face').w / 150, down = r => ({ ...r, y: r.y - sc.h });
  const fixed = { case: { x: c.x, y: c.y, w: c.w, h: 0 }, bezel: { x: win.x, y: win.y, w: win.w, h: 0 }, screen: { x: sc.x, y: sc.y, w: sc.w, h: 0 }, dpad: down(R('#dpad')) };
  for (const b of document.querySelectorAll('#device [data-btn]')) fixed[b.dataset.btn] = down(R(`[data-btn="${b.dataset.btn}"]`));
  fixed.bottom = down({ x: 0, y: c.y + c.h, w: 0, h: 0 });
  const d = R('#device'); fixed.fits = { x: 0, y: 0, w: 0, h: d.x >= -0.5 && d.y >= -0.5 && d.x + d.w <= innerWidth + 0.5 && d.y + d.h <= innerHeight + 0.5 ? 0 : 1 };
  return { fixed, screen: R('#screen'), inner: win.w - 12 * u, wide: document.getElementById('device').classList.contains('wide') };
}"""


def boxes_cross(a, b, gap=0.0) -> bool:
    return a["x"] < b["x"] + b["w"] + gap and b["x"] < a["x"] + a["w"] + gap and a["y"] < b["y"] + b["h"] + gap and b["y"] < a["y"] + a["h"] + gap


def near_far(box, c):
    nx = min(max(c[0], box["x"]), box["x"] + box["w"]); ny = min(max(c[1], box["y"]), box["y"] + box["h"])
    fx = max(abs(c[0] - box["x"]), abs(c[0] - box["x"] - box["w"])); fy = max(abs(c[1] - box["y"]), abs(c[1] - box["y"] - box["h"]))
    return math.hypot(nx - c[0], ny - c[1]), math.hypot(fx, fy)


def inside_shell(box, s) -> bool:
    x0, y0, x1, y1 = s["x"] + s["edge"], s["y"] + s["edge"], s["x"] + s["w"] - s["edge"], s["y"] + s["h"] - s["edge"]
    if box["x"] < x0 or box["y"] < y0 or box["x"] + box["w"] > x1 or box["y"] + box["h"] > y1:
        return False
    r = max(s["r"] - s["edge"], 0)
    for px, py in ((box["x"], box["y"]), (box["x"] + box["w"], box["y"]), (box["x"], box["y"] + box["h"]), (box["x"] + box["w"], box["y"] + box["h"])):
        cx = min(max(px, x0 + r), x1 - r); cy = min(max(py, y0 + r), y1 - r)
        if math.hypot(px - cx, py - cy) > r:
            return False
    return True


def problems(g) -> list[str]:
    out = []
    labels = g["labels"]
    for i, lab in enumerate(labels):
        b, t = lab["box"], lab["text"]
        for cap in g["caps"]:
            if near_far(b, cap["c"])[0] < cap["r"]:
                out.append(f"'{t}' on the {cap['name']} cap")
        if any(boxes_cross(b, a) for a in g["arms"]):
            out.append(f"'{t}' on the cross")
        for k, ring in enumerate(g["rings"]):
            near, far = near_far(b, ring["c"])
            if near < ring["r"] + ring["glow"] and far > ring["r"] - ring["line"]:
                out.append(f"'{t}' on the ring of the {('cross', 'diamond')[k]}")
        if boxes_cross(b, g["bezel"]):
            out.append(f"'{t}' on the screen bezel")
        if not inside_shell(b, g["shell"]):
            out.append(f"'{t}' on the case edge or outside the case")
        for other in labels[i + 1:]:
            if boxes_cross(b, other["box"]):
                out.append(f"'{t}' on '{other['text']}'")
    caps = {c["name"]: c for c in g["caps"]}
    for let in g["letters"]:
        cap = caps.get(let["name"])
        if cap and near_far(let["box"], cap["c"])[1] > cap["r"] - g["u"]:
            out.append(f"the letter {let['name']} leaves its cap")
    return out


def check_labels(env) -> None:
    expect = env.expect
    for name, w, h, dpr, touch in SIZES:
        ctx = env.ctx.browser.new_context(viewport={"width": w, "height": h}, device_scale_factor=dpr, is_mobile=touch, has_touch=touch)
        page = ctx.new_page()
        page.on("pageerror", lambda e: env.errors.append(f"labels {name}: {e}"))
        page.goto(env.page_url + "?cart=lua-example" + ("&embed=1" if name.startswith("embed") else ""))
        page.wait_for_function("window.tc !== undefined", timeout=8000)
        boards = page.evaluate("[...document.querySelectorAll('#board-select option')].map(o => o.value)")
        hints = False
        same = None
        for board in boards:
            page.evaluate("b => tc.setBoard(b)", board)
            rafs(page, 12)
            g = page.evaluate(SHAPES)
            hints = hints or any(lab["text"] in ("Z", "Esc") for lab in g["labels"])
            bad = problems(g)
            look = page.evaluate(MODEL)
            sc, f = look["screen"], look["fixed"]
            under = all(f[n]["y"] >= sc["y"] for n in ("dpad", "X", "Y", "A", "B", "MENU", "SELECT", "START"))
            if look["wide"]:                               # A phone on its side: the d-pad and the diamond are beside the screen, SELECT, MENU and START under it.
                expect(f["dpad"]["x"] + f["dpad"]["w"] <= sc["x"] and f["Y"]["x"] >= sc["x"] + sc["w"] and all(f[n]["y"] >= sc["y"] for n in ("MENU", "SELECT", "START")),
                       f"layout {name} {board}: the d-pad left of the screen, the diamond right of it, SELECT, MENU and START under it")
            else:
                expect(under and f["dpad"]["x"] + f["dpad"]["w"] <= f["Y"]["x"] and f["SELECT"]["y"] > f["MENU"]["y"],
                       f"layout {name} {board}: one layout of the case: the screen on top, the d-pad left and the diamond right under it, MENU above SELECT and START")
            expect(abs(look["screen"]["w"] - look["inner"]) < 0.6, f"models {name} {board}: the screen is as wide as its bezel ({look['screen']['w']:.1f} of {look['inner']:.1f} CSS px)")
            expect(f["fits"]["h"] == 0, f"models {name} {board}: the whole device is in the window")
            if same is None:
                same = look
            else:
                beside = ("dpad", "X", "Y", "A", "B")
                whole = lambda v, n, c: v["fixed"][n][c] + (v["screen"]["h"] if c == "y" else 0)      # the place in the window
                moved = [n for n in beside if any(abs(whole(look, n, c) - whole(same, n, c)) > 0.6 for c in ("x", "y", "w", "h"))] if look["wide"] else [n for n, r in look["fixed"].items() if any(abs(r[c] - same["fixed"][n][c]) > 0.6 for c in ("x", "y", "w", "h"))]
                expect(not moved, f"models {name} {board}: the case width and top, the screen top and width, the bottom of the case and every control (after the shift by the screen height) are where they are on {boards[0]} {moved}")
            expect(not bad, f"labels {name} {board}: every label on the case is clear of caps, rings, bezel, case edge and other labels {bad[:6]}")
            if bad:
                page.screenshot(path=str(OUT / f"labels-{name}-{board}.png"))
        expect(hints != touch or name.startswith("embed"), f"labels {name}: the key hints are {'shown' if hints else 'hidden'} ({'touch' if touch else 'keyboard'})")
        ctx.close()


if __name__ == "__main__":
    import lib
    lib.standalone(check_labels, (1280, 800), 1)
