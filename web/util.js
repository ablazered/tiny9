// Shared page helpers. check.js also puts heap() in front of the check Worker's source, so heap() must not use anything outside its own body.
"use strict";
const TCUtil = (() => {
  const SETTINGS_KEY = "tc-settings-v1";
  function heap(exports) {
    const dec = new TextDecoder();
    const mem = () => new Uint8Array(exports().memory.buffer);
    const cstr = p => { const m = mem(); let e = p; while (m[e]) e++; return dec.decode(m.subarray(p, e)); };
    return { mem, cstr };
  }
  const fromB64 = s => Uint8Array.from(atob(s), c => c.charCodeAt(0));
  const toB64 = bytes => { let s = ""; for (let i = 0; i < bytes.length; i += 0x8000) s += String.fromCharCode(...bytes.subarray(i, i + 0x8000)); return btoa(s); };
  const settings = () => { try { return JSON.parse(localStorage.getItem(SETTINGS_KEY) || "{}") || {}; } catch { return {}; } };
  function storeSetting(key, v) {
    try { localStorage.setItem(SETTINGS_KEY, JSON.stringify({ ...settings(), [key]: v })); return true; } catch { return false; }
  }

  // Raw deflate, with a local decoder for browsers without "deflate-raw" DecompressionStream (Chrome < 103, Firefox < 113, Safari < 16.4)
  const LB = [3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258], LE = [0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0];
  const DB = [1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577], DE = [0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13];
  const CL_ORDER = [16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15];
  const huffman = lens => {                          // Canonical code as in zlib's puff.c: counts per length and symbols in code order.
    const count = new Uint16Array(16), sym = new Uint16Array(lens.length), offs = new Uint16Array(17);
    for (const l of lens) count[l]++;
    for (let i = 1; i < 16; i++) offs[i + 1] = offs[i] + count[i];
    lens.forEach((l, s) => { if (l) sym[offs[l]++] = s; });
    return { count, sym };
  };
  const FIXED_LIT = huffman(Array.from({ length: 288 }, (_, i) => (i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8))), FIXED_DIST = huffman(new Array(30).fill(5));
  function inflateJs(src) {
    let out = new Uint8Array(src.length * 3), n = 0, pos = 0, buf = 0, cnt = 0;
    const bits = k => { while (cnt < k) { buf |= src[pos++] << cnt; cnt += 8; } const v = buf & ((1 << k) - 1); buf >>>= k; cnt -= k; return v; };
    const room = k => { if (n + k > out.length) { const bigger = new Uint8Array(Math.max(out.length * 2, n + k)); bigger.set(out); out = bigger; } };
    const decode = h => {
      let code = 0, first = 0, index = 0;
      for (let len = 1; len < 16; len++) {
        code |= bits(1);
        const c = h.count[len];
        if (code - c < first) return h.sym[index + code - first];
        index += c; first = (first + c) << 1; code <<= 1;
      }
      throw new Error("bad deflate data");
    };
    for (let last = 0; !last;) {
      last = bits(1);
      const type = bits(2);
      if (type === 0) {
        buf = 0; cnt = 0;
        const len = src[pos] | src[pos + 1] << 8;
        pos += 4; room(len); out.set(src.subarray(pos, pos + len), n); n += len; pos += len;
        continue;
      }
      if (type === 3) throw new Error("bad deflate data");
      let lit = FIXED_LIT, dist = FIXED_DIST;
      if (type === 2) {
        const nl = bits(5) + 257, nd = bits(5) + 1, nc = bits(4) + 4, cl = new Array(19).fill(0), lens = [];
        for (let i = 0; i < nc; i++) cl[CL_ORDER[i]] = bits(3);
        const ch = huffman(cl);
        while (lens.length < nl + nd) {
          const s = decode(ch);
          if (s < 16) lens.push(s);
          else { const v = s === 16 ? lens[lens.length - 1] : 0, rep = s === 16 ? 3 + bits(2) : s === 17 ? 3 + bits(3) : 11 + bits(7); for (let i = 0; i < rep; i++) lens.push(v); }
        }
        lit = huffman(lens.slice(0, nl)); dist = huffman(lens.slice(nl));
      }
      for (;;) {
        let s = decode(lit);
        if (s === 256) break;
        room(1);
        if (s < 256) { out[n++] = s; continue; }
        s -= 257;
        const len = LB[s] + bits(LE[s]), d = decode(dist), off = DB[d] + bits(DE[d]);
        room(len);
        for (let i = 0; i < len; i++, n++) out[n] = out[n - off];
      }
    }
    return out.subarray(0, n);
  }
  async function inflateRaw(bytes) {
    try { return new Uint8Array(await new Response(new Blob([bytes]).stream().pipeThrough(new DecompressionStream("deflate-raw"))).arrayBuffer()); }
    catch { return inflateJs(bytes); }
  }
  return { heap, fromB64, toB64, settings, storeSetting, inflateRaw };
})();
