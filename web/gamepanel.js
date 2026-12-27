"use strict";
const TCGamePanel = (() => {
  const SLOW_WINDOW = 30;
  const $ = id => document.getElementById(id);
  let host = null, last = null, panelId = null, watch = { id: null, userLua: false, samples: [], shown: false };
  const bind = h => { host = h; $("game-copy").addEventListener("click", copyAi); };
  const remember = (id, source) => { last = { id, source }; };

  const lineParts = source => source.split(/\r\n|\r|\n/);
  const oneLine = s => s.replace(/\s+/g, " ").trim();
  function showPanel(id, title, body, trace, aiText) {       // title and body are each a string or a function of the language.
    panelId = id;
    TCI18n.text($("game-error-title"), title);
    TCI18n.text($("game-error-code"), body);
    $("game-error-trace").textContent = trace;
    $("game-error-trace").hidden = !trace;
    $("game-ai-text").value = aiText;
    TCI18n.text($("game-copy-status"), null);
    $("game-error").hidden = false;
  }
  function clear() { panelId = null; $("game-error").hidden = true; }

  const isUserLua = id => { const b = id && id !== "launcher" ? host.cartBytes("p/" + id) : null; return !!b && b[5] === TCCart.TYPE_LUA; };
  async function sourceOf(id) {
    if (last?.id === id) return last.source;
    const info = await TCCart.readCart(host.cartBytes("p/" + id));
    return info?.source ?? null;
  }

  async function errorChanged(msg) {
    if (!msg) { clear(); return; }
    const id = host.programId();
    if (!msg.startsWith("lua: ") || !isUserLua(id)) return;
    const full = (host.errorDetail() ?? msg.replace(/^lua: /, "")).replace(/\t/g, "  ");
    const cut = full.indexOf("\nstack traceback:"), head = cut < 0 ? full : full.slice(0, cut), trace = cut < 0 ? "" : full.slice(cut + 1);
    const m = /^prog:(\d+): ([\s\S]*)$/.exec(head), tl = /prog:(\d+):/.exec(trace);
    const lineNo = m ? +m[1] : tl ? +tl[1] : 0, text = oneLine(m ? m[2] : head);
    const source = await sourceOf(id);
    if (host.programId() !== id) return;
    const lines = source === null ? [] : lineParts(source);
    let around = "";
    if (lineNo > 0 && lineNo <= lines.length)
      for (let n = Math.max(1, lineNo - 1); n <= Math.min(lines.length, lineNo + 1); n++)
        around += (n === lineNo ? "> " : "  ") + String(n).padStart(4) + " | " + lines[n - 1].slice(0, 120) + "\n";
    const code = lineNo > 0 && lineNo <= lines.length ? oneLine(lines[lineNo - 1]).slice(0, 200) : "";
    const ai = `My game for the Tiny9 console fails with: ${text}${lineNo ? ` at line ${lineNo}` + (code ? `: ${code}` : "") : ""}. Fix it and send the whole file again.`;
    showPanel(id, () => lineNo ? TCI18n.t("err.line", lineNo) : TCI18n.t("err.plain"), text + (around ? "\n\n" + around.trimEnd() : ""), trace, ai);
  }

  // "Too slow": the estimated frame time of the user's Lua game on the chip, averaged over SLOW_WINDOW frames, exceeds the frame period.
  function frame() {
    const id = host.programId();
    if (panelId !== null && id !== panelId) clear();
    if (id !== watch.id) watch = { id, userLua: isUserLua(id), samples: [], shown: false };
    const c = watch.userLua && !watch.shown ? host.chip() : null;
    if (!c || !c.fps || host.errorText()) return;
    watch.samples.push(c.ms);
    if (watch.samples.length < SLOW_WINDOW) return;
    watch.samples.shift();
    const ms = watch.samples.reduce((a, b) => a + b, 0) / SLOW_WINDOW, budget = 1000 / c.fps;
    if (ms <= budget) return;
    watch.shown = true;
    const f = v => v.toFixed(1), text = `about ${f(ms)} ms per frame on the console chip (estimate), but the budget is ${f(budget)} ms at ${c.fps} frames per second`;
    showPanel(id, () => TCI18n.t("err.slow"), () => TCI18n.t("err.slow.body", TCI18n.decimal(f(ms)), TCI18n.decimal(f(budget)), c.fps), "",
      `My game for the Tiny9 console is too slow: ${text}. Make update and draw cheaper and send the whole file again.`);
  }

  async function copyAi() {
    const ta = $("game-ai-text"), st = $("game-copy-status");
    try { await navigator.clipboard.writeText(ta.value); TCI18n.text(st, () => TCI18n.t("copied")); }
    catch {
      ta.select();
      const ok = document.execCommand("copy");
      TCI18n.text(st, () => TCI18n.t(ok ? "copied" : "copy.manual"));
    }
  }


  return { bind, remember, clear, isUserLua, errorChanged, frame };
})();
