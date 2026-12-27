"use strict";
(async () => {
  const params = new URLSearchParams(location.search);
  const embed = params.get("embed") === "1";
  const ghUser = location.hostname.endsWith(".github.io") ? location.hostname.slice(0, -".github.io".length) : "";
  const repo = ghUser ? "https://github.com/" + ghUser + "/" + (location.pathname.split("/")[1] || "tiny9") : "https://github.com/ablazered/tiny9";
  for (const a of document.querySelectorAll(".repo")) a.href = repo;
  for (const a of document.querySelectorAll(".repo-doc")) a.href = repo + "/blob/main/" + a.dataset.path;
  const aiPrompt = document.getElementById("ai-prompt"), aiCopy = document.getElementById("ai-copy");
  TCIdeas.bind(repo.replace("//github.com/", "//raw.githubusercontent.com/") + "/main/ai/skill/make-tiny9-game/SKILL.md");
  const copyLabel = () => { const text = TCI18n.t(aiCopy.classList.contains("ok") ? "copied" : "ai.copy"); aiCopy.title = text; aiCopy.setAttribute("aria-label", text); };
  copyLabel();
  TCI18n.onChange(copyLabel);
  aiCopy.addEventListener("click", async () => {
    let done = true;
    try { await navigator.clipboard.writeText(aiPrompt.textContent); }
    catch { getSelection().selectAllChildren(aiPrompt); done = document.execCommand("copy"); }
    if (!done) return;                                     // the text stays selected
    aiCopy.classList.add("ok"); copyLabel();
    setTimeout(() => { aiCopy.classList.remove("ok"); copyLabel(); }, 2000);
  });
  let W = 400, H = 240;
  const SAVE_KEY = "tc-save-v1", AUDIO_RATE = 22050, SP_BUFFER = 2048, HIB_EVERY_MS = 5000;
  let INK = 0xff1c1c1e, PAPER = 0xffeceeee;

  TCBoot.starting();
  await TCCarts.load();

  // The engine needs tail calls (wasm3) and exception handling (Lua errors).
  const FEATURES = { "tail calls": [0, 97, 115, 109, 1, 0, 0, 0, 1, 4, 1, 96, 0, 0, 3, 2, 1, 0, 10, 6, 1, 4, 0, 18, 0, 11],
    "exception handling": [0, 97, 115, 109, 1, 0, 0, 0, 1, 4, 1, 96, 0, 0, 3, 2, 1, 0, 10, 7, 1, 5, 0, 6, 64, 11, 11] };
  const missing = Object.keys(FEATURES).filter(k => !WebAssembly.validate(new Uint8Array(FEATURES[k])));
  if (missing.length) throw new Error(TCI18n.t("host.nofeatures", missing.join(", ")));
  const bytes = await TCUtil.inflateRaw(TCBoot.files.engine.get("wasm"));
  TCCheck.bind(bytes, () => (userJson && exp.board_index() >= catalogCount ? userJson : null));
  let exp = null;
  const { mem, cstr } = TCUtil.heap(() => exp);

  const text = new TextDecoder();
  let pending = "";
  const wasi = {
    fd_write(fd, iov, n, pnw) {
      const dv = new DataView(exp.memory.buffer);
      let total = 0;
      for (let i = 0; i < n; i++) {
        const p = dv.getUint32(iov + i * 8, true), l = dv.getUint32(iov + i * 8 + 4, true);
        TCDebug.log(mem().slice(p, p + l));
        pending += text.decode(mem().subarray(p, p + l), { stream: true });
        total += l;
      }
      const lines = pending.split("\n");
      pending = lines.pop();
      for (const l of lines) console.log(l);
      dv.setUint32(pnw, total, true);
      return 0;
    },
    clock_time_get(id, _prec, out) {
      const ms = id === 0 ? Date.now() : performance.now();
      new DataView(exp.memory.buffer).setBigUint64(out, BigInt(Math.round(ms * 1e6)), true);
      return 0;
    },
    random_get(p, n) { crypto.getRandomValues(mem().subarray(p, p + n)); return 0; },
    proc_exit(code) { throw new Error("program called exit(" + code + ")"); },
    environ_sizes_get(pc, ps) { const dv = new DataView(exp.memory.buffer); dv.setUint32(pc, 0, true); dv.setUint32(ps, 0, true); return 0; },
    args_sizes_get(pc, ps) { return wasi.environ_sizes_get(pc, ps); },
    environ_get() { return 0; },
    args_get() { return 0; },
    fd_fdstat_get(_fd, out) { mem().fill(0, out, out + 24); mem()[out] = 2; return 0; },
    fd_close() { return 0; },
    fd_seek() { return 70; },
    fd_prestat_get() { return 8; },
    fd_prestat_dir_name() { return 8; },
  };

  const saveKey = idp => { const id = cstr(idp); return id ? SAVE_KEY + ":" + id : SAVE_KEY; };
  const { settings } = TCUtil;
  const setting = (key, max) => { const v = settings()[key]; return Number.isInteger(v) && v >= 0 && v <= max ? v : -1; };
  const rgba = c => (0xff000000 | (c & 0xff) << 16 | (c >> 8 & 0xff) << 8 | c >> 16 & 0xff) >>> 0;
  function storeSetting(key, v) {
    if (!TCUtil.storeSetting(key, v)) console.warn("settings not stored");
  }
  const imports = { wasi_snapshot_preview1: new Proxy(wasi, { get: (t, k) => t[k] || (() => 52) }), env: {
    js_save_load(idp, ptr, len) {
      const dst = mem().subarray(ptr, ptr + len);
      dst.fill(0);
      const s = localStorage.getItem(saveKey(idp));
      if (!s) return;
      const raw = TCUtil.fromB64(s);
      dst.set(raw.subarray(0, len));
    },
    js_save_store(idp, ptr, len) {
      const img = mem().subarray(ptr, ptr + len);
      let end = img.length;
      while (end > 0 && img[end - 1] === 0) end--;
      try { localStorage.setItem(saveKey(idp), TCUtil.toB64(img.subarray(0, end))); }
      catch (e) { console.warn("save not stored:", e.name); }     // QuotaExceededError must not unwind through wasm frames
    },
    js_volume_load() { return setting("volume", 10); },
    js_volume_store(v) { storeSetting("volume", v); },
    js_setting_load(keyp, max) {
      const key = cstr(keyp), v = setting(key, max);
      return key === "lang" && v < 0 ? TCI18n.consoleIndex(navigator.language) : v;
    },
    js_setting_store(keyp, v) { storeSetting(cstr(keyp), v); },
    js_chip_load() { return setting("chip", 2); },           // chip speed: 0 off, 1 show, 2 enforce
    js_chip_store(m) { storeSetting("chip", m); },
    js_menu_hint() { return 1; },
    js_invert_load() { return setting("invert", 1); },
    js_invert_store(on) { storeSetting("invert", on); },
    ...TCNative.imports(),
    ...TCCarts.imports(),
    ...TCDebug.imports(),
  } };
  exp = (await WebAssembly.instantiate(bytes, imports)).instance.exports;
  exp._initialize();
  TCNative.bind(exp);
  TCDebug.bind(exp, { cstr, mem, present: () => present() });
  const readBoards = () => Array.from({ length: exp.board_count() }, (_, i) => ({ id: cstr(exp.board_id(i)), name: cstr(exp.board_name(i)) }));
  let boards = readBoards(), boardNote = "";
  const catalogCount = boards.length;
  const encoder = new TextEncoder();
  let userJson = null;
  function loadBoardJson(text, id) {
    const bytes = encoder.encode(text), at = exp.board_user_alloc(bytes.length), idp = id ? cstr_in(id) : 0;
    mem().set(bytes, at);
    const i = exp.board_user_json(at, bytes.length, idp);
    if (i < 0) throw new Error(cstr(exp.board_user_error()));
    userJson = text;
    boards = readBoards();
    return i;
  }
  function cstr_in(text) { const b = encoder.encode(text + "\0"), p = exp.board_user_alloc(b.length); mem().set(b, p); return p; }
  const boardNum = (i, what) => exp.board_num(i, what);
  const KIB = n => Math.round(n / 1024) >= 1024 ? TCI18n.decimal(Math.round(n / 1048576 * 10) / 10) + " " + TCI18n.t("unit.mb") : Math.round(n / 1024) + " " + TCI18n.t("unit.kb");
  const stored = settings().board, startBoard = boards.findIndex(b => b.id === stored);
  if (startBoard >= 0) exp.board_select(startBoard);
  const boardParam = params.get("board");             // ?board=<catalog id> or ?board=<board JSON address> applies to this visit only.
  if (boardParam) {
    const known = boards.findIndex(b => b.id === boardParam);
    try {
      if (known >= 0) exp.board_select(known);
      else { const r = await fetch(boardParam); if (!r.ok) throw new Error("HTTP " + r.status); exp.board_select(loadBoardJson(await r.text(), null)); }
    } catch (e) { boardNote = TCI18n.t("host.board.bad", boardParam, e.message); }
  }
  function boardLook() {
    const i = exp.board_index();
    W = boardNum(i, 0); H = boardNum(i, 1); INK = rgba(boardNum(i, 3)); PAPER = rgba(boardNum(i, 4));
    document.getElementById("device").dataset.board = boards[i].id;
    return i;
  }
  boardLook();
  TCCarts.bind(exp);
  if (params.get("shell") === "c" || params.get("shell") === "lua") exp.shell_force(params.get("shell") === "c" ? 1 : 0);
  const shell = TCBoot.files.engine.get("launcher");
  const shellAt = exp.shell_alloc(shell.length);        // memory may grow here: take the view after the call
  mem().set(shell, shellAt);
  let shown = null;
  function lastError() {
    const p = exp.error_text();
    return p ? cstr(p) : null;
  }
  function reportError() {
    const msg = lastError();
    if (msg !== shown && msg) console.error(msg);
    if (msg !== shown) TCMyGame.errorChanged(msg);
    shown = msg;
  }
  // The returned block is valid until the next call.
  function stage(data) {
    const at = exp.prog_alloc(data.length);
    if (!at) throw new Error(TCI18n.t("host.nomemory", data.length));
    mem().set(data, at);
    shown = null;
    return at;
  }
  function bootProgram(kind, data, id) {
    const at = stage(data);
    setProgramId(id);
    (kind === "lua" ? exp.boot_lua : exp.boot_wasm)(at, data.length);
    reportError();
  }
  const programId = () => cstr(exp.program_id());
  function setProgramId(id) {
    const idBytes = new TextEncoder().encode(id).subarray(0, 63);
    mem().set(idBytes, exp.id_buf());
    mem()[exp.id_buf() + idBytes.length] = 0;
    exp.set_id();
  }
  async function launch(cart) {
    TCDebug.release();
    if (await TCDebug.launchCart(cart, setProgramId)) { shown = null; reportError(); return; }
    const info = TCCart.parse(cart), ranged = info && info.flags & 64 && info.type === 3;     // Ranged data cart (docs/cart.md): the engine gets the header only and reads the body in ranges from the store.
    exp.boot_cart(stage(ranged ? cart.subarray(0, info.headerLen) : cart), ranged ? info.headerLen : cart.length); reportError();
  }
  function bootShell() { TCDebug.release(); exp.boot_shell(); reportError(); }
  TCImage.bind(exp, { mem, cstr });
  TCMyGame.bind({ programId, errorText: lastError, errorDetail: () => { const p = exp.error_detail(); return p ? cstr(p) : null; },
    entries: () => TCCarts.entries(), cartBytes: key => TCCarts.bytes(key), install: (bytes, origin) => TCCarts.install(bytes, origin), remove: key => TCCarts.remove(key),
    chip: () => chipNow(), gate: f => TCInput.gate(f),
    launch, board: () => boards[exp.board_index()].id, boardJson: () => (exp.board_index() >= catalogCount ? userJson : null),
    autoYes: TCDebug.autoYes });                               // ?debug=1&run=...: the page installs what the link carries without asking
  if (TCDebug.on) exp.tones_debug(1);                         // The settings row "Real colors" is for debugging only.
  TCReceive.bind(exp, { programId, bootShell, note: text => showNote(text) });
  // Hibernation restores the engine memory instead of a new start. The engine clock continues from the last value passed to the engine.
  let clockOffset = 0, lastNow = 0, frames = 0;
  const boardId = () => boards[exp.board_index()].id;
  // Embeds keep no snapshot: the store has one slot per origin, so embeds overwrite each other. Without TCHib.start, save and restore do nothing.
  if (!embed) await TCHib.start(exp, () => TCDebug.on || !TCNative.hibernatable() || exp.board_index() >= catalogCount);
  let missingCart = null;
  let woke = await TCHib.restore(boardId());
  const nativeLost = woke && woke.native && !TCNative.restore(woke.native);
  if (nativeLost) woke = null;
  const lostNote = nativeLost || (!embed && !woke && TCHib.wasLost());
  // Set up the screen before the first program starts: the ?debug=1 console draws a picture inside launch().
  const canvas = document.getElementById("screen");
  const ctx = canvas.getContext("2d");
  let img, px;
  function resizeCanvas() {
    canvas.width = W; canvas.height = H;
    canvas.style.background = "#" + (boardNum(exp.board_index(), 4) | 0x1000000).toString(16).slice(1);
    img = ctx.createImageData(W, H);
    px = new Uint32Array(img.data.buffer);
    TCDevice.setScreen(W, H);
  }
  resizeCanvas();
  // "colors" setting: 0 = the board colors, 1 and up = presets of boards/colors.json. A 1-bit panel device always shows the board colors.
  let shownInk = -1, shownPaper = -1;
  const colorsSel = document.getElementById("colors-select");

  if (woke) { clockOffset = woke.lastNow - Math.floor(performance.now()); shown = null; }
  else if (!params.has("cart")) bootShell();
  else {
    const cart = TCCarts.bytes(params.get("cart"));
    if (cart) await launch(cart);
    else { bootShell(); missingCart = params.get("cart"); }
  }

  const followConsole = TCI18n.follow(exp);              // This call comes after the start of the first program, so the console has read the language setting.

  let savedAt = 0;
  let lastSave = Promise.resolve(false);
  let forgotten = false;
  const hibernate = force => { if (frames && (force === true || (frames !== savedAt && !forgotten))) { savedAt = frames; lastSave = TCHib.save(boardId(), lastNow); } return lastSave; };
  function colorsList() {
    const lang = TCI18n.lang() === "ru" ? 1 : 0, cur = exp.colors_get();
    colorsSel.replaceChildren(...Array.from({ length: exp.color_count() }, (_, i) => new Option(cstr(exp.color_name(i, lang)), i, false, i === cur)));
  }
  colorsList();
  TCI18n.onChange(colorsList);
  colorsSel.addEventListener("change", () => exp.colors_set(+colorsSel.value));
  // Dithering: "Picture" in the menu of the console. It is gray while the program has drawn nothing with colors, and a change in the menu is shown here too.
  const picSel = document.getElementById("pic-select"), picLabel = document.getElementById("pic-label");
  let picSeen = -1;
  function picShow() {
    const off = picSeen < 0;
    picSel.disabled = off; picLabel.classList.toggle("off", off); picLabel.title = off ? TCI18n.t("pic.none.why") : "";
    picSel.options[0].hidden = !off; picSel.value = picSeen;
  }
  function picList() {
    picSel.replaceChildren(new Option(TCI18n.t("pic.none"), -1), ...Array.from({ length: exp.pic_count() }, (_, i) => new Option(cstr(exp.pic_name(i)), i)));
    picShow();
  }
  picList();
  TCI18n.onChange(picList);
  picSel.addEventListener("change", () => exp.pic_set(+picSel.value));
  function followPicture() {
    const now = exp.pic_get();
    if (now === picSeen) return;
    picSeen = now; picShow();
  }
  function present() {
    const sel = exp.colors_get(), ink = exp.color_entry(sel, 0), paper = exp.color_entry(sel, 1);
    if (ink !== shownInk || paper !== shownPaper) {
      shownInk = ink; shownPaper = paper; INK = rgba(ink); PAPER = rgba(paper);
      canvas.style.background = "#" + (paper | 0x1000000).toString(16).slice(1);
      if (+colorsSel.value !== sel) colorsSel.value = sel;
    }
    const src = new Uint8Array(exp.memory.buffer, exp.screen(), W * H / 8);
    for (let y = 0, o = 0; y < H; y++)
      for (let xb = 0; xb < W / 8; xb++) {
        const v = src[y * (W / 8) + xb];
        for (let b = 7; b >= 0; b--) px[o++] = (v >> b) & 1 ? INK : PAPER;
      }
    const tones = exp.tones();
    if (tones) { const t = new Uint32Array(exp.memory.buffer, tones, W * H); for (let i = 0; i < t.length; i++) if (t[i]) px[i] = t[i]; }
    ctx.putImageData(img, 0, 0);
    TCScale.show(img);
  }

  // MENU is a bit outside the game button mask. The engine core opens the system menu on this bit.
  TCInput.start({ setButtons: m => { TCDebug.setMask(m); exp.set_buttons(m); }, audio: () => startAudio(), screenTap: () => showNote(() => TCI18n.t("note.buttons"), 4000) });

  let heardEnd = 0, actx = null;
  let frac = 0, carry = 0;
  function pull(n) {
    const p = exp.audio_pull(n);
    return new Int16Array(exp.memory.buffer, p, n);
  }
  function fillAudio(out) {
    const ratio = AUDIO_RATE / actx.sampleRate;
    const n = out.length;
    const adv = Math.floor(frac + n * ratio);
    const need = Math.max(Math.floor(frac + (n - 1) * ratio) + 1, adv);
    const src = pull(need);
    const at = i => (i === 0 ? carry : src[i - 1]) / 32768;
    for (let i = 0; i < n; i++) {
      const pos = frac + i * ratio, k = Math.floor(pos), t = pos - k;
      out[i] = at(k) * (1 - t) + at(k + 1) * t;
    }
    carry = at(adv) * 32768;
    frac = frac + n * ratio - adv;
  }
  // Milliseconds from the sound heard at time t to the end of the last rendered block. t uses the performance.now timebase.
  function setAudioLatency(t) {
    if (!actx || !heardEnd) return;
    const o = actx.getOutputTimestamp(), at = o.contextTime > 0 ? o.contextTime + (t - o.performanceTime) / 1000 : actx.currentTime - (actx.outputLatency || actx.baseLatency || 0);
    exp.set_audio_latency(Math.max(0, Math.round(1000 * (heardEnd - at))));
  }
  function startAudio() {
    if (actx) { if (actx.state === "suspended") actx.resume(); return; }
    const AC = window.AudioContext || window.webkitAudioContext;
    if (!AC) return;
    actx = new AC();
    const node = actx.createScriptProcessor(SP_BUFFER, 0, 1);
    node.onaudioprocess = e => {
      heardEnd = e.playbackTime + SP_BUFFER / actx.sampleRate;
      fillAudio(e.outputBuffer.getChannelData(0));
    };
    node.connect(actx.destination);
    actx.resume();
  }

  const chipLine = document.getElementById("chip"), chipBox = document.getElementById("chip-box");
  const CHIP_WINDOW = 30, chipSamples = [];
  const chipNow = () => {
    const us = i => exp.chip_us(i);
    return { mode: exp.chip_mode(), native: exp.native_unmetered(), fps: exp.chip_fps(), ms: us(0) / 1000, lua: us(1) / 1000, wasm: us(2) / 1000, draw: us(3) / 1000, audio: us(4) / 1000, modem: us(5) / 1000 };
  };
  const fmtMs = v => TCI18n.decimal(v >= 10 ? Math.round(v) : Math.round(v * 10) / 10);
  function showChip() {
    const c = chipNow();
    if (c.mode === 0) { chipBox.hidden = true; chipSamples.length = 0; return; }
    if (c.native) { chipSamples.length = 0; chipLine.textContent = TCI18n.t(c.native === 2 ? "host.chip.faster" : "host.chip.native"); chipBox.hidden = false; return; }
    chipSamples.push(c);
    if (chipSamples.length > CHIP_WINDOW) chipSamples.shift();
    const avg = k => chipSamples.reduce((s, x) => s + x[k], 0) / chipSamples.length;
    const ms = avg("ms");
    const parts = [["Lua", "lua"], ["WASM", "wasm"], [TCI18n.t("host.chip.draw"), "draw"], [TCI18n.t("host.chip.audio"), "audio"], [TCI18n.t("host.chip.modem"), "modem"]]
      .filter(([, k]) => avg(k) >= 0.05).map(([n, k]) => n + " " + fmtMs(avg(k)));
    const rate = ms > 0 ? Math.min(c.fps, 1000 / ms) : c.fps;
    chipLine.textContent = TCI18n.t("host.chip", fmtMs(ms), parts.join(", "), Math.round(rate), c.fps);
    chipBox.hidden = false;
  }

  const boardSelect = document.getElementById("board-select"), boardInfo = document.getElementById("board-info"), boardFile = document.getElementById("board-file");
  const fillBoards = () => {
    boardSelect.length = 0; const sizes = new Set();
    boards.forEach((b, i) => {
      const size = boardNum(i, 0) + "x" + boardNum(i, 1);
      if (cstr(exp.board_panel(i)) === "null" || (sizes.has(size) && i !== exp.board_index())) return;
      sizes.add(size); boardSelect.add(new Option(b.name.replace(/^(.*) (\d+x\d+)$/, "$2, $1") + (boardNum(i, 15) ? ", " + TCI18n.t("board.color") : ""), b.id));
    });
  };
  fillBoards();
  function showBoard() {
    const i = exp.board_index(), n = what => boardNum(i, what), bus = n(2);
    boardSelect.value = boards[i].id;
    boardInfo.textContent = (boardNote ? boardNote + "\n" : "") + TCI18n.t("host.board", n(0), n(1), KIB(n(5)), KIB(n(6)), KIB(n(7)), KIB(n(8)), KIB(n(9)), n(10), n(11), cstr(exp.board_chip(i)),
      bus ? TCI18n.decimal(Math.round(bus / 100) / 10) : 0);
  }
  function switchBoard(i, force) {                      // force: switch even if the index is the same, because a board file loaded into the idle slot replaces the running board.
    boardNote = "";
    if ((i === exp.board_index() && !force) || exp.board_switch(i) < 0) { showBoard(); return; }
    storeSetting("board", boards[i].id);
    boardLook(); resizeCanvas(); TCCarts.limits(); showBoard();
    TCDebug.release();
    shown = null; reportError();
  }
  boardSelect.addEventListener("change", () => switchBoard(boards.findIndex(b => b.id === boardSelect.value)));
  boardFile.addEventListener("change", async () => {
    const f = boardFile.files[0];
    boardFile.value = "";
    if (!f) return;
    try { const i = loadBoardJson(await f.text(), null); fillBoards(); switchBoard(i, true); }
    catch (e) { boardNote = TCI18n.t("host.board.bad", f.name, e.message); showBoard(); }
  });
  showBoard();
  TCI18n.onChange(() => { fillBoards(); showBoard(); });
  addEventListener("pagehide", () => { exp.save_flush(); hibernate(); });
  document.addEventListener("visibilitychange", () => { if (document.hidden) { exp.save_flush(); hibernate(); } });
  addEventListener("beforeunload", () => hibernate());
  setInterval(() => { if (!document.hidden) hibernate(); }, HIB_EVERY_MS);

  // The address names the game by built-in cart id: a game the visitor installed exists only in this browser.
  const EMBED_W = 480, EMBED_H = 600;
  const full = document.getElementById("full");
  full.hidden = embed || !document.fullscreenEnabled;
  // Browsers leave full screen on Esc, the MENU key. Where the page cannot keep Esc, the other MENU key is named.
  const keepEsc = () => navigator.keyboard?.lock ? navigator.keyboard.lock(["Escape"]) : matchMedia("(pointer: coarse)").matches || showNote(() => TCI18n.t("full.keys"), 5000);
  full.addEventListener("click", () => document.documentElement.requestFullscreen({ navigationUI: "hide" }).then(keepEsc).catch(e => console.warn("full screen refused: " + e.message)));
  const view = document.getElementById("view"), viewBtn = document.getElementById("view-btn");
  viewBtn.addEventListener("click", () => viewBtn.setAttribute("aria-expanded", view.classList.toggle("open")));
  document.getElementById("unfull").addEventListener("click", () => document.exitFullscreen());
  document.addEventListener("fullscreenchange", () => {
    document.body.classList.toggle("full", !!document.fullscreenElement);
    if (document.fullscreenElement) scrollTo(0, 0);
    TCDevice.refresh();
  });
  const embedCode = document.getElementById("embed-code"), embedOpen = document.getElementById("embed-open"), embedStatus = document.getElementById("embed-status"), pageBase = location.href.split(/[?#]/)[0];
  let embedFor = null;
  function embedTick() {
    const id = programId(), at = id + "|" + exp.board_index();
    if (at === embedFor) return;
    embedFor = at;
    const q = [];
    if (TCCarts.entries().some(e => e.builtin && e.key === id)) q.push("cart=" + encodeURIComponent(id));
    if (exp.board_index() > 0 && exp.board_index() < catalogCount) q.push("board=" + encodeURIComponent(boards[exp.board_index()].id));
    document.getElementById("share").hidden = id === "launcher";
    document.getElementById("game-share-text").hidden = q.some(x => x.startsWith("cart="));       // the link to a built-in game is short
    embedOpen.href = pageBase + (q.length ? "?" + q.join("&") : "");
    embedCode.value = `<iframe src="${pageBase}?${["embed=1", ...q].join("&amp;")}" width="${EMBED_W}" height="${EMBED_H}" style="border:0" allow="gamepad; autoplay" title="Tiny9"></iframe>`;
  }
  document.getElementById("embed-copy").addEventListener("click", async () => {
    try { await navigator.clipboard.writeText(embedCode.value); TCI18n.text(embedStatus, () => TCI18n.t("embed.copied")); }
    catch { embedCode.select(); TCI18n.text(embedStatus, () => TCI18n.t("embed.copyfail")); }
  });
  embedCode.addEventListener("focus", () => embedCode.select());

  let batteryLevel = null, batteryCharging = false, batteryTick = 0;
  if (navigator.getBattery) navigator.getBattery().then(b => { const read = () => { batteryLevel = b.level; batteryCharging = b.charging; }; read(); b.addEventListener("levelchange", read); b.addEventListener("chargingchange", read); }).catch(() => {});
  function pushBattery() {
    const level = window.tc && window.tc.batteryLevel !== undefined ? window.tc.batteryLevel : batteryLevel, i = exp.board_index(), full = exp.board_num(i, 12), empty = exp.board_num(i, 13);
    const charging = window.tc && window.tc.batteryCharging !== undefined ? window.tc.batteryCharging : batteryCharging, onCharger = exp.board_num(i, 14);
    exp.battery_set(level === null || !full ? -1 : charging && onCharger ? onCharger : Math.round(empty + level * (full - empty)));
  }

  const perf = { updates: 0, ms: 0, worst: 0 };
  function frame(t) {
    TCReceive.pump();
    followConsole();
    followPicture();
    embedTick();
    TCInput.frame();
    if (batteryTick++ % 30 === 0) pushBattery();
    if (TCCarts.pending()) TCCarts.settle().then(() => TCMyGame.received(TCCarts.takeReceived()));
    const t0 = performance.now();
    const ran = TCDebug.live(t);                         // TCDebug.live returns -1 when the current program is not from the debug console (?debug=1).
    lastNow = Math.floor(t) + clockOffset;
    frames++;
    setAudioLatency(t);
    const n = ran < 0 ? exp.advance(lastNow) : ran;
    const dt = performance.now() - t0;
    if (n > 0) {
      perf.updates += n; perf.ms += dt; perf.worst = Math.max(perf.worst, dt / n);
      present();
      reportError();
      showChip();
      TCMyGame.frame();
      TCDebug.refresh(false);
    }
    exp.idle();
    requestAnimationFrame(frame);
  }
  if (woke) { present(); reportError(); }
  const note = document.getElementById("note");
  let noteTimer = 0;
  const showNote = (text, ms = 12000) => { TCI18n.text(note, text); note.hidden = false; clearTimeout(noteTimer); noteTimer = setTimeout(() => { note.hidden = true; TCI18n.text(note, null); }, ms); };
  if (lostNote) showNote(() => TCI18n.t("hib.lost"));
  else if (missingCart !== null) showNote(() => TCI18n.t("host.nocart", missingCart));
  const arrived = woke || embed ? Promise.resolve() : TCMyGame.start();                   // Handles a #cart=... share link or ?src=<address>: asks the player, installs the game and starts it.
  TCBoot.done();
  requestAnimationFrame(frame);
  if (TCDebug.on && TCDebug.run !== null) arrived.catch(() => {}).then(() => TCDebug.autorun(TCDebug.run));

  // The file dialog shows all files: a filter by extension hides .t9 and ROMs on a phone.
  const picker = Object.assign(document.createElement("input"), { type: "file", hidden: true });
  document.body.append(picker);
  picker.addEventListener("change", async () => { const f = picker.files[0]; picker.value = ""; if (f) TCMyGame.offerFile(new Uint8Array(await f.arrayBuffer()), f.name); });
  // Browsers open a file dialog only on a player action (key or mouse down, finger release, never a gamepad), so touch waits for the release.
  function pickFile() {
    if (!navigator.userActivation || navigator.userActivation.isActive) return picker.click();
    const events = ["pointerup", "keydown"], ask = setTimeout(() => showNote(() => TCI18n.t("pick.tap")), 700);
    const go = () => { clearTimeout(ask); for (const e of events) removeEventListener(e, go, true); picker.click(); };
    for (const e of events) addEventListener(e, go, true);
  }
  const win = document.getElementById("win"), device = document.getElementById("device");
  const hasFiles = e => [...(e.dataTransfer?.types || [])].includes("Files");
  let dragDepth = 0;
  const dragShow = on => { win.classList.toggle("drop", on); if (on) win.dataset.drop = TCI18n.t("drop.here"); };
  addEventListener("dragover", e => { if (hasFiles(e)) e.preventDefault(); });
  addEventListener("drop", e => { if (hasFiles(e)) e.preventDefault(); });
  if (!embed) {
    device.addEventListener("dragenter", e => { if (hasFiles(e)) { dragDepth++; dragShow(true); } });
    device.addEventListener("dragleave", () => { if (--dragDepth <= 0) { dragDepth = 0; dragShow(false); } });
    device.addEventListener("drop", async e => {
      dragDepth = 0; dragShow(false);
      const f = e.dataTransfer?.files?.[0];
      if (f) { e.stopPropagation(); e.preventDefault(); TCMyGame.offerFile(new Uint8Array(await f.arrayBuffer()), f.name, null); }
    });
  }
  window.tc = { lastNow: () => lastNow, hibernate: () => hibernate(true), hibernateForget: () => { forgotten = true; TCHib.forget(); }, exports: exp, board: () => ({ index: exp.board_index(), id: boards[exp.board_index()].id, w: W, h: H }), setBoard: i => switchBoard(typeof i === "string" ? boards.findIndex(b => b.id === i) : i), flushSave: () => exp.save_flush(), history: id => TCCarts.history(id), chip: () => ({ ...chipNow(), avg: chipSamples.length ? chipSamples.reduce((s, x) => s + x.ms, 0) / chipSamples.length : 0, text: chipBox.hidden ? "" : chipLine.textContent }), programId, offerFile: (bytes, name, programId = null) => TCMyGame.offerFile(bytes, name, programId), pickFile, entries: () => TCCarts.entries(), dbg: exp.dbg, storeDelete: key => TCCarts.remove(key), load: (kind, data, id = "") => bootProgram(kind, data, id), error: lastError, pull: n => pull(n).length,
    perf: () => ({ ...perf, avg: perf.ms / Math.max(perf.updates, 1) }), resetPerf: () => { perf.updates = 0; perf.ms = 0; perf.worst = 0; } };
})().catch(e => { console.error(e); TCBoot.fail(TCI18n.t("host.failed", e.message)); });
