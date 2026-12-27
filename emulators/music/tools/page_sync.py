#!/usr/bin/env python3
"""Compare when the built page's music player shows a hit's row with when the hit is heard, in headless Chromium.
Usage: page_sync.py OUTDIR  (run from engine/, after ./t9 build)"""
import json, os, sys
sys.path.insert(0, os.path.join(os.path.dirname(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "..", "web", "tests"))
import music_sync
from playwright.sync_api import sync_playwright
from lib import PAGE, rafs, tap_key

INIT = """(() => {
  window.__blocks = []; window.__pb = 0; window.__frames = []; window.__lat = [];
  const mk = AudioContext.prototype.createScriptProcessor;
  AudioContext.prototype.createScriptProcessor = function (...a) {
    window.__actx = this;
    const node = mk.apply(this, a);
    Object.defineProperty(node, 'onaudioprocess', { set(f) { this._f = e => { window.__pb = e.playbackTime; f(e);
      const a = e.outputBuffer.getChannelData(0), n = a.length; let k = -1; for (let i = 0; i < n; i++) if (Math.abs(a[i]) > 1500 / 32768) { k = i; break; }
      const c = window.__actx; window.__blocks.push({ pb: e.playbackTime, n, k, lat: (c.outputLatency || c.baseLatency || 0), sr: c.sampleRate, act: c.currentTime }); }; node.addEventListener('audioprocess', this._f); }, get() { return this._f; } });
    return node;
  };
})()"""
HOOK = """() => {
  const ctx = window.__actx;
  const cv = document.getElementById('screen'), c2 = cv.getContext('2d');
  const loop = ts => {
    const o = ctx.getOutputTimestamp();
    const sy = cv.height / window.tc.board().h, band = c2.getImageData(0, Math.round(19 * sy), cv.width, Math.max(1, Math.round(10 * sy))).data;
    let h = 0; for (let i = 0; i < band.length; i += 4) h = (h * 31 + band[i]) | 0;
    window.__frames.push({ h, at: o.contextTime + (ts - o.performanceTime) / 1000 });
    requestAnimationFrame(loop);
  };
  requestAnimationFrame(loop);
}"""


def main(out):
    os.makedirs(out, exist_ok=True)
    mod = os.path.join(out, "sync.mod")
    music_sync.make_mod(mod)
    data = list(open(mod, "rb").read())
    with sync_playwright() as p:
        b = p.chromium.launch(args=["--autoplay-policy=no-user-gesture-required"])
        ctx = b.new_context(viewport={"width": 390, "height": 844})
        ctx.add_init_script(INIT)
        pg = ctx.new_page()
        pg.goto(PAGE)
        pg.wait_for_function("window.tc !== undefined", timeout=8000)
        pg.mouse.click(100, 100)
        pg.evaluate("a => window.tc.offerFile(Uint8Array.from(a), 'sync.mod', 'music')", data)
        pg.wait_for_function("() => window.tc.programId() === 'launcher'", timeout=8000)
        rafs(pg, 20)
        for _ in range(6):
            if pg.evaluate("window.tc.programId()").startswith("music"): break
            tap_key(pg, "z"); rafs(pg, 20)
        print("program:", pg.evaluate("window.tc.programId()"))
        rafs(pg, 10)
        pg.evaluate(HOOK)
        pg.evaluate("window.__frames.length = 0; window.__blocks.length = 0")
        for _ in range(4):                                       # The z key is button A (play). A notice on screen can consume a press, so the loop retries.
            tap_key(pg, "z"); rafs(pg, 15)
            if pg.evaluate("window.__blocks.some(b => b.k >= 0) || window.__blocks.length && false"): break
            print("frame", pg.evaluate("window.tc.dbg(5)"), "blocks with sound:", pg.evaluate("window.__blocks.filter(b => b.k >= 0).length"))
        print("error:", pg.evaluate("window.tc.error()"), "frame", pg.evaluate("window.tc.dbg(5)"))
        pg.wait_for_timeout(1500); pg.screenshot(path=os.path.join(out, "page1.png"))
        pg.wait_for_timeout(7500)
        pg.screenshot(path=os.path.join(out, "page.png"))
        r = pg.evaluate("() => ({ blocks: window.__blocks, frames: window.__frames, state: window.__actx && window.__actx.state, pos: window.tc.dbg(5) })")
        b.close()
    json.dump(r, open(os.path.join(out, "page_sync.json"), "w"))
    blocks = [x for x in r["blocks"]]
    hits = []
    quiet = True
    for x in blocks:
        if x["k"] >= 0 and quiet:
            hits.append(x["pb"] + x["k"] / x["sr"])
        quiet = x["k"] < 0
    changes = [i for i in range(1, len(r["frames"])) if r["frames"][i]["h"] != r["frames"][i - 1]["h"]]
    print("context state:", r["state"], " blocks:", len(blocks), " latency reported: %.1f ms" % (1000 * (blocks[-1]["lat"] if blocks else 0)), " block %.1f ms" % (1000 * 2048 / (blocks[-1]["sr"] if blocks else 1)))
    print("hits found:", len(hits), " header changes:", len(changes))
    if len(hits) < 2 or len(changes) < 2:
        print("not enough events to compare"); return 1
    times = [r["frames"][i]["at"] for i in changes]
    diffs = []
    for n, t in enumerate(hits[:4]):                              # Hit n is on row 16 * n, shown at change number 16 * n.
        if n == 0 or 16 * n >= len(times): continue
        diffs.append((times[16 * n] - t) * 1000)
        print("row %2d: heard at %.3f s, shown at %.3f s: picture %+.1f ms" % (16 * n, t, times[16 * n], diffs[-1]))
    worst = max(abs(d) for d in diffs)
    print("worst |picture - heard| %.1f ms" % worst)
    return 0 if worst < 33.3 else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
