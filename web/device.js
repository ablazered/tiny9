// Fits the drawn device into the window with one scale u for all console models. The design units must match host.css.
"use strict";
const TCDevice = (() => {
  let W = 400, H = 240;
  const FIT_W = 400, MAX_ASPECT = 0.75;
  const TOP = 28, FRAME = 6, GAP = 20, ROW1 = 150, BOTTOM = 20;
  const STACK_W = 432, STACK_EDGE = 2 * (FRAME + 8), STACK_EXTRA = TOP + 2 * FRAME + GAP + ROW1 + BOTTOM;
  const EDGE = 40, CAP_RIGHT = 18, INWARD = 24, DROP = 54;   // EDGE is in CSS px. CAP_RIGHT, INWARD and DROP are in design units.
  const S_MAX = 1.8, PANEL_W = 360, SIDE_MIN_WINDOW = 1000, STAGE_PAD = 8, PANEL_GAP = 48, APP_PAD = 12;
  const VIEW_SIDE = 55, VIEW_TOUCH = 48;                    // CSS px: the row under the console and the gap above it.
  let state = null;

  function apply() {
    const app = document.getElementById("app"), dev = document.getElementById("device"), cs = getComputedStyle(document.body);
    const dpr = window.devicePixelRatio || 1, px = v => parseFloat(v) || 0;
    const full = document.body.classList.contains("full");
    const side = innerWidth >= SIDE_MIN_WINDOW && !document.body.classList.contains("embed") && !full;
    app.classList.toggle("side", side);
    const free = document.documentElement.clientWidth - px(cs.paddingLeft) - px(cs.paddingRight);
    const availW = side ? free - 2 * APP_PAD - PANEL_W - PANEL_GAP - 2 * STAGE_PAD : free;
    const availH = innerHeight - px(cs.paddingTop) - px(cs.paddingBottom) - 2 * STAGE_PAD - (full || document.body.classList.contains("embed") ? 0 : side ? VIEW_SIDE : VIEW_TOUCH);
    const set = (n, v) => dev.style.setProperty(n, v);
    const land = !full && !side && !document.body.classList.contains("embed") && innerHeight < 500 && free > innerHeight * 1.2;
    app.classList.toggle("land", land);
    const bare = full && !matchMedia("(pointer: coarse)").matches;
    dev.classList.toggle("bare", bare);
    if (bare) { dev.classList.add("wide"); return alone(set, free, innerHeight, dpr); }
    const wide = land || full && free > innerHeight * 1.2;
    dev.classList.toggle("wide", wide);
    if (wide) return sideways(set, free, availH + (land ? 1 : 2) * STAGE_PAD, dpr);       // in landscape STAGE_PAD stays free under the row
    const u = Math.min(availW / STACK_W, availH / (STACK_EXTRA + FIT_W * MAX_ASPECT), S_MAX), s = u;
    const kx = Math.floor(u * dpr);
    const cw = kx >= 1 && kx / dpr >= 0.9 * u ? FIT_W * kx / dpr : FIT_W * u;
    const dw = STACK_W * u, ch = cw * H / W, k = ch * dpr / H;
    const wy = TOP * u, lugTop = 0;
    const r1 = wy + ch + 2 * FRAME * u + GAP * u, r2 = r1;
    // Android treats a swipe from within 30..40 CSS px of a side edge as "back", so the pads move inward.
    const margin = Math.max(0, (free - dw) / 2), room = Math.max(0, availH / u - STACK_EXTRA - FIT_W * MAX_ASPECT);
    const inward = side || document.body.classList.contains("embed") ? 0 : Math.max(0, Math.min(INWARD, room * INWARD / DROP, (EDGE - margin) / u - CAP_RIGHT)), drop = inward * DROP / INWARD;
    const dh = r1 + (ROW1 + BOTTOM + drop) * u;
    set("--s", String(s)); set("--cw", cw + "px"); set("--ch", ch + "px"); app.style.setProperty("--case-w", dw + "px"); set("--W", dw + "px"); set("--H", dh + "px");
    set("--wy", wy + "px"); set("--r1", r1 + "px"); set("--r2", r2 + "px"); set("--lt", lugTop + "px"); set("--in", inward * u + "px"); set("--drop", drop * u + "px");
    state = { k, s, dpr, cw, ch, side };
  }

  // Full screen with a mouse and a keyboard: only the picture.
  function alone(set, w, h, dpr) {
    const cw = Math.min(w, h * W / H), ch = cw * H / W;
    set("--s", "0"); set("--cw", cw + "px"); set("--ch", ch + "px"); set("--W", w + "px"); set("--H", h + "px"); set("--wy", (h - ch) / 2 + "px"); set("--lt", "0px"); set("--in", "0px"); set("--drop", "0px");
    state = { k: ch * dpr / H, s: 1, dpr, cw, ch, side: false };
  }

  function sideways(set, w, h, dpr) {
    const u = Math.min(1.3, Math.max(0.88, Math.min(w / 960, h / 400))), column = EDGE + 164 * u, under = 52 * u, frame = (FRAME + 4) * u;
    const cw = Math.min(w - 2 * column - 2 * frame, (h - under - 2 * frame - 4) * W / H), ch = cw * H / W;
    const top = (h - ch - 2 * frame - under) / 2, controls = Math.min(h - 164 * u, Math.max(8 * u, h * 0.55 - 75 * u));
    set("--s", String(u)); set("--cw", cw + "px"); set("--ch", ch + "px"); set("--W", w + "px"); set("--H", h + "px"); set("--lt", -8 * u + "px");
    set("--wy", top + 4 * u + "px"); set("--r1", controls + "px"); set("--r2", top + ch + 2 * frame + 18 * u + "px"); set("--in", EDGE - CAP_RIGHT * u + "px"); set("--drop", "0px");
    state = { k: ch * dpr / H, s: u, dpr, cw, ch, side: false };
  }

  function start() {
    apply();
    addEventListener("resize", apply);
    addEventListener("orientationchange", apply);
  }
  function setScreen(w, h) { W = w; H = h; apply(); }
  return { start, setScreen, refresh: apply, state: () => state };
})();
