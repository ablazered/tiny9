// The automatic check of a game before it is played, run in a Worker with its own copy of the engine.
"use strict";
const TCCheck = (() => {
  const MAX_SHOWN = 14;
  const limit = { ms: 30000 };
  const $ = id => document.getElementById(id);
  const ASK = "Please fix these problems and send me the whole game file again.";      // English in every UI language: the text is pasted to an AI model
  const REPORT_TIMEOUT = s => `the check did not finish in ${s} s: the game is far too slow or stuck in an endless loop`;
  const t = TCI18n.t;

  // Page imports are stubs, except the cartridge store. chk_run reads stdout as the engine log.
  function workerMain() {
    const dec = new TextDecoder(), enc = new TextEncoder();
    self.onmessage = async ({ data: { module, file, profile, program, instruments, boardJson } }) => {
      let exp = null, log = new Uint8Array(0);
      const { mem, cstr } = heap(() => exp), dv = () => new DataView(exp.memory.buffer);
      const wasi = {
        fd_write(_fd, iov, n, pnw) {
          let total = 0;
          for (let i = 0; i < n; i++) {
            const p = dv().getUint32(iov + i * 8, true), l = dv().getUint32(iov + i * 8 + 4, true), more = new Uint8Array(log.length + l);
            more.set(log); more.set(mem().subarray(p, p + l), log.length); log = more; total += l;
          }
          dv().setUint32(pnw, total, true);
          return 0;
        },
        clock_time_get(id, _prec, out) { dv().setBigUint64(out, BigInt(Math.round((id === 0 ? Date.now() : performance.now()) * 1e6)), true); return 0; },
        random_get(p, n) { crypto.getRandomValues(mem().subarray(p, p + n)); return 0; },
        proc_exit(code) { throw new Error("exit(" + code + ")"); },
        environ_sizes_get(pc, ps) { dv().setUint32(pc, 0, true); dv().setUint32(ps, 0, true); return 0; },
        args_sizes_get(pc, ps) { return wasi.environ_sizes_get(pc, ps); },
        environ_get() { return 0; }, args_get() { return 0; }, fd_close() { return 0; }, fd_seek() { return 70; }, fd_prestat_get() { return 8; }, fd_prestat_dir_name() { return 8; },
        fd_fdstat_get(_fd, out) { mem().fill(0, out, out + 24); mem()[out] = 2; return 0; },
      };
      const env = {};
      for (const i of WebAssembly.Module.imports(module)) if (i.module === "env" && i.kind === "function") env[i.name] = i.name.endsWith("_load") || i.name === "js_con_read" ? () => -1 : () => 0;
      const HDR_MAX = 1280 + 12007, rows = program ? [["p/" + program.id, program.bytes]] : [];
      if (file[5] === 3) {                                                                                       // Type 3 is a data cart. The cart is stored so that data_read("") can read the body. The Worker has no cartfmt.js to parse the header.
        const name = dec.decode(file.subarray(25, 25 + file[24])), tAt = 25 + file[24], target = dec.decode(file.subarray(tAt + 1, tAt + 1 + file[tAt]));
        rows.push([`d/${target}/${name}`, file]);
      }
      env.js_store_count = () => rows.length;
      env.js_store_item = (i, keyp, hdrp, outp) => {
        const [key, bytes] = rows[i], k = enc.encode(key), hl = Math.min(bytes[10] | bytes[11] << 8, HDR_MAX);
        mem().set(k, keyp); mem()[keyp + k.length] = 0; mem().set(bytes.subarray(0, hl), hdrp);
        new Uint32Array(exp.memory.buffer, outp, 3).set([1, hl, bytes.length]);
        return 0;
      };
      env.js_store_read = (keyp, dst, cap) => { const row = rows.find(r => r[0] === cstr(keyp)); if (!row || row[1].length > cap) return -1; mem().set(row[1], dst); return row[1].length; };
      env.js_store_read_at = (keyp, off, dst, len) => { const key = cstr(keyp), row = key === "instruments" && instruments ? [key, instruments] : rows.find(r => r[0] === key); if (!row || off > row[1].length || len > row[1].length - off) return -1; mem().set(row[1].subarray(off, off + len), dst); return len; };
      env.js_save_load = (_id, ptr, len) => mem().fill(0, ptr, ptr + len);
      env.js_con_log = (dst, cap) => { const k = Math.min(cap, log.length); mem().set(log.subarray(0, k), dst); log = log.slice(k); return k; };
      try {
        exp = (await WebAssembly.instantiate(module, { wasi_snapshot_preview1: new Proxy(wasi, { get: (o, k) => o[k] || (() => 52) }), env })).exports ?? null;
        if (!exp) throw new Error("no exports");
      } catch (e) { postMessage({ error: String(e) }); return; }
      try {
        exp._initialize();
        const put = text => { const b = enc.encode(text + "\0"), p = exp.chk_alloc(b.length); mem().set(b, p); return p; };
        if (boardJson) {
          const jb = enc.encode(boardJson), jp = exp.board_user_alloc(jb.length);
          mem().set(jb, jp);
          exp.board_user_json(jp, jb.length, 0);
        }
        const at = exp.chk_alloc(file.length + 1), pp = put(profile);
        mem().set(file, at);
        const t0 = performance.now(), out = cstr(exp.chk_run(at, file.length, pp));
        postMessage({ text: out, problems: exp.chk_problems(), warnings: exp.chk_warnings(), ms: performance.now() - t0 });
      } catch (e) { postMessage({ crash: String(e) }); }
    };
  }

  let modulePromise = null, bytes = null, job = 0, current = null, last = null;
  let boardJson = () => null;
  const bind = (wasmBytes, getBoardJson) => { bytes = wasmBytes; if (getBoardJson) boardJson = getBoardJson; };
  const compiled = () => modulePromise ??= WebAssembly.compile(bytes);
  const cancel = () => current?.finish({ error: "canceled" });
  async function run(file, profile, program) {
    cancel();
    let module, worker, url;
    try {
      module = await compiled();
      url = URL.createObjectURL(new Blob(["const heap = " + TCUtil.heap + ";(" + workerMain + ")()"], { type: "text/javascript" }));
      worker = new Worker(url);
    } catch (e) { return { error: String(e) }; }
    return new Promise(done => {
      const slot = current = { finish: v => { if (current === slot) current = null; clearTimeout(timer); worker.terminate(); URL.revokeObjectURL(url); done(v); } };
      const timer = setTimeout(() => slot.finish({ timeout: true }), limit.ms);
      worker.onmessage = e => slot.finish(e.data);
      worker.onerror = e => slot.finish({ error: e.message || "worker error" });
      worker.postMessage({ module, file, profile, program, instruments: TCCarts.bytes("instruments"), boardJson: boardJson() });
    });
  }

  const reportOf = (v, why) => v.text ?? `Tiny9 check of my game:\nRESULT: FAIL\nPROBLEMS (fix these first):\n  - ${why}\n`;
  const issuesOf = text => text.split("\n").slice(2).join("\n").trim();
  async function copy(text) {
    const out = $("game-check-text"), st = $("game-check-status");
    out.value = text;
    try { await navigator.clipboard.writeText(text); TCI18n.text(st, () => t("copied")); }
    catch { out.hidden = false; out.select(); const ok = document.execCommand("copy"); TCI18n.text(st, () => t(ok ? "copied" : "copy.manual")); }
  }
  function show(headline, kind, list, ms) {
    $("game-check").hidden = false; $("game-check").dataset.state = kind;
    TCI18n.text($("game-check-head"), headline);
    TCI18n.text($("game-check-time"), ms === null ? null : () => t("check.time", (ms / 1000).toFixed(1)));
    const lines = list ? list.split("\n") : [];
    $("game-check-list").textContent = lines.slice(0, MAX_SHOWN).join("\n") + (lines.length > MAX_SHOWN ? "\n…" : "");
    $("game-check-list").hidden = !list;
    TCI18n.text($("game-check-play"), () => t("check.play")); TCI18n.text($("game-check-copy"), () => t("check.copy"));
    $("game-check-play").hidden = true; $("game-check-copy").hidden = true; $("game-check-text").hidden = true; TCI18n.text($("game-check-status"), null);
  }
  const hide = () => { cancel(); job++; $("game-check").hidden = true; $("game-check-from").hidden = true; delete $("game-check").dataset.state; };

  // Returns true if the caller should launch the game, false if the verdict blocks the launch. play is null if launching is impossible here.
  async function verify(file, profile, program, play, from = null) {
    const mine = ++job;
    $("game-check-from").hidden = !from;
    TCI18n.text($("game-check-from"), from);
    show(() => t("check.running"), "running", "", null);
    const t0 = performance.now(), v = await run(file, profile, program);
    if (mine !== job) return true;
    const spent = v.ms ?? performance.now() - t0;
    last = v;
    if (v.error) {
      show(() => t("check.noworker", v.error), "skipped", "", null);
      return true;
    }
    const why = v.timeout ? REPORT_TIMEOUT(limit.ms / 1000) : v.crash ? "the engine stopped while running the game: " + v.crash : "";
    const text = reportOf(v, why), ask = "\n" + ASK + "\n";
    const hold = !!why || v.problems > 0;
    if (!hold && v.warnings === 0) { show(() => t("check.ready"), "ok", "", spent); return true; }
    show(hold ? () => t("check.problems", why ? 1 : v.problems) : () => t("check.notes", v.warnings), hold ? "bad" : "notes", issuesOf(text), spent);
    $("game-check-copy").hidden = false;
    $("game-check-copy").onclick = () => copy(text + ask);
    if (hold && play) {
      $("game-check-play").hidden = false;
      $("game-check-play").onclick = () => { $("game-check-play").hidden = true; play(); };
    }
    return !hold;
  }
  const skipped = () => { job++; show(() => t("check.debug"), "skipped", "", null); };
  return { bind, verify, skipped, hide, limit, last: () => last };
})();
