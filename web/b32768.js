// base32768 (qntm/base32768, https://github.com/qntm/base32768): 15 bits per char, MSB first. The final partial group is padded with 1 bits.
"use strict";
const TCB32768 = (() => {
  const BITS = 15, SHORT_BITS = 7;
  const PAIRS = ["\u04A0\u04BF\u0500\u051F\u0680\u06BF\u0760\u079F\u07C0\u07DF\u1000\u101F\u10A0\u10BF\u1100\u115F\u1180\u119F\u11E0\u123F\u1260\u127F\u12E0\u12FF\u1320\u133F\u13A0\u13DF\u1420\u165F\u16A0\u16DF\u1780\u179F\u1820\u185F\u18C0\u18DF\u1980\u199F\u19E0\u19FF\u1A20\u1A3F\u1BC0\u1BDF\u1C00\u1C1F\u1D00\u1D1F\u21E0\u21FF\u22C0\u22DF\u2340\u23DF\u2400\u241F\u2500\u275F\u2780\u27BF\u2800\u297F\u29A0\u29BF\u2A20\u2A5F\u2A80\u2ABF\u2AE0\u2B5F\u2C00\u2C1F\u2C80\u2CDF\u2D00\u2D1F\u2D40\u2D5F\u2EA0\u2EDF\u31C0\u31DF\u3400\u4D9F\u4DC0\u9FBF\uA000\uA47F\uA4A0\uA4BF\uA500\uA5FF\uA640\uA65F\uA6A0\uA6DF\uA700\uA75F\uA780\uA79F\uA840\uA85F", "\u0180\u019F\u0240\u029F"];
  const repertoire = pairs => { const out = []; for (let i = 0; i < pairs.length; i += 2) for (let c = pairs.charCodeAt(i); c <= pairs.charCodeAt(i + 1); c++) out.push(String.fromCharCode(c)); return out; };
  const LONG = repertoire(PAIRS[0]), SHORT = repertoire(PAIRS[1]);
  const index = new Map();
  LONG.forEach((c, z) => index.set(c, [BITS, z]));
  SHORT.forEach((c, z) => index.set(c, [SHORT_BITS, z]));

  function encode(bytes) {
    const out = [];
    let z = 0, n = 0;
    for (const byte of bytes)
      for (let j = 7; j >= 0; j--) {
        z = (z << 1) | ((byte >> j) & 1);
        if (++n === BITS) { out.push(LONG[z]); z = 0; n = 0; }
      }
    if (n) {
      while (n !== BITS && n !== SHORT_BITS) { z = (z << 1) | 1; n++; }
      out.push((n === BITS ? LONG : SHORT)[z]);
    }
    return out.join("");
  }
  function decode(text) {
    const out = new Uint8Array(Math.floor(text.length * BITS / 8));
    let at = 0, acc = 0, nb = 0;
    for (let i = 0; i < text.length; i++) {
      const hit = index.get(text[i]);
      if (!hit) throw new Error("not a base32768 character at " + i);
      if (hit[0] !== BITS && i !== text.length - 1) throw new Error("short character before the end at " + i);
      for (let j = hit[0] - 1; j >= 0; j--) {
        acc = (acc << 1) | ((hit[1] >> j) & 1);
        if (++nb === 8) { out[at++] = acc; acc = 0; nb = 0; }
      }
    }
    if (acc !== (1 << nb) - 1) throw new Error("padding mismatch");
    return out.subarray(0, at);
  }
  const has = ch => index.has(ch);
  return { encode, decode, has };
})();
