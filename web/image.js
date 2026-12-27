// Converts an image file (PNG, JPEG, ...) into a 1-bit sheet blob for sheet()/data().
"use strict";
const TCImage = (() => {
  const KEY = "tc-images-v1", NAME = /^[A-Za-z0-9_.-]{1,32}$/, MAX_SIDE = 2400;
  const $ = id => document.getElementById(id);
  const FIT = ["contain", "cover", "stretch"], METHOD = ["fs", "bayer", "thresh", "outline"], TRANS = ["auto", "none", "alpha", "white", "paper"];
  let exp = null, io = null, pic = null, shown = null, timer = 0;

  const all = () => { try { return JSON.parse(localStorage.getItem(KEY) || "{}"); } catch { return {}; } };
  const keep = images => { try { localStorage.setItem(KEY, JSON.stringify(images)); return true; } catch { return false; } };
  const { toB64, fromB64 } = TCUtil;
  const say = (text, bad = false) => { const s = $("image-status"); TCI18n.text(s, text); s.dataset.bad = bad ? "1" : ""; };
  const num = (id, fallback) => { const v = parseInt($(id).value, 10); return Number.isFinite(v) && v >= 0 ? v : fallback; };

  async function decode(file) {
    const bmp = await createImageBitmap(file), k = Math.min(1, MAX_SIDE / Math.max(bmp.width, bmp.height));
    const w = Math.max(1, Math.round(bmp.width * k)), h = Math.max(1, Math.round(bmp.height * k));
    const cv = Object.assign(document.createElement("canvas"), { width: w, height: h }), cx = cv.getContext("2d", { willReadFrequently: true });
    cx.drawImage(bmp, 0, 0, w, h);
    const rgba = cx.getImageData(0, 0, w, h).data, gray = new Uint8Array(w * h), alpha = new Uint8Array(w * h);
    let opaque = true;
    for (let i = 0; i < w * h; i++) {
      gray[i] = (299 * rgba[4 * i] + 587 * rgba[4 * i + 1] + 114 * rgba[4 * i + 2] + 500) / 1000;
      alpha[i] = rgba[4 * i + 3]; if (alpha[i] !== 255) opaque = false;
    }
    return { gray, alpha: opaque ? null : alpha, w, h, name: file.name };
  }

  function convert() {
    const o = [num("image-w", 0), num("image-h", 0), FIT.indexOf($("image-fit").value), METHOD.indexOf($("image-method").value), num("image-bayer", 4),
      num("image-contrast", 100), num("image-gamma", 100), 0, 10, -1, -1, 128, $("image-invert").checked ? 1 : 0, TRANS.indexOf($("image-trans").value),
      num("image-tw", 0), num("image-th", 0), num("image-gc", 1), num("image-gr", 1), 0, 0, 0, 0];
    const n = pic.w * pic.h, g = exp.img_alloc(n), a = pic.alpha ? exp.img_alloc(n) : 0, p = exp.img_alloc(o.length * 4);
    io.mem().set(pic.gray, g); if (a) io.mem().set(pic.alpha, a);
    new Int32Array(io.mem().buffer, p, o.length).set(o);
    const rc = exp.img_convert(g, a, pic.w, pic.h, p);
    exp.img_free(g); if (a) exp.img_free(a); exp.img_free(p);
    if (rc) { say(io.cstr(exp.img_message()), true); return null; }
    const info = k => exp.img_info(k), w = info(0), h = info(1);
    return { w, h, tw: info(2), th: info(3), planes: info(4), tiles: info(5), bytes: info(6), ink: info(7), clear: info(8),
      data: io.mem().slice(exp.img_data(), exp.img_data() + info(6)), pix: io.mem().slice(exp.img_pix(), exp.img_pix() + w * h) };
  }

  function paint(r) {
    const cv = $("image-preview"), cx = cv.getContext("2d"), img = cx.createImageData(r.w, r.h);
    cv.width = r.w; cv.height = r.h;
    for (let y = 0; y < r.h; y++) for (let x = 0; x < r.w; x++) {
      const p = r.pix[y * r.w + x], v = p === 2 ? 0 : p === 1 ? 255 : ((x >> 2) + (y >> 2)) & 1 ? 200 : 160, at = 4 * (y * r.w + x);
      img.data[at] = img.data[at + 1] = img.data[at + 2] = v; img.data[at + 3] = 255;
    }
    cx.putImageData(img, 0, 0);
    cv.style.width = Math.min(r.w * 2, 520) + "px";
  }
  const line = (name, r, slot = 1) => `sheet(${slot}, data("${name}"), ${r.w}, ${r.h}${r.tw === 8 && r.th === 8 ? "" : `, ${r.tw}, ${r.th}`})`;
  const nameOf = () => $("image-name").value.trim();

  function refresh() {
    clearTimeout(timer);
    timer = setTimeout(() => {
      if (!pic) return;
      shown = convert();
      if (!shown) return;
      paint(shown);
      const sh = shown; say(() => TCI18n.t("image.info", sh.w, sh.h, sh.planes === 2, sh.bytes, sh.tw, sh.th, sh.tiles));
      $("image-add").disabled = false;
    }, 120);
  }
  async function pick(file) {
    $("image-add").disabled = true;
    try { pic = await decode(file); } catch { pic = null; return say(() => TCI18n.t("image.unreadable"), true); }
    if (!NAME.test(nameOf())) $("image-name").value = (file.name.replace(/\.[^.]*$/, "").replace(/[^A-Za-z0-9_.-]+/g, "-").replace(/^-+|-+$/g, "") || "image").slice(0, 32);
    refresh();
  }

  function listed() {
    const box = $("image-list"), images = all();
    box.replaceChildren();
    for (const [name, r] of Object.entries(images)) {
      const row = Object.assign(document.createElement("div"), { className: "row" });
      const label = document.createElement("span");
      TCI18n.text(label, () => `${name}: ${r.w}×${r.h}, ${Math.ceil(r.b64.length * 3 / 4)} ${TCI18n.t("unit.b")} `);
      row.append(label);
      const del = Object.assign(document.createElement("button"), { type: "button", className: "btn" });
      TCI18n.text(del, () => TCI18n.t("image.delete"));
      del.onclick = () => { delete images[name]; keep(images); listed(); };
      const use = Object.assign(document.createElement("button"), { type: "button", className: "btn" });
      TCI18n.text(use, () => TCI18n.t("image.line"));
      use.onclick = () => snippet(name, r);
      row.append(use, del); box.append(row);
    }
  }
  function snippet(name, r) {
    const text = `Image "${name}" is a 1-bit sheet blob of ${r.w}x${r.h} pixels${r.tw === 8 && r.th === 8 ? "" : ` (tiles ${r.tw}x${r.th})`}. Load it with ${line(name, r)}, then draw with sspr(0, 0, ${r.w}, ${r.h}, 0, 0).` +
      ` (sheet slot 1 is used; pick another slot 0..3 if the game has its own sheet.)`;
    $("image-snippet").value = text; $("image-snippet").hidden = false;
    return text;
  }
  function add() {
    const name = nameOf();
    if (!shown) return say(() => TCI18n.t("image.first"), true);
    if (!NAME.test(name)) return say(() => TCI18n.t("image.badname"), true);
    const images = all();
    images[name] = { w: shown.w, h: shown.h, tw: shown.tw, th: shown.th, planes: shown.planes, b64: toB64(shown.data) };
    if (!keep(images)) return say(() => TCI18n.t("image.nospace"), true);
    listed();
    snippet(name, images[name]);
    say(() => TCI18n.t("image.added", name));
  }

  function blobsFor(source, carried = []) {
    const images = all(), out = [], seen = new Set();
    for (const m of source.matchAll(/data\s*\(\s*["']([A-Za-z0-9_.-]{1,32})["']\s*\)/g)) {
      const name = m[1];
      if (seen.has(name)) continue;
      seen.add(name);
      const mine = carried.find(b => b.name === name);
      if (mine) out.push(mine); else if (images[name]) out.push({ name, bytes: fromB64(images[name].b64) });
    }
    return out;
  }
  const blobsForTyped = (source, carried = []) => {
    const stored = blobsFor(source), names = new Set(stored.map(b => b.name));
    return [...stored, ...blobsFor(source, carried).filter(b => !names.has(b.name))];
  };

  function bind(exports, helpers) {
    exp = exports; io = helpers;
    const file = $("image-file");
    file.addEventListener("change", () => { const f = file.files[0]; file.value = ""; if (f) pick(f); });
    for (const id of ["image-w", "image-h", "image-fit", "image-method", "image-bayer", "image-contrast", "image-gamma", "image-invert", "image-trans", "image-tw", "image-th", "image-gc", "image-gr"])
      $(id).addEventListener("input", refresh);
    $("image-add").addEventListener("click", add);
    $("image-insert").addEventListener("click", () => {
      const name = nameOf(), r = all()[name], box = $("game-code");
      if (!r) return say(() => TCI18n.t("image.addfirst"), true);
      const at = box.selectionStart ?? box.value.length, text = line(name, r) + "\n";
      box.value = box.value.slice(0, at) + text + box.value.slice(at); box.focus();
    });
    $("image-copy").addEventListener("click", async () => {
      const t = $("image-snippet"); t.select();
      try { await navigator.clipboard.writeText(t.value); say(() => TCI18n.t("image.copied")); } catch { say(() => TCI18n.t("image.manual"), false); }
    });
    listed();
  }
  return { bind, blobsFor, blobsForTyped, stored: all };
})();
