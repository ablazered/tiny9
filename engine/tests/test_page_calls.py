"""Check that a WASM program draws the same on the page (browser engine and wasm3) and in `tiny9 run`.
Usage: test_page_calls.py PAGE.html [TINY9]
Needs playwright."""
import pathlib, struct, subprocess, sys, tempfile, zlib
from playwright.sync_api import sync_playwright

ENGINE = pathlib.Path(__file__).resolve().parent.parent
page_file = pathlib.Path(sys.argv[1]).resolve(); tiny = sys.argv[2] if len(sys.argv) > 2 else str(ENGINE.parent / "cli/dist/tiny9-linux-x86_64")
work = pathlib.Path(tempfile.mkdtemp()); fails = 0
N = 13

def png_bits(path):
    d = path.read_bytes(); at, z = 8, b""
    while at < len(d):
        n, t = struct.unpack_from(">I4s", d, at); c = d[at + 8:at + 8 + n]; at += 12 + n
        if t == b"IHDR": w, h, depth, kind = struct.unpack_from(">IIBB", c)
        if t == b"IDAT": z += c
    assert depth == 1, "a shot is a 1-bit picture"
    raw, s = zlib.decompress(z), (w + 7) // 8; prev, rows = bytes(s), []
    for y in range(h):
        f, line = raw[y * (s + 1)], bytearray(raw[y * (s + 1) + 1:(y + 1) * (s + 1)])
        assert f in (0, 2), "filters of a shot"
        if f == 2: line = bytearray(a + b & 255 for a, b in zip(line, prev))
        prev = bytes(line); rows.append(prev)
    big = [int.from_bytes(r, "big") for r in rows[::2]]
    return [[b >> (s * 8 - 1 - 2 * x) & 1 for x in range(w // 2)] for b in big]

JS = """([b64, n]) => { const e = tc.exports, bytes = Uint8Array.from(atob(b64), c => c.charCodeAt(0)); tc.load("wasm", bytes, "pagecalls"); let t = 1e7; const out = [];
  e.advance(t); for (let i = 0; i < n; i++) { e.advance(t += 1000 / 60); const {w, h} = tc.board(); out.push(btoa(String.fromCharCode(...new Uint8Array(e.memory.buffer, e.screen(), w * h / 8)))); }
  return { out, native: tc.chip().native, error: tc.error() }; }"""
import base64
with sync_playwright() as p:
    b = p.chromium.launch(); pg = b.new_page(); errors = []; pg.on("pageerror", lambda e: errors.append(str(e)))
    for prog in ("gray_prog", "scene3_prog", "api_all"):
        wasm = work / (prog + ".wasm")
        subprocess.run(["sh", str(ENGINE / "tools/build_wasm_prog.sh"), str(ENGINE / f"tests/{prog}.c"), str(wasm)], check=True, capture_output=True)
        got = {}
        for native in (1, 0):
            pg.goto(page_file.as_uri() + f"?native={native}"); pg.wait_for_function("window.tc && tc.exports")
            r = pg.evaluate(JS, [base64.b64encode(wasm.read_bytes()).decode(), N]); got[native] = [base64.b64decode(x) for x in r["out"]]
            if r["native"] != native or r["error"]: fails += 1; print(f"FAIL {prog}: native={native} ran as {r['native']}, error {r['error']}")
        same = [i for i in range(N) if got[1][i] == got[0][i]]
        moving = len(set(got[0]))
        ok = len(same) == N and moving >= (1 if prog == "api_all" else 3); fails += not ok
        print("ok" if ok else "FAIL", f"{prog}: the browser's engine and wasm3 give {len(same)} of {N} equal pictures ({moving} different ones)")
        if prog == "api_all": continue                          # api_all exits when a keyboard is present, so `tiny9 run` gives a different result.
        out = work / prog; subprocess.run([tiny, "run", str(wasm), "--frames", str(N + 4), "--shots", ",".join(map(str, range(1, N + 4))), "--out", str(out)], check=True, capture_output=True)
        shots = [png_bits(out / f"f{i}.png") for i in range(1, N + 4)]
        w = len(shots[0][0]); bits = lambda s: [[s[y * (w // 8) + (x >> 3)] >> (7 - (x & 7)) & 1 for x in range(w)] for y in range(len(s) * 8 // w)]
        flip = lambda s: [[1 - v for v in r] for r in s]
        page, shots = [bits(s)[12:] for s in got[1]], [s[12:] for s in shots]                 # the page shows the caption of its menu button in the first 12 rows
        best = max((sum(a == c for a, c in zip(page[max(0, -k):], S[max(0, k):])), k) for k in range(-3, 4) for S in (shots, [flip(s) for s in shots]))
        ok = best[0] >= N - 3; fails += not ok
        print("ok" if ok else "FAIL", f"{prog}: {best[0]} pictures of the page are those of `tiny9 run`")
    if errors: fails += 1; print("FAIL page errors", errors[:3])
    b.close()
sys.exit(1 if fails else 0)
