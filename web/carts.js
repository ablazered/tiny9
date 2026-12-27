"use strict";
const TCCarts = (() => {
  const DB_NAME = "tiny9", CARTS = "carts", META = "meta", KEY_MAX = 100, HDR_MAX = 1280 + 12007, PUT_FAILED = -9, TOO_BIG = -4, RANGED = 64, TYPE_DATA = 3;
  let USER_CAP = 7 << 20, FILE_MAX = 4 << 20;
  const KEEP = 10;
  const enc = new TextEncoder();
  const { carts: builtin, system } = TCBoot.files;
  const user = new Map(), hist = new Map(), meta = new Map(), touched = new Map();
  let held = null, fileOpen = null;
  let exp = null, db = null, listing = [], ops = [], undo = [], freeBytes = 0, seq = 0, installOrigin = "shared", pageInstall = false, received = [], rangedSrc = null;

  const { mem, cstr } = TCUtil.heap(() => exp);
  const histKey = (id, version) => `h/${id}/${version}`;
  const parseHist = key => { const m = /^h\/(.+)\/(\d+)$/.exec(key); return m && { id: m[1], version: +m[2] }; };
  const versionOf = bytes => TCCart.parse(bytes)?.version ?? 0;
  const headOf = id => user.get("p/" + id);
  const olderKeys = id => [...hist.keys()].filter(k => parseHist(k).id === id).sort((a, b) => parseHist(b).version - parseHist(a).version);
  function bytesOf(key) {
    const h = parseHist(key);
    if (!h) return user.get(key) ?? builtin.get(key) ?? system.get(key);
    const head = headOf(h.id);
    return hist.get(key) ?? (head && versionOf(head) === h.version ? head : undefined);
  }

  const request = r => new Promise((ok, fail) => { r.onsuccess = () => ok(r.result); r.onerror = () => fail(r.error); });
  async function load() {
    try {
      db = await new Promise((ok, fail) => {
        const open = indexedDB.open(DB_NAME, 1);
        open.onupgradeneeded = () => { for (const n of [CARTS, META]) open.result.createObjectStore(n); };
        open.onsuccess = () => ok(open.result);
        open.onerror = () => fail(open.error);
      });
      const tx = db.transaction([CARTS, META]), carts = tx.objectStore(CARTS), origins = tx.objectStore(META);
      const [keys, values, mkeys, mvalues] = await Promise.all([request(carts.getAllKeys()), request(carts.getAll()), request(origins.getAllKeys()), request(origins.getAll())]);
      keys.forEach((k, i) => (parseHist(k) ? hist : user).set(k, new Uint8Array(values[i])));
      mkeys.forEach((k, i) => meta.set(k, mvalues[i]));
    } catch (e) {
      db = null;
      console.warn("cartridge storage is unavailable, installing is off:", e.name || e);
    }
    navigator.storage?.persist?.().catch(() => {});
    await refreshFree();
  }

  // Updates the Map immediately. commit() writes all pending changes in one IndexedDB transaction and restores the Maps on failure.
  function change(os, map, key, value) {
    if (!db) return -1;
    undo.push([map, key, map.get(key)]);
    if (value === null) map.delete(key); else map.set(key, value);
    ops.push({ os, key, value });
    return 0;
  }
  async function commit() {
    const done = ops, rollback = undo;
    ops = []; undo = [];
    if (!done.length) return true;
    try {
      await new Promise((ok, fail) => {
        const tx = db.transaction([CARTS, META], "readwrite");
        for (const o of done) { const os = tx.objectStore(o.os); if (o.value === null) os.delete(o.key); else os.put(o.value, o.key); }
        tx.oncomplete = ok;
        tx.onerror = tx.onabort = () => fail(tx.error);
      });
      return true;
    } catch (e) {
      for (const [map, key, old] of rollback.reverse()) old === undefined ? map.delete(key) : map.set(key, old);
      console.warn("cartridge not stored:", e?.name || e);
      return false;
    }
  }
  async function refreshFree() {
    let used = 0;
    for (const b of [...user.values(), ...hist.values()]) used += b.length;
    const est = await navigator.storage?.estimate?.().catch(() => null);
    freeBytes = Math.max(0, Math.min(USER_CAP - used, est?.quota ? est.quota - est.usage : Infinity));
  }

  const dropRow = key => { change(CARTS, hist, key, null); change(META, meta, key, null); };
  function archive(key, old) {
    const id = key.slice(2), row = histKey(id, versionOf(old));
    change(CARTS, hist, row, old);
    change(META, meta, row, meta.get(key) ?? "local");
    touched.set(id, ++seq);
    olderKeys(id).slice(KEEP - 1).forEach(dropRow);
  }
  function historyRows() {
    const ids = [...new Set([...hist.keys()].map(k => parseHist(k).id))].filter(headOf).sort((a, b) => (touched.get(b) ?? 0) - (touched.get(a) ?? 0));
    const rows = ids.flatMap(id => [[histKey(id, versionOf(headOf(id))), headOf(id), 0], ...olderKeys(id).map(k => [k, hist.get(k), 0])]);
    return rows;
  }
  function dropVersion(key, h) {
    const head = headOf(h.id);
    if (!head || versionOf(head) !== h.version) return hist.has(key) ? (dropRow(key), 0) : -1;
    const next = olderKeys(h.id)[0];
    if (!next) return -1;
    change(CARTS, user, "p/" + h.id, hist.get(next));
    change(META, meta, "p/" + h.id, meta.get(next) ?? "local");
    dropRow(next);
    return 0;
  }

  const imports = () => ({
    js_store_count() { listing = [...[...builtin].map(([k, b]) => [k, b, 1]), ...[...user].map(([k, b]) => [k, b, 0]), ...historyRows()]; return listing.length; },
    js_store_item(i, keyp, hdrp, outp) {
      const [key, bytes, isBuiltin] = listing[i], k = enc.encode(key);
      if (k.length > KEY_MAX || bytes.length < 12) return -1;
      const hl = Math.min(bytes[10] | bytes[11] << 8, HDR_MAX), m = mem();
      m.set(k, keyp); m[keyp + k.length] = 0;
      m.set(bytes.subarray(0, hl), hdrp);
      new Uint32Array(exp.memory.buffer, outp, 3).set([isBuiltin, hl, bytes.length]);
      return 0;
    },
    js_store_read(keyp, dst, cap) {
      const b = bytesOf(cstr(keyp));
      if (!b || b.length > cap) return -1;
      mem().set(b, dst);
      return b.length;
    },
    js_store_read_at(keyp, off, dst, len) {
      const b = bytesOf(cstr(keyp));
      if (!b || off > b.length || len > b.length - off) return -1;
      mem().set(b.subarray(off, off + len), dst);
      return len;
    },
    js_store_put(keyp, src, len) {
      const b = mem().slice(src, src + len), key = cstr(keyp), old = user.get(key);
      if (!db) return -1;
      if (old && key.startsWith("p/") && freeBytes >= b.length) archive(key, old);
      if (!pageInstall) received.push(key);
      change(CARTS, user, key, b);
      return change(META, meta, key, installOrigin);
    },
    js_install_read(off, dst, len) {
      if (!rangedSrc || off > rangedSrc.length || len > rangedSrc.length - off) return -1;
      mem().set(rangedSrc.subarray(off, off + len), dst);
      return 0;
    },
    js_store_put_from(keyp, len) {
      const key = cstr(keyp), old = user.get(key);
      if (!db || !rangedSrc || len !== rangedSrc.length) return -1;
      if (!pageInstall) received.push(key);
      change(CARTS, user, key, rangedSrc);
      return change(META, meta, key, installOrigin);
    },
    js_file_open(idp) {
      const file = held, programId = idp ? cstr(idp) : null;
      held = null;
      if (file && fileOpen) queueMicrotask(() => fileOpen(programId, file.bytes, file.name));
    },
    js_pick_file() { window.tc?.pickFile(); },
    js_listen() { TCReceive.listen(); },
    js_store_delete(keyp) {
      const key = cstr(keyp), h = parseHist(key);
      if (h) return dropVersion(key, h);
      if (!user.has(key)) return -1;
      if (key.startsWith("p/")) olderKeys(key.slice(2)).forEach(dropRow);
      change(CARTS, user, key, null);
      return change(META, meta, key, null);
    },
    js_store_free: () => freeBytes >>> 0,
  });

  // Hash of the user layer. A snapshot taken with a different set of carts must not be restored.
  function fingerprint() {
    const h = b => { let x = 2166136261; for (let i = 0; i < b.length; i++) x = Math.imul(x ^ b[i], 16777619); return (x >>> 0).toString(16); };
    return [...user, ...hist].map(([k, b]) => k + ":" + b.length + ":" + h(b)).sort().join(",") + "|" + [...meta].map(([k, o]) => k + "=" + o).sort().join(",");
  }

  function entries() {
    const out = [];
    for (let i = 0, n = exp.store_scan(); i < n; i++)
      out.push({ key: cstr(exp.store_key(i)), name: cstr(exp.store_name(i)), target: cstr(exp.store_target(i)),
        type: exp.store_num(i, 0), builtin: !!exp.store_num(i, 1), version: exp.store_num(i, 2), origin: meta.get(cstr(exp.store_key(i))) ?? null });
    return out.filter(e => !parseHist(e.key));
  }

  async function install(bytes, origin = "shared") {
    const info = TCCart.parse(bytes);
    if (info && info.flags & RANGED && info.type === TYPE_DATA) return installRanged(bytes, info, origin);
    if (bytes.length > FILE_MAX) return { code: TOO_BIG, message: `cartridge is ${bytes.length} bytes, the store takes at most ${FILE_MAX}` };
    await refreshFree();
    installOrigin = origin;
    pageInstall = true;
    const at = exp.install_alloc(bytes.length);
    if (!at) { pageInstall = false; return { code: PUT_FAILED, message: "not enough memory" }; }
    mem().set(bytes, at);
    const code = exp.install(bytes.length), message = cstr(exp.store_message());
    installOrigin = "shared";
    pageInstall = false;
    return await commit() ? { code, message } : { code: PUT_FAILED, message: "the browser could not store the cartridge" };
  }
  // Ranged data carts (docs/cart.md): only the header is copied into engine memory. The engine reads the rest in pieces to check the CRC-32.
  async function installRanged(bytes, info, origin) {
    await refreshFree();
    installOrigin = origin;
    pageInstall = true;
    rangedSrc = bytes;
    const at = exp.install_alloc(info.headerLen);
    let code, message;
    if (!at) { code = PUT_FAILED; message = "not enough memory"; }
    else { mem().set(bytes.subarray(0, info.headerLen), at); code = exp.install_ranged(info.headerLen, bytes.length); message = cstr(exp.store_message()); }
    rangedSrc = null;
    installOrigin = "shared";
    pageInstall = false;
    return await commit() ? { code, message } : { code: PUT_FAILED, message: "the browser could not store the cartridge" };
  }
  async function remove(key) {
    mem().set(enc.encode(key).subarray(0, KEY_MAX), exp.key_buf());
    mem()[exp.key_buf() + Math.min(enc.encode(key).length, KEY_MAX)] = 0;
    const code = exp.store_delete(), message = cstr(exp.store_message());
    return await commit() ? { code, message } : { code: -3, message: "the browser could not delete the cartridge" };
  }

  const history = id => !headOf(id) ? [] : [histKey(id, versionOf(headOf(id))), ...olderKeys(id)].map((key, i) => ({ key, version: parseHist(key).version, current: i === 0, origin: meta.get(i === 0 ? "p/" + id : key) ?? null }));

  // An install made inside the engine only queues its writes. The page must call settle() to finish them.
  const pending = () => ops.length > 0;
  const settle = async () => { await commit(); await refreshFree(); };
  const takeReceived = () => received.splice(0).filter(k => k.startsWith("p/") && !parseHist(k));

  function limits() { const i = exp.board_index(); USER_CAP = exp.board_num(i, 8); FILE_MAX = exp.board_num(i, 7); }

  // Holds a non-cart file until the launcher picks a program (docs/cart.md "User files"). onFileOpen gets programId null on refusal.
  function offer(bytes, name) {
    held = { bytes, name };
    const b = enc.encode(name).subarray(0, 255);
    mem().set(b, exp.pick_id());
    mem()[exp.pick_id() + b.length] = 0;
    exp.file_offer(bytes.length);
  }
  return { fingerprint, load, imports, bind: e => { exp = e; limits(); }, limits, bytes: bytesOf, entries, history, install, remove, pending, settle, takeReceived, offer, onFileOpen: fn => { fileOpen = fn; } };
})();
