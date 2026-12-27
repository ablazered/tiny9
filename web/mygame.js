"use strict";
const TCMyGame = (() => {
  const enc = new TextEncoder();
  const PUT_FAILED = -9, TOO_NEW = -2, URL_MAX = 64000, NAME_MAX = 64, ID_MAX = 32, AUTO_KEY = "tc-autogame-v1", DRAFT_KEY = "tc-draft-v1", TYPE_DATA = 3;
  const $ = id => document.getElementById(id);
  const EXAMPLE = "-- name: Smallest Lua game\n-- id: smallest-lua-game\n-- how: Catch the falling dots\n-- controls: left/right=move\nx, score, d = 200, 0, {x = 100, y = 0}\nfunction _update()\n  x = mid(12, x + (btn(1) and 4 or 0) - (btn(0) and 4 or 0), SCREEN_W - 12)\n  d.y += 3\n  if d.y > SCREEN_H - 16 then\n    if abs(d.x - x) < 16 then score += 1 sfx(\"coin\") end\n    d = {x = rnd(SCREEN_W), y = 0}\n  end\nend\nfunction _draw()\n  cls(0) circfill(d.x, d.y, 6, 7) rectfill(x - 12, SCREEN_H - 16, x + 12, SCREEN_H - 8, 7)\n  print(\"score \" .. score, 4, 4, 7)\nend\n";
  let host = null, last = null, statusFn = () => "";

  const FORBIDDEN_NAME = /[\u0000-\u001f\u007f-\u009f\u061c\u200e\u200f\u2028-\u202e\u2066-\u2069\ufeff\ufffe\uffff]/g;
  const clip = (text, max) => { let out = ""; for (const ch of text) { if (enc.encode(out + ch).length > max) break; out += ch; } return out; };
  function metaOf(source) {
    const found = {};
    for (const line of source.split(/\r\n|\r|\n/).slice(0, 20)) {
      const m = /^\s*--\s*(id|name)\s*:\s*(.*?)\s*$/i.exec(line);
      if (m) found[m[1].toLowerCase()] ??= m[2];
      else if (line.trim() && !line.trim().startsWith("--")) break;
    }
    const hash = TCCart.crc32(enc.encode(source)).toString(16).padStart(8, "0");
    const id = (found.id ?? "").toLowerCase().replace(/[^a-z0-9_-]+/g, "-").replace(/^-+|-+$/g, "").slice(0, ID_MAX);
    const name = clip((found.name ?? "").replace(FORBIDDEN_NAME, "").trim(), NAME_MAX);
    return { id: id || "my-" + hash, auto: !id, name: name || (id ? id : TCI18n.t("game.default.name", hash.slice(0, 4))), type: TCCart.TYPE_LUA, source, bytes: null, version: 0 };
  }
  const refusal = r => r.code === TOO_NEW ? t("game.toonew") : t("game.notinstalled", r.message);
  async function candidateOf(bytes) {
    const info = await TCCart.readCart(bytes);
    return { id: info.id, name: info.name, auto: false, type: info.type, version: info.version, minEngine: TCCart.parse(bytes).minEngine, source: info.blobs.length ? null : info.source, bytes };   // A cart with blobs is installed unchanged, because repacking the Lua source would drop the blob data.
  }

  async function blobsOf(c, cur) {
    const prev = cur ? (await TCCart.readCart(host.cartBytes(cur.key)))?.blobs ?? [] : [];
    return TCImage.blobsForTyped(c.source, prev);
  }
  async function buildCart(c) {
    const key = "p/" + c.id, cur = host.entries().find(e => e.key === key) ?? host.entries().find(e => e.key === c.id && e.type !== TYPE_DATA), blobs = await blobsOf(c, cur);
    let cart = await TCCart.packLua(c.id, c.name, c.source, cur ? cur.version : 0, blobs, c.minEngine);
    const have = host.cartBytes(key);
    if (cur && !(have && have.length === cart.length && have.every((b, i) => b === cart[i]))) cart = await TCCart.packLua(c.id, c.name, c.source, cur.version + 1, blobs, c.minEngine);
    return cart;
  }

  function status(text, bad = false, code = null) {
    const s = $("game-status");
    statusFn = typeof text === "string" ? () => text : text;
    TCI18n.text(s, statusFn); s.dataset.bad = bad ? "1" : "";
    if (code === null) delete s.dataset.code; else s.dataset.code = code;
  }
  const t = TCI18n.t;

  function programFor(cart) {
    const info = TCCart.parse(cart);
    if (info.type !== TYPE_DATA) return null;
    const e = host.entries().find(x => x.type !== TYPE_DATA && (x.key === "p/" + info.target || x.key === info.target)), bytes = e && host.cartBytes(e.key);
    return bytes ? { id: info.target, bytes } : null;
  }
  // A user file for an emulator (record 0x0A) is not checked: the emulator takes minutes to run in the interpreter of the check.
  const isUserFile = cart => { const c = TCCart.parse(cart); return c.type === TYPE_DATA && c.tlvs.some(r => r.tag === 0x0A); };
  // On a phone the console and the report are on different screens: show the one that matters.
  const small = () => !$("app").classList.contains("side");
  async function verified(cart) {
    if (small()) document.activeElement?.blur();
    const shown = checkAndLaunch(cart);
    if (small() && !$("game-check").hidden) $("game-check").scrollIntoView({ block: "center" });
    const ok = await shown;
    if (small()) { if (ok) scrollTo({ top: 0, behavior: "smooth" }); else $("game-check").scrollIntoView({ block: "center" }); }
    return ok;
  }
  async function checkAndLaunch(cart) {
    if (isUserFile(cart)) { TCCheck.hide(); await host.launch(cart); return true; }
    if (TCDebug.on) { TCCheck.skipped(); await host.launch(cart); return true; }
    if (!await TCCheck.verify(cart, host.board(), programFor(cart), () => host.launch(cart))) return false;
    await host.launch(cart);
    return true;
  }

  async function received(keys) {
    for (const key of keys) {
      const cart = host.cartBytes(key), entry = host.entries().find(e => e.key === key);
      if (!cart || !entry) continue;
      TCCheck.hide();
      if (TCDebug.on) TCCheck.skipped();
      else await TCCheck.verify(cart, host.board(), programFor(cart), null, () => t("check.received", entry.name));
    }
  }

  async function installAndLaunch(cart, c, origin) {
    const r = await host.install(cart, origin);
    if (r.code < 0 && r.code !== PUT_FAILED) { status(() => refusal(r), true, r.code); return false; }
    last = { id: c.id, cart };
    TCGamePanel.remember(c.id, c.source);
    TCGamePanel.clear();
    const launched = await verified(cart);
    const id = c.type === TYPE_DATA ? TCCart.parse(cart).target + "/" + c.name : c.id;
    status(() => t("game.done", t(launched ? "game.started" : "game.installed"), c.name, id, TCI18n.size(cart.length)) + (launched ? "" : ". " + t("check.held")) + (r.code === PUT_FAILED ? t("game.notstored") : ""), false, r.code);
    return true;
  }
  async function installCandidate(c, origin, replace) {
    if (c.source !== null) {
      const prev = localStorage.getItem(AUTO_KEY);
      const ok = await installAndLaunch(await buildCart(c), c, origin);
      if (ok && c.auto) {                                // Only the latest game without `-- id:` is kept. Otherwise repeated edits would fill the 64-cart catalog.
        if (prev && prev !== c.id) { await host.remove("p/" + prev); const said = statusFn; status(() => said() + t("game.replaced"), false, 0); }
        localStorage.setItem(AUTO_KEY, c.id);
      }
      return ok;
    }
    const cur = host.entries().find(e => e.key === "p/" + c.id);
    const cart = replace && cur && c.version <= cur.version ? await TCCart.rewrite(c.bytes, { version: cur.version + 1 }) : c.bytes;
    return installAndLaunch(cart, c, origin);
  }

  function choose(text, options) {
    return new Promise(done => {
      const box = $("game-confirm-buttons");
      TCI18n.text($("game-confirm-text"), text);
      status(() => t("game.waiting"));
      box.replaceChildren();
      const finish = value => { $("game-confirm").hidden = true; host.gate(null); done(value); };
      for (const [value, label] of options) {
        const b = Object.assign(document.createElement("button"), { type: "button", id: "game-opt-" + value });
        TCI18n.text(b, label);
        b.onclick = () => finish(value);
        box.append(b, " ");
      }
      $("game-confirm").hidden = false;
      host.gate(yes => finish(yes ? options[0][0] : options.at(-1)[0]));
    });
  }
  const ask = text => choose(text, [["yes", () => t("game.yes")], ["no", () => t("game.no")]]).then(v => v === "yes");

  const sameBytes = (a, b) => !!a && !!b && a.length === b.length && a.every((v, i) => v === b[i]);
  async function clash(c, origin) {
    if (host.autoYes?.()) return "install";
    const have = origin === "shared" ? host.entries().find(e => e.key === "p/" + c.id) : null;
    if (!have || (have.origin ?? "local") !== "local") return "install";
    const mine = host.cartBytes(have.key), same = c.source !== null ? (await TCCart.readCart(mine))?.source === c.source : sameBytes(mine, c.bytes);
    if (same) return "install";
    return choose(() => t("game.clash", have.name, have.version),
      [["replace", () => t("game.replace")], ["copy", () => t("game.copy")], ["cancel", () => t("game.cancel")]]);
  }
  function freeId(id) {
    const taken = new Set(host.entries().map(e => e.key.replace(/^p\//, "")));
    for (let n = 2; ; n++) { const next = id.slice(0, ID_MAX - String(n).length - 1) + "-" + n; if (!taken.has(next)) return next; }
  }
  async function asCopy(c) {
    const id = freeId(c.id), suffix = t("game.copysuffix"), name = clip(c.name, NAME_MAX - suffix.length) + suffix;
    return { ...c, id, name, auto: false, bytes: c.bytes && await TCCart.rewrite(c.bytes, { id, name, version: 1 }) };
  }

  async function install(c, via) {
    const origin = via === "paste" ? "local" : "shared";
    if ((via === "text" || via === "link") && !host.autoYes?.() && !await ask(() => t("game.askinstall", c.name))) return status(() => t("game.canceled"));
    const mode = await clash(c, origin);
    if (mode === "cancel") return status(() => t("game.canceled"));
    return installCandidate(mode === "copy" ? await asCopy(c) : c, origin, mode === "replace");
  }
  async function handle(found, via) {
    TCCheck.hide();
    switch (found.kind) {
      case "bad": return status(found.message, true);
      case "sound": return TCReceive.receiveFile(found.blob);
      case "builtin": { const e = host.entries().find(x => x.builtin && x.key === found.id); return e ? host.launch(host.cartBytes(e.key)) : status(() => t("host.nocart", found.id), true); }
      case "fetch": return openAddress(found.url);
      case "lua": return install(metaOf(found.source), via);
      case "cart": return install(await candidateOf(found.bytes), via);
      default: throw new Error("unknown kind " + found.kind);
    }
  }
  async function openAddress(url) {
    status(() => t("game.loading", url.slice(0, 80)));
    try { return await handle(TCPaste.detectFetched(await TCPaste.fetchAddress(url), url), "link"); }
    catch (e) { return status(e.say ?? e.message, true); }
  }
  const openText = text => { const found = TCPaste.detect(text); return handle(found, found.kind === "lua" ? "paste" : "text"); };
  async function fileCart(bytes, fileName, programId = null) {
    const m = /^(.*?)(?:\.([A-Za-z0-9]{1,8}))?$/.exec(fileName);
    if (TCCart.isCart(bytes) || (!programId && !m[2])) return null;
    const ext = (m[2] || "bin").toLowerCase();
    for (const e of host.entries().filter(x => x.type !== TYPE_DATA)) {
      const prog = TCCart.parse(host.cartBytes(e.key));
      if (!prog || (programId ? prog.id !== programId : !prog.opens.includes(ext))) continue;
      const name = clip(m[1].replace(FORBIDDEN_NAME, "").trim(), NAME_MAX) || ext;
      return TCCart.packFile(prog.id, name, ext, bytes);
    }
    return null;
  }
  async function offerFile(bytes, fileName, programId = null) {
    if (programId) {
      const made = await fileCart(bytes, fileName, programId);
      return made ? handle({ kind: "cart", bytes: made }, "file") : status(() => t("game.notinstalled", `no program ${programId}`), true, -1);
    }
    const found = TCPaste.detectFile(bytes, fileName), ext = (/\.([^./\\]+)$/.exec(fileName)?.[1] ?? "").toLowerCase();
    if (found.kind === "sound") return handle({ ...found, blob: new Blob([bytes]) }, "file");
    // Lua or cart text is read only from .lua, .txt or no extension, because the text test also accepts random bytes as Lua.
    const ours = String.fromCharCode(...bytes.subarray(0, 4)) === "TCRT" || ["", "txt", "lua"].includes(ext);
    if (ours && found.kind !== "sound") return handle(found, "file");
    TCCarts.offer(bytes, fileName);
  }
  // Only install here. The launcher finds the new game in the catalog and asks "Run now?".
  async function fileOpened(programId, bytes, name) {
    if (!programId) return;
    const made = await fileCart(bytes, name, programId);
    if (!made) return status(() => t("game.notinstalled", `no program ${programId}`), true, -1);
    const r = await host.install(made, "shared");
    if (r.code < 0 && r.code !== PUT_FAILED) return status(() => refusal(r), true, r.code);
    status(() => t("game.done", t("game.installed"), name, programId, TCI18n.size(made.length)));
  }
  const openFile = async file => offerFile(new Uint8Array(await file.arrayBuffer()), file.name);

  async function currentCart() {
    const text = $("game-code").value.replace(/^\uFEFF/, ""), running = host.programId();
    if (text.trim() && TCPaste.detect(text).kind === "lua") { const m = metaOf(text); return TCCart.packLua(m.id, m.name, text, 1, await blobsOf(m, host.entries().find(e => e.key === "p/" + m.id))); }
    if (last?.id === running) return last.cart;
    return TCGamePanel.isUserLua(running) ? host.cartBytes("p/" + running) : null;
  }
  async function copyOut(value, said) {
    const out = $("game-share-url");
    out.value = value; out.hidden = false;
    try { await navigator.clipboard.writeText(value); status(said.done); }
    catch { out.select(); status(said.manual); }
  }
  // A built-in game is on every copy of the page, so its link names it by id.
  const builtIn = () => host.entries().find(e => e.builtin && e.key === host.programId() && e.key !== "launcher");
  async function share() {
    const own = builtIn();
    if (own) { const url = TCPaste.pageUrl() + "?cart=" + encodeURIComponent(own.key); return copyOut(url, { done: () => t("game.link.done", url.length), manual: () => t("game.link.manual", url.length) }); }
    const cart = await currentCart();
    if (!cart) return status(() => t("game.nothing"), true);
    const url = TCPaste.pageUrl() + "#cart=" + TCPaste.toB64Url(cart);
    if (url.length > URL_MAX) {
      const room = Math.floor((URL_MAX - TCPaste.pageUrl().length - 6) * 3 / 4);
      return status(() => t("game.toolong", cart.length, room), true);
    }
    return copyOut(url, { done: () => t("game.link.done", url.length), manual: () => t("game.link.manual", url.length) });
  }
  async function shareText() {
    const cart = await currentCart();
    if (!cart) return status(() => t("game.nothing"), true);
    const text = TCPaste.shareText(cart);
    return copyOut(text, { done: () => t("game.text.done", text.length), manual: () => t("game.text.manual", text.length) });
  }

  // The picture tool is opened from the documentation: the address of the page with #picture.
  function picture() {
    if (location.hash !== "#picture") return;
    $("image").hidden = false; $("image").open = true;
    $("image").scrollIntoView({ block: "nearest" });
  }
  function bind(h) {
    host = h;
    TCGamePanel.bind(h);
    TCCarts.onFileOpen(fileOpened);
    const file = $("game-file");
    file.addEventListener("change", () => { const f = file.files[0]; file.value = ""; if (f) openFile(f); });
    $("game-run").addEventListener("click", () => openText($("game-code").value));
    $("game-share").addEventListener("click", share);
    $("game-share-text").addEventListener("click", shareText);
    const code = $("game-code");
    try { code.value = localStorage.getItem(DRAFT_KEY) ?? ""; } catch { }
    code.addEventListener("input", () => { try { localStorage.setItem(DRAFT_KEY, code.value); } catch (e) { console.warn("the draft is not kept: " + e.message); } });
    const help = $("add-help-btn");
    help.addEventListener("click", () => { $("add-help").hidden = !$("add-help").hidden; help.setAttribute("aria-expanded", String(!$("add-help").hidden)); });
    $("help-own").textContent = (location.protocol === "file:" ? "https://ablazered.github.io/tiny9/" : TCPaste.pageUrl()) + "#cart=VENSV…";
    const example = () => { $("add-example").hidden = !!code.value.trim(); $("game-clear").hidden = !code.value; };       // the player's own code is not replaced
    $("add-example").addEventListener("click", () => { code.value = EXAMPLE; code.scrollTop = 0; code.dispatchEvent(new Event("input")); });
    code.addEventListener("input", example); example();
    // Deleted as an edit, so that Ctrl+Z brings the text back.
    $("game-clear").addEventListener("click", () => { code.focus(); code.select(); if (!document.execCommand("delete")) { code.value = ""; code.dispatchEvent(new Event("input")); } });
    picture();
    addEventListener("hashchange", picture);
    addEventListener("hashchange", start);
  }
  async function start() {
    const params = new URLSearchParams(location.search);
    if (!$("game-confirm").hidden || !(location.hash.startsWith("#cart=") || params.has("src"))) return;
    const href = location.href;
    params.delete("src");
    history.replaceState(null, "", TCPaste.pageUrl() + (params.size ? "?" + params : ""));
    const found = TCPaste.detect(href);
    return handle(found, "link");
  }

  return { bind, start, received, offerFile, errorChanged: msg => TCGamePanel.errorChanged(msg), frame: () => TCGamePanel.frame() };
})();
