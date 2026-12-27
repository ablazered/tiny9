// Runs a WASM program with the browser's own WebAssembly engine instead of wasm3 inside engine.wasm.
"use strict";
const TCNative = (() => {
  const PAGE = 65536, FUEL = TCFuel.FUEL, API = new Map(TC_NATIVE_API.map(([name, ret, kinds]) => [name, { ret, kinds }]));
  const mode = new URLSearchParams(location.search).get("native");
  const enc = new TextEncoder(), dec = new TextDecoder();
  const NONE = 0, RUNNING = 1, UNWINDING = 2, SUSPENDED = 3, REWINDING = 4, DONE = 5;
  const DATA_NO_EXPORTS = -1, DATA_TOO_BIG = -2, DATA_BAD_OFFSET = -3, DATA_TRAP = -4;
  let X = null, em = null, cur = null;
  const E = () => (em && em.buffer === X.memory.buffer ? em : (em = new Uint8Array(X.memory.buffer)));
  const trap = what => { throw new WebAssembly.RuntimeError(what); };

  function say(msg) {
    const b = enc.encode(msg + "\0"), at = X.native_scratch(b.length);
    E().set(b, at);
    X.native_fail(at);
  }
  function failure(p, e) {
    p.dead = true;
    say(p.fuel.value < 0 ? "program used up its time budget in one call" : e instanceof RangeError ? "call stack exhausted (stack overflow)" : String(e && e.message || e));
  }
  function guarded(p, f) {
    p.fuel.value = FUEL;
    try { f(); return true; } catch (e) { failure(p, e); return false; }
  }
  const mem = p => (p.buf === p.memory.buffer ? p.u8 : (p.buf = p.memory.buffer, p.u8 = new Uint8Array(p.buf)));

  // The engine's copy of the gray framebuffer is synced around every call that NO_PICTURE does not match. A missing name only costs time.
  const NO_PICTURE = /^(btn|pcm_|sfx|snd_|music|tone|wave_|voice_|rnd|srand|save_|data_read$|frame$|time$|clock$|width$|height$|text_width$|late$|has$|printh$|shade$|set_fps$|engine_version$)/;
  const picIn = p => { if (p.pic) E().set(mem(p).subarray(p.pic.ptr, p.pic.ptr + p.pic.len), p.pic.at); };
  const picOut = p => { if (p.pic) mem(p).set(E().subarray(p.pic.at, p.pic.at + p.pic.len), p.pic.ptr); };
  function withPicture(p, name, f) {
    if (NO_PICTURE.test(name)) return f;
    return (...a) => { if (!p.pic) return f(...a); picIn(p); const r = f(...a); picOut(p); if (name === "gray_show") p.pic = null; return r; };
  }
  function gray(p) {
    const call = importFor(p, "gray", { ret: 1, kinds: ["i", "i", "b", "i", "i", "i"] });
    return (ptr, len, ...rest) => {
      if (len < 0 || ptr < 0 || ptr + len > mem(p).length) trap("out of bounds memory access");
      picIn(p);
      const at = X.native_picture(len);
      p.pic = at ? { ptr, len, at } : null;
      picIn(p);
      const r = at && !(ptr & 3) ? call(at, len, ...rest) : -1;
      if (r) p.pic = null;
      return r;
    };
  }

  const quiet = f => (...a) => { f(...a); };
  function importFor(p, name, { ret, kinds }) {
    const f = X["n_" + name];                               // The engine's function always returns an int. The browser refuses a function type that differs from the import's type.
    if (name === "screen") return (w, h, border) => f(w, h, border | 0);   // A program that imports screen() with two parameters (no border) gets a margin in the paper color.
    if (kinds.every(k => k === "i")) return ret ? f : quiet(f);
    return (...a) => {
      const G = mem(p), args = [], plan = [];
      let i = 0, total = 0;
      const take = (ptr, len, kind) => {
        if (len < 0 || ptr < 0 || ptr + len > G.length) trap("out of bounds memory access");
        plan.push({ ptr, len, at: args.length, off: total, kind });
        args.push(0);
        total += (len + 7) & ~7;
      };
      for (const k of kinds) {
        const c = k[0];
        if (c === "i") args.push(a[i++]);
        else if (c === "y") take(a[i++], +k.slice(1), "b");
        else if (c === "p") {
          const ptr = a[i++], w = a[i++], h = a[i++];
          if (w < 1 || h < 1 || w > 65535 || h > 65535) trap("out of bounds memory access");
          take(ptr, h * ((w + 7) >> 3), "b"); args.push(w, h);
        } else {
          const ptr = a[i++], len = a[i++], n = c === "s" ? Math.min(len, 255) : len;
          take(ptr, len, c);
          plan[plan.length - 1].len = n;
          args.push(n);
        }
      }
      const base = X.native_scratch(Math.max(total, 8));
      for (const q of plan) {
        q.dst = q.kind === "k" ? X.native_keep(q.len) : base + q.off;
        args[q.at] = q.dst;
        E().set(G.subarray(q.ptr, q.ptr + q.len), q.dst);        // An out buffer is also copied in, so the bytes that the call does not write stay unchanged.
      }
      const r = f(...args);
      for (const q of plan) if (q.kind === "o") G.set(E().subarray(q.dst, q.dst + q.len), q.ptr);
      return ret ? r : undefined;
    };
  }

  function build(p, m) {
    const env = {};
    for (const imp of m.imports) {
      const [mod, name] = imp.split(".");
      if (mod !== "env") return null;
      if (name === "flip") env.flip = () => {
        if (p.co === REWINDING) { p.ex.asyncify_stop_rewind(); p.co = RUNNING; } else { p.ex.asyncify_start_unwind(p.flipData); p.co = UNWINDING; }
      };
      else if (name === "gray") env.gray = gray(p);
      else if (API.has(name)) env[name] = withPicture(p, name, importFor(p, name, API.get(name)));
      else return null;
    }
    return env;
  }

  function begin(binp, len, traits, heap) {                  // Returns 0 if wasm3 runs the program, 1 if the page runs it, 2 if the page runs it and the program is an emulator or interpreter.
    if (mode === "0") return 0;
    let m;
    try { m = TCFuel.prepare(E().slice(binp, binp + len), Math.floor(heap / PAGE)); } catch { return 0; }
    if (!m || !WebAssembly.validate(m.bytes)) return 0;
    const p = { co: NONE, buf: null, u8: null };
    const env = build(p, m), has = n => m.exports.includes(n), emulator = (traits & 1) !== 0 || has("cart_buffer");      // traits holds the TC_WASM_* bits of core/run.h: 1 means that the program opens files, 2 that the program is heavy.
    if (mode !== "1" && !emulator && !(traits & 2)) return 0;
    const frame = ["init", "update", "draw"].every(has), run = has("run") && has("flip_data") && ["start_unwind", "stop_unwind", "start_rewind", "stop_rewind"].every(n => has("asyncify_" + n));
    if (!env || !(frame || run)) return 0;
    try {
      p.ex = new WebAssembly.Instance(new WebAssembly.Module(m.bytes), { env }).exports;
    } catch { return 0; }
    p.memory = Object.values(p.ex).find(v => v instanceof WebAssembly.Memory);
    p.fuel = p.ex.__fuel;
    if (!p.memory) return 0;
    p.m = m; p.env = env;
    p.run = run && !frame;
    cur = p;
    if (p.run && guarded(p, () => { p.flipData = p.ex.flip_data(); })) p.co = RUNNING;
    return emulator ? 2 : 1;
  }

  function call(what) {
    const p = cur;
    if (!p || p.dead) return 0;
    if (what === 3) { if (!p.run && typeof p.ex.sleep === "function") guarded(p, () => p.ex.sleep()); }   // what 3: a hibernation snapshot follows.
    else if (!p.run) guarded(p, () => p.ex[["init", "update", "draw"][what]]());
    else if (what === 1 && p.co !== DONE) guarded(p, () => {
      if (p.co === SUSPENDED) { p.ex.asyncify_stop_unwind(); p.ex.asyncify_start_rewind(p.flipData); p.co = REWINDING; } else p.co = RUNNING;
      p.ex.run();
      p.co = p.co === UNWINDING ? SUSPENDED : DONE;
    });
    picIn(p);
    p.pic = null;
    return 0;
  }

  function data(bodyp, len, kind) {                         // Returns 0, a refusal code of the program, or a TC_DATA_* code.
    const p = cur, ex = p.ex, ranged = bodyp === 0, body = ranged ? null : E().slice(bodyp, bodyp + len), refuse = (code, msg) => { say(msg); return code; };
    let r = 0;
    if (kind >= 0) {
      if (typeof ex.cart_file !== "function" || ex.cart_file.length !== 1) return refuse(DATA_NO_EXPORTS, "the program does not export cart_file(i32) -> i32: it opens no user's files");
      if (!guarded(p, () => { r = ex.cart_file(kind); })) return DATA_TRAP;
      if (r) return refuse(DATA_NO_EXPORTS, "the program does not take a file of this kind");
    }
    if (typeof ex.cart_start !== "function" || ex.cart_start.length !== 1 || (!ranged && (typeof ex.cart_buffer !== "function" || ex.cart_buffer.length !== 1)))
      return refuse(DATA_NO_EXPORTS, ranged ? "the program does not export cart_start(i32) -> i32" : "the program does not export cart_buffer(i32) -> i32 and cart_start(i32) -> i32");
    if (!ranged) {
      let off = 0;
      if (!guarded(p, () => { off = ex.cart_buffer(len) >>> 0; })) return DATA_TRAP;
      if (off === 0) return refuse(DATA_TOO_BIG, "cart data is too big for this program");
      if (off > p.memory.buffer.byteLength || len > p.memory.buffer.byteLength - off) return refuse(DATA_BAD_OFFSET, "cart_buffer returned a block outside the program's memory");
      mem(p).set(body, off);
    }
    if (!guarded(p, () => { r = ex.cart_start(len); })) return DATA_TRAP;
    if (r) say("the program refused the cart data (code " + r + ")");
    return r;
  }

  // A page reload loses the module bytes, so the snapshot includes them.
  function snapshot() {
    const p = cur;
    if (!p || p.dead) return null;
    const globals = {};
    for (const name of p.m.globals) globals[name] = p.ex[name].value;
    return { m: { bytes: p.m.bytes, imports: p.m.imports, globals: p.m.globals }, memory: TCHib.pack(p.memory.buffer), globals, co: p.co, flipData: p.flipData, run: p.run };
  }
  // The module has no start function, so instantiation runs no program code.
  function restore(s) {
    const m = s.m, p = { co: s.co, buf: null, u8: null, m, flipData: s.flipData, run: s.run };
    p.env = build(p, m);
    if (!p.env) return false;
    try {
      p.ex = new WebAssembly.Instance(new WebAssembly.Module(m.bytes), { env: p.env }).exports;
    } catch { return false; }
    p.memory = Object.values(p.ex).find(v => v instanceof WebAssembly.Memory);
    p.fuel = p.ex.__fuel;
    if (!p.memory) return false;
    const have = p.memory.buffer.byteLength;
    try { if (s.memory.length > have) p.memory.grow((s.memory.length - have) / PAGE); } catch { return false; }
    TCHib.unpack(mem(p), s.memory);
    for (const [name, v] of Object.entries(s.globals)) p.ex[name].value = v;
    cur = p;
    return true;
  }

  return {
    bind(exports) { X = exports; },
    active: () => cur !== null,
    snapshot, restore,
    hibernatable: () => !cur || !cur.dead,
    imports: () => ({
      js_native_begin: begin, js_native_call: call, js_native_data: data,
      js_native_unload() { cur = null; X.native_keep(0); },
      js_native_memory: () => (cur ? cur.memory.buffer.byteLength : 0),
    }),
  };
})();
