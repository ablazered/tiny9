"use strict";
const TCBoot = (() => {
  const TOTAL = /*TOTAL*/, FONT = "/*FONT*/";               // TOTAL: the page size in bytes. FONT: the 6x10 console font, 10 bytes per glyph, in the order of GLYPHS.
  const GLYPHS = Array.from({ length: 95 }, (_, i) => String.fromCharCode(32 + i)).join("") + Array.from({ length: 64 }, (_, i) => String.fromCharCode(0x410 + i)).join("") + "Ёё";
  const SHOW_MS = 400, QUICK_MS = 2000, STALL_MS = 10000, INK = "#1e1c1c", PAPER = "#eeeeec", GW = 6, GH = 10;
  const canvas = document.getElementById("screen"), ctx = canvas.getContext("2d"), bar = document.getElementById("boot"), panel = document.getElementById("panel");
  const font = TCUtil.fromB64(FONT), params = new URLSearchParams(location.search);
  const files = { carts: new Map(), system: new Map(), engine: new Map() };     // Maps from key to bytes. system: cartridges that only the engine reads (shared instruments). engine: the engine and the launcher.
  let got = 0, state = "load", reason = "", shown = false, gotAt = performance.now();

  document.body.classList.toggle("embed", params.get("embed") === "1");          // Set before the first layout: CSS hides the panel and device.js fits the console to the frame.
  TCI18n.bind();
  panel.inert = true;
  const size = /-(\d+)x(\d+)$/.exec(params.get("board") || TCUtil.settings().board || "");
  if (size) { canvas.width = +size[1]; canvas.height = +size[2]; }
  TCDevice.setScreen(canvas.width, canvas.height);
  TCDevice.start();

  function print(text, x, y, k) {
    for (const ch of text) {
      const g = Math.max(GLYPHS.indexOf(ch), 0) * GH;
      for (let r = 0; r < GH; r++) for (let c = 0; c < GW; c++) if (font[g + r] >> (7 - c) & 1) ctx.fillRect(x + c * k, y + r * k, k, k);
      x += GW * k;
    }
  }
  const wrap = (text, columns) => text.split(/\s+/).reduce((lines, word) => {
    for (; word.length > columns; word = word.slice(columns)) lines.push(word.slice(0, columns));
    const last = lines.length - 1;
    if (last >= 0 && lines[last].length + 1 + word.length <= columns) lines[last] += " " + word; else lines.push(word);
    return lines;
  }, []);
  const percent = () => Math.floor(got * 100 / TOTAL);
  const label = () => TCI18n.t(state === "start" ? "boot.start" : performance.now() - gotAt > STALL_MS ? "boot.stall" : "boot.load");

  function draw() {
    const W = canvas.width, H = canvas.height, k = W >= 240 ? 2 : 1, pad = 4 * k, width = W - 2 * pad;
    const middle = (text, y, scale) => print(text, Math.floor((W - text.length * GW * scale) / 2), y, scale);
    ctx.fillStyle = PAPER; ctx.fillRect(0, 0, W, H);
    ctx.fillStyle = INK;
    if (state === "failed") {
      const small = W >= 240 && wrap(reason, Math.floor(width / (GW * 2))).length * GH * 2 > H - 2 * pad ? 1 : k;
      wrap(reason, Math.floor(width / (GW * small))).forEach((line, i) => print(line, pad, pad + i * GH * small, small));
      return;
    }
    const bw = Math.round(W * 0.6), bh = 6 * k, bx = (W - bw) >> 1, by = (H >> 1) + 2 * k, fill = Math.floor((bw - 4 * k) * got / TOTAL);
    middle("Tiny9", by - (GH * 2 + 5) * k, 2 * k);
    ctx.fillRect(bx, by, bw, bh);
    ctx.fillStyle = PAPER; ctx.fillRect(bx + k, by + k, bw - 2 * k, bh - 2 * k);
    ctx.fillStyle = INK; ctx.fillRect(bx + 2 * k, by + 2 * k, fill, bh - 4 * k);
    middle(state === "start" ? label() : label() + " " + percent() + "%", by + bh + 4 * k, k);
  }
  function show() {
    if (state === "done") return;
    if (state !== "failed") {
      const now = performance.now();
      if (!shown && (now < SHOW_MS || now * TOTAL < QUICK_MS * got)) return;
      bar.setAttribute("aria-valuenow", percent());
      bar.setAttribute("aria-valuetext", label() + " " + percent() + "%");
    }
    shown = true;
    draw();
    TCScale.show(canvas);
  }
  const timer = setInterval(show, 200);

  function at(bytes) { got = bytes; gotAt = performance.now(); show(); }
  function part(kind, key, size, from, b64) {
    const map = files[kind];
    if (!map.has(key)) map.set(key, new Uint8Array(size));
    map.get(key).set(TCUtil.fromB64(b64), from);
  }
  function starting() { if (state === "failed") return; state = "start"; got = TOTAL; show(); }
  function done() { state = "done"; clearInterval(timer); bar.remove(); panel.inert = false; }
  function fail(text) {
    if (state === "done" || state === "failed") return;
    state = "failed"; reason = text;
    clearInterval(timer);
    for (const a of ["aria-valuenow", "aria-valuetext", "aria-label", "data-i18n-attr"]) bar.removeAttribute(a);
    bar.setAttribute("role", "alert"); bar.textContent = text;
    show();
  }
  addEventListener("error", e => { if (e.message) fail(TCI18n.t("host.failed", e.message)); });
  document.addEventListener("DOMContentLoaded", () => { if (state === "load") fail(TCI18n.t("boot.cut", percent())); });
  return { at, part, starting, done, fail, files };
})();
