"use strict";
const TCPaste = (() => {
  const SHARE_HEADER = "Tiny9 cart:", HEADER = /^\s*Tiny9 cart\s*:[ \t]*\r?\n?/i, MAX_FETCH = 4 << 20;
  const t = TCI18n.t, wanted = () => t("paste.wanted");
  const bad = message => ({ kind: "bad", message });

  const fromB64 = s => {
    try { return TCUtil.fromB64(s.replace(/-/g, "+").replace(/_/g, "/").replace(/=+$/, "")); }
    catch { return null; }
  };
  const toB64Url = bytes => TCUtil.toB64(bytes).replace(/\+/g, "-").replace(/\//g, "_").replace(/=+$/, "");
  const cart = bytes => TCCart.parse(bytes) ? { kind: "cart", bytes } : null;

  // The page of a file on GitHub is HTML that other sites cannot read. The file itself has another address.
  function rawAddress(url) {
    const file = url.hostname === "github.com" && /^\/([^/]+\/[^/]+)\/(?:blob|raw)\/(.+)$/.exec(url.pathname);
    if (file) return `https://raw.githubusercontent.com/${file[1]}/${file[2]}`;
    if (url.hostname === "gist.github.com" && /^\/[^/]+\/[0-9a-f]+\/?$/.test(url.pathname)) return `https://gist.githubusercontent.com${url.pathname.replace(/\/$/, "")}/raw`;
    return url.href;
  }
  function fromAddress(text) {
    let url;
    try { url = new URL(text); } catch { return bad(() => t("paste.notlink", wanted())); }
    const frag = /^#cart=([A-Za-z0-9_-]+)$/.exec(url.hash);
    if (frag) return cart(fromB64(frag[1]) ?? new Uint8Array(0)) ?? bad(() => t("paste.brokenlink"));
    const id = url.searchParams.get("cart");
    if (id && url.href.split(/[?#]/)[0] === pageUrl()) return { kind: "builtin", id };
    const src = url.searchParams.get("src");
    if (src) return /^https?:\/\//i.test(src) ? { kind: "fetch", url: src } : bad(() => t("paste.srcbad"));
    if (/^https?:$/.test(url.protocol)) return { kind: "fetch", url: rawAddress(url) };
    return bad(() => t("paste.linkbad"));
  }

  function detect(raw) {
    const text = raw.replace(/^\uFEFF/, "").trim().replace(HEADER, "").trim();
    if (!text) return bad(() => t("paste.empty", wanted()));
    if (/^(https?|file):\/\/\S+$/i.test(text)) return fromAddress(text);
    const packed = text.replace(/\s+/g, "");
    if (TCB32768.has(packed[0])) {
      let bytes = null;
      try { bytes = TCB32768.decode(packed); } catch { }
      return (bytes && cart(bytes)) ?? bad(() => t("paste.b32"));
    }
    if (/^[A-Za-z0-9+/_-]{16,}={0,2}$/.test(packed)) {
      const bytes = fromB64(packed);
      const head = fromB64(packed.slice(0, 8));                // A cut or changed cartridge keeps the TCRT header even with invalid base64. Other base64-like text is not a game.
      const magic = head && String.fromCharCode(...head.subarray(0, 4)) === "TCRT";
      return (bytes && cart(bytes)) ?? bad(() => t(magic ? "paste.b64" : "paste.unknown"));
    }
    if (/[=(]|--|\bfunction\b|\bend\b/.test(text)) return { kind: "lua", source: raw.replace(/^\uFEFF/, "") };
    return bad(() => t("paste.unknown"));
  }

  // An address inside a downloaded text is not followed.
  function detectFile(bytes, name) {
    const magic = String.fromCharCode(...bytes.subarray(0, 4));
    if (magic === "TCRT") return cart(bytes) ?? bad(() => t("paste.filebad"));
    if (/\.(ogg|oga|opus|wav)$/i.test(name) || magic === "OggS" || magic === "RIFF") return { kind: "sound" };
    const text = new TextDecoder().decode(bytes);
    if (/\.lua$/i.test(name) && text.trim()) return { kind: "lua", source: text.replace(/^\uFEFF/, "") };
    const found = detect(text);
    return found.kind === "fetch" ? bad(() => t("paste.onlylink")) : found;
  }

  const detectFetched = (bytes, url) => detectFile(bytes, new URL(url).pathname);
  async function fetchAddress(url) {                     // Returns the bytes. Throws an Error with a say() function, which returns one sentence in the current language.
    let res;
    try { res = await fetch(url); } catch { throw Object.assign(new Error("fetch failed"), { say: () => t("paste.fetch.net") }); }
    if (!res.ok) throw Object.assign(new Error("http " + res.status), { say: () => t("paste.fetch.status", res.status) });
    const bytes = new Uint8Array(await res.arrayBuffer());
    if (bytes.length > MAX_FETCH) throw Object.assign(new Error("too big"), { say: () => t("paste.fetch.big") });
    return bytes;
  }

  const pageUrl = () => location.href.split(/[?#]/)[0];
  const shareText = cartBytes => SHARE_HEADER + "\n" + TCB32768.encode(cartBytes);
  return { detect, detectFile, detectFetched, fetchAddress, shareText, pageUrl, toB64Url };
})();
