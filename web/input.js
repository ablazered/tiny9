"use strict";
const TCInput = (() => {
  const BTN = { LEFT: 1, RIGHT: 2, UP: 4, DOWN: 8, A: 16, B: 32, START: 64, SELECT: 128, X: 256, Y: 512, MENU: 1024 };
  const KEYS = { ArrowLeft: "LEFT", ArrowRight: "RIGHT", ArrowUp: "UP", ArrowDown: "DOWN",
    KeyZ: "A", KeyC: "A", KeyN: "A", KeyX: "B", KeyV: "B", KeyM: "B",
    KeyA: "X", KeyS: "Y",
    Enter: "START", ShiftLeft: "SELECT", ShiftRight: "SELECT", Escape: "MENU", Backspace: "MENU" };
  const bitOf = name => BTN[name];
  const DPAD_DEAD = 0.2;
  const STICK = 0.5;

  const keyDown = new Set();
  const touch = new Map();
  const TOUCH = "ontouchstart" in window;
  let fingers = null, fingerMask = 0;
  const lit = [...document.querySelectorAll("[data-btn], [data-lit]")].map(el => ({ el, bit: bitOf(el.dataset.btn || el.dataset.lit) }));
  let host = null, lastMask = -1, shown = -1, padMask = 0, padId = "";
  let usedKeys = false, hintsOn = () => {};
  let gate = null, swallow = false;                   // gate(yes) receives the answer to a page question (A: yes, B: no). The program gets no buttons until all buttons are released.

  function push() {
    let m = padMask | fingerMask;
    for (const k of keyDown) m |= bitOf(KEYS[k]);
    for (const t of touch.values()) m |= t;
    if (m !== shown) { shown = m; for (const l of lit) l.el.classList.toggle("on", (m & l.bit) !== 0); }
    if (gate && (m & (BTN.A | BTN.B))) { const answer = gate; gate = null; swallow = true; answer(!!(m & BTN.A)); }
    if (gate || swallow) { if ((m & ~BTN.MENU) === 0) swallow = false; m &= BTN.MENU; }
    if (m !== lastMask) { lastMask = m; host.setButtons(m); }
  }

  const typing = e => !!e.target.closest?.("input, textarea");
  // While the on-screen keyboard is open, keys type into the keyboard: characters as code points, other keys as TC_KEY_* codes (core/tc.h).
  const TEXT_KEYS = { Backspace: 8, Tab: 9, Enter: 13, Escape: 27, ArrowLeft: 0x110001, ArrowRight: 0x110002, ArrowUp: 0x110003, ArrowDown: 0x110004 };
  function typeIntoKeyboard(e) {
    const x = TCDebug.exports();
    if (!x || !x.kbd_active || !x.kbd_active()) return false;
    if (e.ctrlKey || e.metaKey || (e.altKey && !e.getModifierState("AltGraph"))) return false;
    const key = e.key in TEXT_KEYS ? TEXT_KEYS[e.key] : [...e.key].length === 1 ? e.key.codePointAt(0) : 0;
    e.preventDefault();
    if (key) x.kbd_key(key);
    return true;
  }
  function keyboard() {
    addEventListener("keydown", e => {
      if (typing(e) || typeIntoKeyboard(e) || !(e.code in KEYS) || e.ctrlKey || e.metaKey || e.altKey) return;
      e.preventDefault();
      hintsOn();
      host.audio();
      keyDown.add(e.code);
      push();
    });
    addEventListener("keyup", e => {
      if (typing(e) || !(e.code in KEYS)) return;
      e.preventDefault();
      keyDown.delete(e.code);
      push();
    });
    addEventListener("blur", () => { keyDown.clear(); touch.clear(); push(); });      // Fingers are not cleared because a page without focus also receives touch events.
  }

  const PRESS = 1.9, BOTH = 1.35, HOLD = 2, LEAVE = 5;    // In button radii. PRESS: reach to the nearest button. BOTH: maximum distance ratio for a second button. HOLD, LEAVE: limits for a held button.
  const PAD_ZONE = 1.25, PAD_KEEP = 6, SECTOR = 45;        // PAD_ZONE: zone of the pad in disk radii. PAD_KEEP: degrees past its sector edge at which a direction stays held.
  function fingerReader(device, bits, dead) {
    const pad = device.querySelector("[data-dpad]"), all = [...device.querySelectorAll("[data-btn]")];
    const face = all.filter(el => el.closest("#face")), center = all.filter(el => !el.closest("#face"));
    const SECTORS = [["RIGHT"], ["RIGHT", "DOWN"], ["DOWN"], ["DOWN", "LEFT"], ["LEFT"], ["LEFT", "UP"], ["UP"], ["UP", "RIGHT"]].map(s => s.reduce((m, n) => m | bits[n], 0));
    const fingers = new Map();
    const far = (el, t) => { const r = el.getBoundingClientRect(); return { el, bit: bits[el.dataset.btn] || 0, dx: t.clientX - r.left - r.width / 2, dy: t.clientY - r.top - r.height / 2, r: el.offsetWidth / 2 }; };
    const near = (els, t) => els.map(el => { const f = far(el, t); return { bit: f.bit, d: Math.hypot(f.dx, f.dy) / f.r }; }).sort((a, b) => a.d - b.d);

    function zoneOf(t, first) {
      const p = far(pad, t), f = near(face, t)[0], c = near(center, t)[0];
      const best = [["pad", Math.hypot(p.dx, p.dy) / p.r / PAD_ZONE], ["face", f.d / PRESS], ["center", first ? c.d / (c.bit === bits.MENU ? 1 : 1.25) : 9]].sort((a, b) => a[1] - b[1])[0];
      return best[1] <= 1 ? best[0] : "";
    }
    function padMask(f, t) {
      const p = far(pad, t), d = Math.hypot(p.dx, p.dy) / p.r;
      if (d < (f.mask ? dead * 0.65 : dead)) return 0;
      const a = Math.atan2(p.dy, p.dx) * 180 / Math.PI, off = Math.abs(((a - f.sector * SECTOR) % 360 + 540) % 360 - 180);
      if (!f.mask || off > SECTOR / 2 + PAD_KEEP) f.sector = Math.round(a / SECTOR) & 7;
      return SECTORS[f.sector];
    }
    function faceMask(f, t) {
      const n = near(face, t);
      let m = n[0].d <= PRESS && (!f.mask || n[0].d <= PRESS / 1.2) ? n[0].bit : 0;
      if (m && n[1].d <= n[0].d * BOTH) m |= n[1].bit;
      for (const b of n) if ((f.mask & b.bit) && b.d <= HOLD) m |= b.bit;
      if (!m) for (const b of n) if ((f.mask & b.bit) && b.d <= LEAVE) { m = b.bit; break; }
      return m;
    }
    function read(touches) {
      const live = new Set();
      let mask = 0;
      for (const t of touches) {
        if (!device.contains(t.target) || t.target.closest("#win")) continue;
        live.add(t.identifier);
        let f = fingers.get(t.identifier);
        const first = !f;
        if (first) fingers.set(t.identifier, f = { zone: "", mask: 0, sector: 0 });
        if (!f.zone) f.zone = zoneOf(t, first);
        if (f.zone === "pad") f.mask = padMask(f, t);
        else if (f.zone === "face") f.mask = faceMask(f, t);
        else if (f.zone === "center") { const c = near(center, t); f.mask = first ? c[0].bit : c.some(b => b.bit === f.mask && b.d <= LEAVE) ? f.mask : 0; }
        mask |= f.mask;
      }
      for (const id of fingers.keys()) if (!live.has(id)) fingers.delete(id);
      return mask;
    }
    return { read, size: () => fingers.size, fingers };
  }
  function bindFingers(device) {
    const reset = () => { fingers = fingerReader(device, BTN, DPAD_DEAD); fingerMask = 0; };
    reset();
    const own = e => e.target.closest?.("#device") && !e.target.closest("a, input, textarea, label");
    const on = e => {
      if (own(e)) {
        if (e.cancelable && !e.target.closest("#app.land #win")) e.preventDefault();       // In landscape the console fills the window, and a finger on the screen scrolls the page.
        if (e.type !== "touchmove") host.audio();         // Browsers allow sound to start when a finger lifts, not when the finger touches down.
      }
      const m = fingers.read(e.touches);
      if (m !== fingerMask) { fingerMask = m; push(); }
    };
    for (const type of ["touchstart", "touchmove", "touchend", "touchcancel"]) document.addEventListener(type, on, { passive: false, capture: true });
    const gone = () => { reset(); push(); };
    document.addEventListener("visibilitychange", () => { if (document.hidden) gone(); });
    addEventListener("pagehide", gone);
  }

  function bindButton(el) {
    const bit = BTN[el.dataset.btn];
    const release = e => { touch.delete(e.pointerId); push(); };
    el.addEventListener("pointerdown", e => { if (TOUCH && e.pointerType === "touch") return; e.preventDefault(); host.audio(); el.setPointerCapture(e.pointerId); touch.set(e.pointerId, bit); push(); });
    el.addEventListener("pointerup", release);
    el.addEventListener("pointercancel", release);
  }
  function bindDpad(dpad) {
    const SECTORS = [BTN.RIGHT, BTN.RIGHT | BTN.DOWN, BTN.DOWN, BTN.DOWN | BTN.LEFT, BTN.LEFT, BTN.LEFT | BTN.UP, BTN.UP, BTN.UP | BTN.RIGHT];
    const mask = e => {
      const r = dpad.getBoundingClientRect();
      const dx = e.clientX - (r.left + r.width / 2), dy = e.clientY - (r.top + r.height / 2);
      if (Math.hypot(dx, dy) < DPAD_DEAD * r.width / 2) return 0;
      return SECTORS[Math.round(Math.atan2(dy, dx) / (Math.PI / 4)) & 7];
    };
    const release = e => { touch.delete(e.pointerId); push(); };
    dpad.addEventListener("pointerdown", e => { if (TOUCH && e.pointerType === "touch") return; e.preventDefault(); host.audio(); dpad.setPointerCapture(e.pointerId); touch.set(e.pointerId, mask(e)); push(); });
    dpad.addEventListener("pointermove", e => { if (touch.has(e.pointerId)) { touch.set(e.pointerId, mask(e)); push(); } });
    dpad.addEventListener("pointerup", release);
    dpad.addEventListener("pointercancel", release);
  }

  const PAD_BITS = [[0, BTN.B], [1, BTN.A], [2, BTN.Y], [3, BTN.X], [8, BTN.SELECT], [9, BTN.START], [16, BTN.MENU], [12, BTN.UP], [13, BTN.DOWN], [14, BTN.LEFT], [15, BTN.RIGHT]];
  function pollGamepads() {
    let m = 0, id = "", other = "";
    for (const g of navigator.getGamepads ? navigator.getGamepads() : []) {
      if (!g || !g.connected) continue;
      if (g.mapping !== "standard") { other = g.id; continue; }
      id = id || g.id;
      for (const [i, bit] of PAD_BITS) if (g.buttons[i] && g.buttons[i].pressed) m |= bit;
      const [ax, ay] = [g.axes[0] || 0, g.axes[1] || 0];
      if (ax > STICK) m |= BTN.RIGHT; else if (ax < -STICK) m |= BTN.LEFT;
      if (ay > STICK) m |= BTN.DOWN; else if (ay < -STICK) m |= BTN.UP;
    }
    const status = id ? "on:" + id : other ? "other:" + other : "";
    if (status !== padId) { padId = status; TCI18n.text(document.getElementById("pad-status"), id ? () => TCI18n.t("pad.on", id) : other ? () => TCI18n.t("pad.other", other) : null); }
    if (m !== padMask) { if (m) host.audio(); padMask = m; push(); }
  }

  function hints() {
    const fine = matchMedia("(pointer: fine)");
    const show = () => document.body.classList.toggle("keys", fine.matches || usedKeys);
    fine.addEventListener("change", show);
    hintsOn = () => { usedKeys = true; show(); };
    show();
  }

  // Mouse clicks are ignored here: a click gives an embedded console the keyboard focus, and the key names are on the case.
  function bindScreen(el, device) {
    el.addEventListener("pointerup", e => {
      if (e.pointerType === "mouse" || touch.size || fingers.size()) return;
      device.classList.remove("point");
      void device.offsetWidth;
      device.classList.add("point");
      host.screenTap();
    });
    device.addEventListener("animationend", () => device.classList.remove("point"));
  }

  function start(h) {
    host = h;
    keyboard();
    document.querySelectorAll("[data-btn]").forEach(bindButton);
    bindDpad(document.querySelector("[data-dpad]"));
    bindScreen(document.getElementById("screen"), document.getElementById("device"));
    document.addEventListener("contextmenu", e => e.preventDefault());
    bindFingers(document.getElementById("device"));
    hints();
    push();
  }
  function frame() { pollGamepads(); }
  return { start, frame, gate: f => { gate = f; } };
})();
