"use strict";
const TCDebug = (() => {
  const params = new URLSearchParams(location.search);
  const on = params.get("debug") === "1";
  const enc = new TextEncoder(), dec = new TextDecoder();
  const $ = id => document.getElementById(id);
  const STEPPING = /^\s*(load|run|wait|press|restore|reset|replay|profile)\b/;
  let exp = null, ctx = null, paused = false, mask = 0, lastT = 0, pendingRead = null, logBytes = new Uint8Array(0);
  let lastPresentedFrame = -2, lastRefresh = 0;
  const files = new Map(), history = [], watches = [], outputs = {};
  let hist = 0;

  const imports = () => ({
    js_con_read(namePtr) { pendingRead = files.get(ctx.cstr(namePtr)) ?? null; return pendingRead ? pendingRead.length : -1; },
    js_con_take(dst) { if (pendingRead) ctx.mem().set(pendingRead, dst); },
    js_con_write(namePtr, ptr, n, kindPtr) { offer(ctx.cstr(namePtr), ctx.mem().slice(ptr, ptr + n), ctx.cstr(kindPtr)); return 0; },
    js_con_log(dst, cap) { const k = Math.min(cap, logBytes.length); ctx.mem().set(logBytes.subarray(0, k), dst); logBytes = logBytes.slice(k); return k; },
    js_con_page(dst, cap) { const b = enc.encode(location.href.split(/[?#]/)[0]).subarray(0, cap); ctx.mem().set(b, dst); return b.length; },
  });
  const log = bytes => { if (on) { const m = new Uint8Array(logBytes.length + bytes.length); m.set(logBytes); m.set(bytes, logBytes.length); logBytes = m.length > 65536 ? m.slice(-65536) : m; } };

  function offer(name, bytes, kind) {
    outputs[kind] = { name, bytes };
    if (!on) return;
    const url = URL.createObjectURL(new Blob([bytes], { type: kind === "png" ? "image/png" : "application/octet-stream" }));
    const a = $("dbg-file");
    a.href = url; a.download = name; TCI18n.text(a, () => TCI18n.t("dbg.download", name)); a.hidden = false;
    if (kind === "png") { $("dbg-shot").src = url; $("dbg-shot").hidden = false; }
  }

  const put = text => { const b = enc.encode(text + "\0"), p = exp.con_alloc(b.length); ctx.mem().set(b, p); return p; };
  function call(fn, text) { const p = put(text), out = ctx.cstr(fn(p)); exp.con_free(p); return out; }

  // The interpreter is synchronous, so files are fetched first and kept under the name used in the command.
  async function prefetch(text) {
    for (const part of text.split(/[;\n]/)) {
      const m = /^\s*(?:load|replay)\s+(\S+)/.exec(part);
      if (!m || files.has(m[1]) || !/[./:]/.test(m[1])) continue;
      try { const r = await fetch(m[1]); if (r.ok) files.set(m[1], new Uint8Array(await r.arrayBuffer())); } catch { /* The console reports "cannot read". */ }
    }
  }
  async function command(text) {
    await prefetch(text);
    const out = call(exp.con_run, text);
    if (text.split(/[;\n]/).some(c => STEPPING.test(c))) paused = true;
    ctx.present();
    refresh(true);
    return out;
  }
  const verdict = () => ctx.cstr(exp.con_verdict());
  const say = (cmd, out) => {
    const box = $("dbg-out");
    box.textContent = (box.textContent + "> " + cmd + "\n" + out).split("\n").slice(-300).join("\n");
    box.scrollTop = box.scrollHeight;
  };
  async function typed(cmd) { if (cmd.trim()) { history.push(cmd); hist = history.length; say(cmd, await command(cmd)); } }

  const pauseLabel = () => TCI18n.text($("dbg-pause"), () => TCI18n.t(paused ? "dbg.resume" : "dbg.pause"));
  function refresh(force) {
    const now = performance.now(), frame = exp.con_frame();
    if (!on || frame < 0 || (!force && (now - lastRefresh < 250 || frame === lastPresentedFrame))) return;
    lastRefresh = now; lastPresentedFrame = frame;
    TCI18n.text($("dbg-frame"), () => TCI18n.t("dbg.frame", frame, paused));
    $("dbg-watch").textContent = watches.map(w => w + " = " + call(exp.con_probe, w).trim()).join("\n");
    if ($("dbg-text").checked) $("dbg-screen").textContent = call(exp.con_view, "");
  }

  // Returns the number of updates run by the console, or -1 when the normal clock runs the program.
  function live(t) {
    const dt = lastT ? t - lastT : 0;
    lastT = t;
    if (!on || exp.con_frame() < 0) return -1;
    return paused ? 0 : exp.con_live(Math.floor(dt), mask);
  }
  // Carts with plain Lua source and no blobs run through the console, so peek, save and other commands work on them.
  async function launchCart(cart, idBytesSet) {
    const info = await TCCart.readCart(cart);
    if (!on || !info || info.source === null || info.blobs.length) return false;
    const name = (info.id || "game") + ".lua";
    files.set(name, enc.encode(info.source));
    idBytesSet(info.id);
    paused = false;
    say("load " + name, await command("load " + name));
    paused = false;
    return true;
  }
  async function autorun(script) {
    document.title = "tiny9: running…";
    const rep = $("tiny9-report");
    rep.hidden = false; rep.dataset.state = "running";
    const out = await command(script);
    const v = verdict();
    rep.textContent = out + "\nverdict: " + v + "\n";
    rep.dataset.state = "done";
    document.title = v;
    say(script, out);
  }

  function bind(exports, context) {
    exp = exports; ctx = context;
    if (!on) return;
    exp.con_start();
    $("debug").hidden = false;
    const input = $("dbg-in");
    input.addEventListener("keydown", e => {
      if (e.key === "Enter") { const v = input.value; input.value = ""; typed(v); }
      else if (e.key === "ArrowUp" && hist > 0) { input.value = history[--hist]; e.preventDefault(); }
      else if (e.key === "ArrowDown" && hist < history.length) { input.value = history[++hist] ?? ""; e.preventDefault(); }
      e.stopPropagation();
    });
    input.addEventListener("keyup", e => e.stopPropagation());
    $("dbg-pause").addEventListener("click", () => { paused = !paused; pauseLabel(); refresh(true); });
    $("dbg-step").addEventListener("click", () => { paused = true; pauseLabel(); typed("run 1"); });
    $("dbg-save").addEventListener("click", () => typed("save quick"));
    $("dbg-restore").addEventListener("click", () => typed("restore quick"));
    $("dbg-text").addEventListener("change", () => { $("dbg-screen").hidden = !$("dbg-text").checked; refresh(true); });
    $("dbg-watch-add").addEventListener("click", () => { const w = $("dbg-watch-in").value.trim(); if (w) { watches.push(w); $("dbg-watch-in").value = ""; refresh(true); } });
    window.tiny9 = { command, verdict, frame: () => exp.con_frame(), addFile: (name, data) => files.set(name, typeof data === "string" ? enc.encode(data) : data),
      pause: () => { paused = true; }, play: () => { paused = false; }, outputs: () => outputs };
  }
  return { on, run: params.get("run"), autoYes: () => on && params.has("run"), imports, bind, log, live, launchCart, autorun, refresh,
    exports: () => exp,
    setMask: m => { mask = m; }, release: () => { if (on && exp) exp.con_detach(); } };
})();
