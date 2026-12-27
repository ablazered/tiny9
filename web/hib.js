// Page hibernation: saves the engine's whole WebAssembly memory in IndexedDB and restores the memory on the next load.
"use strict";
const TCHib = (() => {
  const DB_NAME = "tiny9-hib", STORE = "snap", SLOT = "state", PAGE = 65536;
  let db = null, exp = null, build = "", skip = () => false;
  const request = r => new Promise((ok, fail) => { r.onsuccess = () => ok(r.result); r.onerror = () => fail(r.error); });
  const where = () => location.search;
  const settings = () => (localStorage.getItem("tc-settings-v1") || "") + "|" + TCCarts.fingerprint();

  async function open() {
    return new Promise((ok, fail) => {
      const o = indexedDB.open(DB_NAME, 1);
      o.onupgradeneeded = () => o.result.createObjectStore(STORE);
      o.onsuccess = () => ok(o.result);
      o.onerror = () => fail(o.error);
    });
  }
  async function start(exports, skipNow) {
    exp = exports; skip = skipNow; build = TC_PAGE_ID;
    try { db = await open(); } catch (e) { db = null; console.warn("hibernation is unavailable:", e.name || e); }
  }
  // Only nonzero 4 KB blocks are stored. The write must be small because the page can close before the write finishes.
  const BLOCK = 4096;
  function pack(buffer) {
    const w = new Uint32Array(buffer), per = BLOCK / 4, used = [];
    for (let b = 0; b < w.length / per; b++) {
      for (let i = b * per, end = i + per; i < end; i++) if (w[i] !== 0) { used.push(b); break; }
    }
    const blocks = new Uint8Array(used.length * BLOCK), src = new Uint8Array(buffer);
    used.forEach((b, i) => blocks.set(src.subarray(b * BLOCK, (b + 1) * BLOCK), i * BLOCK));
    return { length: buffer.byteLength, used: Uint32Array.from(used), blocks };
  }
  function unpack(u8, p) {
    u8.fill(0);
    p.used.forEach((b, i) => u8.set(p.blocks.subarray(i * BLOCK, (i + 1) * BLOCK), b * BLOCK));
  }
  const key = board => build + ":" + board;
  const LOST = "tc-hib-lost";
  function mark(lost) { try { if (lost) sessionStorage.setItem(LOST, "1"); else sessionStorage.removeItem(LOST); } catch { } }
  function wasLost() { try { const v = sessionStorage.getItem(LOST) === "1"; sessionStorage.removeItem(LOST); return v; } catch { return false; } }
  function forget() { if (db) { const tx = db.transaction(STORE, "readwrite"); tx.objectStore(STORE).delete(SLOT); } }

  // Call between two frames. The memory copy is synchronous because the page can close immediately. Resolves to true if the write is committed.
  function save(board, lastNow) {
    if (!db) return Promise.resolve(false);
    if (skip()) { forget(); mark(true); return Promise.resolve(false); }
    mark(false);
    exp.save_flush();
    const tx = db.transaction(STORE, "readwrite");
    tx.objectStore(STORE).put({ key: key(board), where: where(), settings: settings(), lastNow, ...pack(exp.memory.buffer), native: TCNative.snapshot() }, SLOT);
    return new Promise(ok => {
      tx.oncomplete = () => ok(true);
      tx.onerror = tx.onabort = () => { console.warn("snapshot not stored:", tx.error?.name || tx.error); ok(false); };
    });
  }

  // Replaces all memory. Returns { lastNow, native } or null. The caller must restore native (browser engine program state) if set.
  async function restore(board) {
    if (!db || location.hash || skip()) return null;
    let s;
    try { s = await request(db.transaction(STORE).objectStore(STORE).get(SLOT)); } catch (e) { return null; }
    forget();                                                    // Each snapshot is used only once, so a failed restore is not repeated.
    if (!s || s.key !== key(board) || s.where !== where() || s.settings !== settings() || !(s.used instanceof Uint32Array)) return null;
    const have = exp.memory.buffer.byteLength;
    if (s.length > have) exp.memory.grow((s.length - have) / PAGE);
    unpack(new Uint8Array(exp.memory.buffer), s);
    return { lastNow: s.lastNow, native: s.native || null };
  }
  return { start, save, restore, forget, wasLost, pack, unpack };
})();
