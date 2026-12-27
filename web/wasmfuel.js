// Prepares WASM for the browser engine, which cannot interrupt a module. Each loop counts down the i32 global "__fuel", set before each call.
// The browser cannot interrupt a running module, so every `loop` counts down a mutable i32 global (exported as "__fuel"; the page sets it before each call and the module traps
// A module stops at negative fuel. Unsupported (the page uses wasm3): imported, shared or 64-bit memory, start function, exceptions, SIMD, atomics.
// shared or 64-bit memory, a start function, exceptions, SIMD, atomics. Every mutable global of the program is exported as "__g<index>" so the page can snapshot and put back
// Mutable globals are exported as "__g<index>" so the page can snapshot and restore them (with memory, the whole state) for hibernation.
"use strict";
const TCFuel = (() => {
  const FUEL = 1000000;
  const leb = v => { const o = []; do { let b = v & 0x7f; v >>>= 7; if (v) b |= 0x80; o.push(b); } while (v); return o; };
  const sleb = v => { const o = []; for (;;) { const b = v & 0x7f; v >>= 7; if ((v === 0 && !(b & 0x40)) || (v === -1 && (b & 0x40))) { o.push(b); return o; } o.push(b | 0x80); } };
  class Reader {
    constructor(b, at, end) { this.b = b; this.at = at; this.end = end; }
    u32() { let r = 0, s = 0, x; do { x = this.b[this.at++]; r += (x & 0x7f) * 2 ** s; s += 7; } while (x & 0x80); return r; }
    skipLeb() { while (this.b[this.at++] & 0x80); }
    name() { const n = this.u32(), s = new TextDecoder().decode(this.b.subarray(this.at, this.at + n)); this.at += n; return s; }
  }
  const IMM_LEB = new Set([0x0c, 0x0d, 0x10, 0x12, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0xd2, 0x02, 0x03, 0x04, 0x41, 0x42, 0xd0, 0x3f, 0x40]);
  const FC_LEBS = { 8: 2, 9: 1, 10: 2, 11: 1, 12: 2, 13: 1, 14: 2, 15: 1, 16: 1, 17: 1 };
  function instrument(b, at, end, g, out) {
    const r = new Reader(b, at, end), check = [0x23, ...leb(g), 0x41, 1, 0x6b, 0x24, ...leb(g), 0x23, ...leb(g), 0x41, 0, 0x48, 0x04, 0x40, 0x00, 0x0b];
    while (r.at < end) {
      const start = r.at, op = b[r.at++];
      if (op === 0x0e) { const n = r.u32(); for (let i = 0; i <= n; i++) r.skipLeb(); }
      else if (op === 0x11 || op === 0x13) { r.skipLeb(); r.skipLeb(); }
      else if (op >= 0x28 && op <= 0x3e) { r.skipLeb(); r.skipLeb(); }
      else if (op === 0x43) r.at += 4;
      else if (op === 0x44) r.at += 8;
      else if (op === 0x1c) { const n = r.u32(); r.at += n; }
      else if (op === 0xfc) { const sub = r.u32(); for (let i = 0; i < (FC_LEBS[sub] || 0); i++) r.skipLeb(); if (sub > 17) return false; }
      else if (IMM_LEB.has(op)) r.skipLeb();
      else if (op === 0x06 || op === 0x07 || op === 0x08 || op === 0x09 || op === 0x14 || op === 0x15 || op === 0x18 || op === 0x19 || op === 0xfd || op === 0xfe || op > 0xd2) return false;
      for (let i = start; i < r.at; i++) out.push(b[i]);
      if (op === 0x03) out.push(...check);
    }
    return r.at === end;
  }
  // the (index, type) of every mutable global the module defines (an imported global is refused earlier by the instantiation); the init expression of a global is one constant or global.get, then 0x0b
  function mutableGlobals(b, sec, firstIndex) {
    const r = new Reader(b, sec.at, sec.end), found = [];
    for (let n = r.u32(), i = 0; i < n; i++) {
      const type = b[r.at++], mut = b[r.at++], op = b[r.at++];
      if (op === 0x43) r.at += 4; else if (op === 0x44) r.at += 8; else if (op === 0x41 || op === 0x42 || op === 0x23) r.skipLeb(); else return null;
      if (b[r.at++] !== 0x0b) return null;
      if (mut) found.push(firstIndex + i);
    }
    return found;
  }
  const section = (id, body) => [id, ...leb(body.length), ...body];
  const append = (dst, src) => { for (let i = 0; i < src.length; i++) dst.push(src[i]); };   // dst.push(...src) overflows the call stack for a section of 100 KB or more.
  function prepare(wasm, maxPages) {
    const b = wasm, secs = [];
    if (b.length < 8 || b[0] !== 0 || b[1] !== 0x61 || b[2] !== 0x73 || b[3] !== 0x6d) return null;
    for (let r = new Reader(b, 8, b.length); r.at < b.length;) { const id = b[r.at++], n = r.u32(); secs.push({ id, at: r.at, end: r.at + n }); r.at += n; }
    const find = id => secs.find(s => s.id === id);
    if (find(8)) return null;                  // A start function runs before the page has access to the memory for reading arguments.
    const imports = [];
    let importedGlobals = 0;
    if (find(2)) {
      const s = find(2), r = new Reader(b, s.at, s.end);
      for (let n = r.u32(); n--;) {
        const mod = r.name(), name = r.name(), kind = b[r.at++];
        if (kind === 0) { r.skipLeb(); imports.push(mod + "." + name); }
        else if (kind === 1) { r.at++; const f = b[r.at++]; r.skipLeb(); if (f & 1) r.skipLeb(); }
        else if (kind === 2) return null;
        else if (kind === 3) { r.at += 2; importedGlobals++; }
        else return null;
      }
    }
    const mem = find(5);
    if (!mem) return null;
    let r = new Reader(b, mem.at, mem.end);
    if (r.u32() !== 1) return null;
    const flag = b[r.at++];
    if (flag > 1) return null;
    const min = r.u32(), max = flag ? r.u32() : Infinity;
    if (min > maxPages) return null;
    const memBody = [1, 1, ...leb(min), ...leb(Math.min(max, maxPages))];
    const gdef = [0x7f, 1, 0x41, ...sleb(FUEL), 0x0b];
    let globals = 0;
    if (find(6)) { const rr = new Reader(b, find(6).at, find(6).end); globals = rr.u32(); }
    const g = importedGlobals + globals, exports = [];
    const mutable = find(6) ? mutableGlobals(b, find(6), importedGlobals) : [];
    if (!mutable) return null;
    const out = [0, 0x61, 0x73, 0x6d, 1, 0, 0, 0];
    let doneGlobal = false;
    const putGlobal = () => { if (!doneGlobal) { doneGlobal = true; if (!find(6)) out.push(...section(6, [1, ...gdef])); } };
    for (const s of secs) {
      const body = b.subarray(s.at, s.end);
      if (s.id === 0) continue;
      if (s.id > 6) putGlobal();
      if (s.id === 5) out.push(...section(5, memBody));
      else if (s.id === 6) {
        const q = new Reader(b, s.at, s.end);
        q.u32();
        out.push(...section(6, [...leb(globals + 1), ...b.subarray(q.at, s.end), ...gdef]));
        doneGlobal = true;
      }
      else if (s.id === 7) {
        const rr = new Reader(b, s.at, s.end), n = rr.u32(), first = rr.at;
        for (let i = 0, q = new Reader(b, first, s.end); i < n; i++) { exports.push(q.name()); q.at++; q.skipLeb(); }
        const extra = [["__fuel", g], ...mutable.map(i => ["__g" + i, i])].flatMap(([name, i]) => { const e = new TextEncoder().encode(name); return [e.length, ...e, 3, ...leb(i)]; });
        out.push(...section(7, [...leb(n + 1 + mutable.length), ...b.subarray(first, s.end), ...extra]));
      } else if (s.id === 10) {
        const rr = new Reader(b, s.at, s.end), n = rr.u32(), res = [...leb(n)];
        for (let i = 0; i < n; i++) {
          const size = rr.u32(), bodyEnd = rr.at + size, lr = new Reader(b, rr.at, bodyEnd), body2 = [];
          for (let k = lr.u32(); k--;) { lr.skipLeb(); lr.at++; }
          for (let q = rr.at; q < lr.at; q++) body2.push(b[q]);
          if (!instrument(b, lr.at, bodyEnd, g, body2)) return null;
          append(res, leb(body2.length)); append(res, body2);
          rr.at = bodyEnd;
        }
        append(out, section(10, res));
      } else append(out, section(s.id, body));
    }
    if (!find(7)) return null;
    return { bytes: new Uint8Array(out), imports, exports, globals: mutable.map(i => "__g" + i) };
  }
  return { prepare, FUEL };
})();
