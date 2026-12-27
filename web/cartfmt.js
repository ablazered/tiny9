// The TCRT cart container in the browser, producing the same bytes as tools/pack.py (docs/cart.md).
"use strict";
const TCCart = (() => {
  const FORMAT_VERSION = 1, TYPE_LUA = 2, TYPE_DATA = 3, FIXED = 24, TLV_VERSION = 1, TLV_OPENS = 9, TLV_FILE = 10, TLV_COVER = 12, TLV_AOT = 13, COVER_W_MAX = 400, COVER_H_MAX = 240, FLAG_RANGED = 64, RANGED_AUTO = 448 * 1024, HANDED_MAX = 1216 * 1024;
  const enc = new TextEncoder(), dec = new TextDecoder();

  const CRC_TABLE = Uint32Array.from({ length: 256 }, (_, n) => { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320 ^ (c >>> 1) : c >>> 1; return c >>> 0; });
  function crc32(bytes, crc = 0) {
    let c = ~crc;
    for (const b of bytes) c = CRC_TABLE[(c ^ b) & 255] ^ (c >>> 8);
    return ~c >>> 0;
  }
  async function pipe(bytes, stream) { return new Uint8Array(await new Response(new Blob([bytes]).stream().pipeThrough(stream)).arrayBuffer()); }
  async function deflateRaw(raw) {
    if (typeof CompressionStream !== "function") return null;
    try { return await pipe(raw, new CompressionStream("deflate-raw")); } catch { return null; }
  }
  // DecompressionStream takes no preset dictionary. For flag 4, the dictionary is prepended as a stored block and dropped from the output.
  async function inflateRaw(body, dictFlag) {
    if (!dictFlag) return TCUtil.inflateRaw(body);
    const d = TC_DICT_V1, head = new Uint8Array(5 + d.length + body.length), dv = new DataView(head.buffer);
    dv.setUint8(0, 0); dv.setUint16(1, d.length, true); dv.setUint16(3, ~d.length & 0xffff, true);
    head.set(d, 5); head.set(body, 5 + d.length);
    return (await TCUtil.inflateRaw(head)).subarray(d.length);
  }

  const u32 = v => { const b = new Uint8Array(4); new DataView(b.buffer).setUint32(0, v, true); return b; };
  const isCart = bytes => bytes.length >= 28 && bytes[0] === 0x54 && bytes[1] === 0x43 && bytes[2] === 0x52 && bytes[3] === 0x54;

  // header: magic version type flags xflags min_engine header_len body_len raw_len crc | name target id | TLVs (tag u8, length u16, value)
  function parse(bytes) {
    if (!isCart(bytes)) return null;
    const dv = new DataView(bytes.buffer, bytes.byteOffset, bytes.length), hlen = dv.getUint16(10, true), bodyLen = dv.getUint32(12, true);
    if (hlen < 27 || hlen > bytes.length || hlen + bodyLen > bytes.length) return null;
    let at = FIXED;
    const str = () => { const n = bytes[at], s = dec.decode(bytes.subarray(at + 1, at + 1 + n)); at += 1 + n; return s; };
    const name = str(), target = str(), id = str(), tlvs = [];
    while (at + 3 <= hlen) { const n = dv.getUint16(at + 1, true); tlvs.push({ tag: bytes[at], data: bytes.slice(at + 3, at + 3 + n) }); at += 3 + n; }
    const v = tlvs.find(t => t.tag === TLV_VERSION && t.data.length === 4), opens = tlvs.find(t => t.tag === TLV_OPENS), aot = tlvs.find(t => t.tag === TLV_AOT && t.data.length === 19);
    const partLen = aot ? new DataView(aot.data.buffer).getUint32(11, true) : 0;
    return { type: bytes[5], flags: bytes[6], xflags: bytes[7], minEngine: dv.getUint16(8, true), headerLen: hlen, bodyLen, rawLen: dv.getUint32(16, true),
      name, target, id, tlvs, opens: opens ? dec.decode(opens.data).split(" ") : [], version: v ? new DataView(v.data.buffer).getUint32(0, true) : 0, body: bytes.subarray(hlen, hlen + bodyLen), part: bytes.subarray(hlen + bodyLen, hlen + bodyLen + partLen) };
  }

  async function assemble(p) {
    const strs = [p.name, p.target, p.id].map(s => enc.encode(s));
    const hlen = FIXED + strs.reduce((n, s) => n + 1 + s.length, 0) + p.tlvs.reduce((n, t) => n + 3 + t.data.length, 0);
    const part = p.part || new Uint8Array(0), out = new Uint8Array(hlen + p.body.length + part.length), dv = new DataView(out.buffer);
    out.set([0x54, 0x43, 0x52, 0x54, FORMAT_VERSION, p.type, p.flags | (p.tlvs.some(t => t.tag === 2 || t.tag === 11 || t.tag === TLV_AOT) ? 16 : 0), p.xflags || 0]);   // Flag 16: a needs (0x02), hints (0x0B) or machine code (0x0D) record is present, which the loader must understand (docs/cart.md).
    dv.setUint16(8, p.minEngine, true); dv.setUint16(10, hlen, true); dv.setUint32(12, p.body.length, true); dv.setUint32(16, p.rawLen ?? p.raw.length, true);
    let at = FIXED;
    for (const s of strs) { out[at++] = s.length; out.set(s, at); at += s.length; }
    for (const t of p.tlvs) { out[at] = t.tag; dv.setUint16(at + 1, t.data.length, true); out.set(t.data, at + 3); at += 3 + t.data.length; }
    out.set(p.body, hlen);
    out.set(part, hlen + p.body.length);
    dv.setUint32(20, crc32(p.flags & FLAG_RANGED ? p.body : p.raw, crc32(out.subarray(0, hlen))), true);
    return out;
  }
  const withVersion = (tlvs, version) => [...tlvs.filter(t => t.tag !== TLV_VERSION), { tag: TLV_VERSION, data: u32(version) }];

  // cover (TLV 0x0C): u16 w, u16 h, h rows of ceil(w/8) bytes, 1 = ink, left pixel in the top bit
  const coverRecord = (w, h, bits) => {
    if (!Number.isInteger(w) || !Number.isInteger(h) || w < 1 || w > COVER_W_MAX || h < 1 || h > COVER_H_MAX || bits.length !== ((w + 7) >> 3) * h) return null;
    const data = new Uint8Array(4 + bits.length), dv = new DataView(data.buffer);
    dv.setUint16(0, w, true); dv.setUint16(2, h, true); data.set(bits, 4);
    return { tag: TLV_COVER, data };
  };
  const readCover = tlvs => {
    const t = tlvs.find(r => r.tag === TLV_COVER);
    if (!t || t.data.length < 4) return null;
    const dv = new DataView(t.data.buffer, t.data.byteOffset, t.data.length), w = dv.getUint16(0, true), h = dv.getUint16(2, true), bits = t.data.subarray(4);
    return coverRecord(w, h, bits) ? { w, h, bits } : null;
  };

  // `-- how:` / `-- controls:` in the comment lines at the top of the source -> TLV records 0x04..0x05 (docs/cart.md "Help texts"; the same rules
  // Same parsing as tools/pack.py and core/help.inc. A text over its limit is truncated so that the game can be installed.
  const HELP = [["how", 4, 480], ["controls", 5, 240], ["difficulty", 7, 64], ["made-with", 8, 48]];
  function helpTlvs(source) {
    const found = {};
    let open = null, shelf = null;
    for (const line of source.slice(0, 4096).split("\n")) {
      const t = line.replace(/^[ \t]+|[ \t\r]+$/g, "");
      if (!t) { open = null; continue; }
      if (!t.startsWith("--") || t.startsWith("--[")) break;
      const body = t.slice(2), ind = body.length - body.replace(/^[ \t]+/, "").length, m = open && ind >= 2 ? null : /^([A-Za-z][A-Za-z-]*):/.exec(body.slice(ind));   // An indented line continues the open field, even if the line reads `Word: ...`.
      if (m) {
        const key = m[1].toLowerCase();
        if ((key === "hints" || key === "screen") && found[key] === undefined) found[key] = body.slice(ind + m[0].length).trim();
        open = (HELP.some(h => h[0] === key) || key === "shelf") && !found[key] ? key : null;
        if (open) found[open] = body.slice(ind + m[0].length).replace(/^[ \t]+/, "").replace(/\t/g, " ");
      } else if (open && ind >= 2) found[open] = (found[open] ? found[open] + "\n" : "") + body.slice(ind).replace(/\t/g, " ");
      else open = null;
    }
    if (found.difficulty) {
      const names = found.difficulty.split(/[ ,\n]+/).filter(Boolean);
      const ok = enc.encode(found.difficulty).length <= 64 && names.length >= 2 && names.length <= 5 && names.every(n => enc.encode(n).length <= 16);
      if (ok) found.difficulty = names.join(" "); else delete found.difficulty;
    }
    if (found["made-with"]) {
      const one = found["made-with"].split("\n").join(" ").trim();
      if (one && enc.encode(one).length <= 48 && !/[\u0000-\u001f\u007f-\u009f]/.test(one)) found["made-with"] = one; else delete found["made-with"];
    }
    if (found.shelf) {                                 // `-- shelf: Game Boy` -> TLV 0x06: one line, trimmed; a name the core would refuse is dropped (shelf_normalize in core/help.inc)
      const name = found.shelf.split("\n").join(" ").trim(), n = enc.encode(name).length;
      if (n >= 1 && n <= 32 && !/[\u0000-\u001f\u007f-\u009f]/.test(name)) shelf = { tag: 6, data: enc.encode(name) };
    }
    const clipBytes = (text, max) => { let out = ""; for (const ch of text) { if (enc.encode(out + ch).length > max) break; out += ch; } return out; };
    const records = HELP.filter(([key]) => found[key]).map(([key, tag, max]) => ({ tag, data: enc.encode(clipBytes(found[key], max)) }));
    if (shelf) records.push(shelf);
    if (found.hints === "yes") records.push({ tag: 11, data: Uint8Array.of(1) });         // `-- hints: yes`: the hint zone (TLV 0x0B, core/help.inc hints_normalize)
    const size = /^(min )?([0-9]{1,5})x([0-9]{1,5})$/.exec(found.screen || "");        // `-- screen: 400x240` or `-- screen: min 400x240`: the needs record 0x02, screen only (core/help.inc screen_normalize)
    if (size && +size[2] > 0 && +size[2] <= 65535 && +size[3] > 0 && +size[3] <= 65535) {
      const d = new Uint8Array(size[1] ? 9 : 8), v = new DataView(d.buffer);
      v.setUint16(0, +size[2], true); v.setUint16(2, +size[3], true);
      if (size[1]) d[8] = 1;
      records.push({ tag: 2, data: d });
    }
    return records;
  }

  function withBlobs(code, blobs) {
    const names = blobs.map(b => enc.encode(b.name)), head = 6 + names.reduce((n, nm) => n + 1 + nm.length + 8, 0);
    if (blobs.length > 255 || blobs.some((b, i) => !b.bytes.length || !/^[A-Za-z0-9_.-]{1,255}$/.test(b.name) || blobs.findIndex(o => o.name === b.name) !== i)) throw new Error("bad blob list");
    const out = new Uint8Array(head + code.length + blobs.reduce((n, b) => n + b.bytes.length, 0)), dv = new DataView(out.buffer);
    out[0] = 1; out[1] = blobs.length; dv.setUint32(2, code.length, true);
    let at = 6, data = head + code.length;
    blobs.forEach((b, i) => {
      out[at++] = names[i].length; out.set(names[i], at); at += names[i].length;
      dv.setUint32(at, data, true); dv.setUint32(at + 4, b.bytes.length, true); at += 8;
      out.set(b.bytes, data); data += b.bytes.length;
    });
    out.set(code, head);
    return out;
  }
  function splitBlobs(body) {
    if (body.length < 6 || body[0] !== 1) return null;
    const dv = new DataView(body.buffer, body.byteOffset, body.length), count = body[1], codeLen = dv.getUint32(2, true), blobs = [];
    let at = 6;
    for (let i = 0; i < count; i++) {
      if (at >= body.length) return null;
      const n = body[at++], name = dec.decode(body.subarray(at, at + n)); at += n;
      if (at + 8 > body.length) return null;
      const off = dv.getUint32(at, true), len = dv.getUint32(at + 4, true); at += 8;
      if (off + len > body.length) return null;
      blobs.push({ name, bytes: body.slice(off, off + len) });
    }
    return codeLen <= body.length - at ? { code: body.subarray(at, at + codeLen), blobs } : null;
  }
  async function packLua(id, name, source, version, blobs = [], minEngine = 1) {
    const code = enc.encode(source), raw = blobs.length ? withBlobs(code, blobs) : code;
    let body = await deflateRaw(raw), flags = 1;
    if (!body || body.length >= raw.length) { body = raw; flags = 0; }
    if (blobs.length) flags |= 2;
    const tlvs = [...withVersion([], version), ...helpTlvs(source)];
    return assemble({ type: TYPE_LUA, flags, minEngine, name, target: "", id, tlvs, body, raw });
  }
  // A file over RANGED_AUTO (as in tools/pack.py) or HANDED_MAX (too large to inflate on a board) becomes a raw ranged data cart (flag 64).
  async function packFile(target, name, ext, bytes) {
    let body = await deflateRaw(bytes), flags = 1;
    if (!body || body.length >= bytes.length) { body = bytes; flags = 0; }
    const header = FIXED + 3 + enc.encode(name).length + enc.encode(target).length + 3 + enc.encode(ext).length;
    if (header + body.length > RANGED_AUTO || bytes.length > HANDED_MAX) { body = bytes; flags = FLAG_RANGED; }
    return assemble({ type: TYPE_DATA, flags, minEngine: 1, name, target, id: "", tlvs: [{ tag: TLV_FILE, data: enc.encode(ext) }], body, raw: bytes });
  }
  async function rewrite(bytes, patch) {
    const c = parse(bytes);
    const raw = c.flags & FLAG_RANGED || !(c.flags & 1) ? c.body : await inflateRaw(c.body, c.flags & 4);
    let tlvs = patch.version === undefined ? c.tlvs : withVersion(c.tlvs, patch.version);
    if (patch.cover !== undefined) {
      const rec = patch.cover && coverRecord(patch.cover.w, patch.cover.h, patch.cover.bits);
      if (patch.cover && !rec) throw new Error("bad cover size");
      tlvs = [...tlvs.filter(t => t.tag !== TLV_COVER), ...(rec ? [rec] : [])];
    }
    return assemble({ ...c, ...patch, tlvs, raw, rawLen: c.rawLen });
  }
  async function readCart(bytes) {
    const c = parse(bytes);
    if (!c) return null;
    const info = { type: c.type, id: c.id, name: c.name, version: c.version, source: null, blobs: [] };
    if (c.type !== TYPE_LUA) return info;
    try {
      const raw = c.flags & 1 ? await inflateRaw(c.body, c.flags & 4) : c.body;
      if (c.flags & 2) { const parts = splitBlobs(raw); if (parts) { info.source = dec.decode(parts.code); info.blobs = parts.blobs; } }
      else info.source = dec.decode(raw);
    } catch { }
    return info;
  }

  return { TYPE_LUA, crc32, isCart, parse, packLua, packFile, rewrite, readCart, readCover };
})();
