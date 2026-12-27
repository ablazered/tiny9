"""Checks the loading screen of the web page (web/boot.js) with a local server that delays the page.
Standalone use: python web/tests/boot_check.py"""
import http.server
import threading

import lib

HALF = 0.5
BAR = "() => { const b = document.getElementById('boot'); return b && { role: b.getAttribute('role'), now: b.getAttribute('aria-valuenow'), text: b.textContent, inert: document.getElementById('panel').inert }; }"
INK = "() => { const c = document.getElementById('screen'), d = c.getContext('2d').getImageData(0, 0, c.width, c.height).data; let n = 0; for (let i = 0; i < d.length; i += 4) n += d[i] < 128; return n; }"


def check_boot(env) -> None:
    expect = env.expect
    page_bytes = (lib.ROOT.parent / "web/dist/index.html").read_bytes()
    last = page_bytes.rindex(b"<script>TCBoot.at(")
    rest = threading.Event()

    class Handler(http.server.BaseHTTPRequestHandler):
        def do_GET(self):
            whole = {"/held": page_bytes, "/half": page_bytes[:int(len(page_bytes) * HALF)], "/tail": page_bytes[:last + 1000]}.get(self.path, b"")
            self.send_response(200 if whole else 404)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(whole)))
            self.end_headers()
            first = int(len(page_bytes) * HALF) if self.path == "/held" else len(whole)
            self.wfile.write(whole[:first])
            self.wfile.flush()
            if self.path == "/held":
                rest.wait(30)
                self.wfile.write(whole[first:])

        def log_message(self, *args):
            pass

    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    base = f"http://127.0.0.1:{server.server_port}"
    ctx = env.ctx.browser.new_context(viewport={"width": 390, "height": 844}, locale="en-US")
    try:
        pg = ctx.new_page()
        pg.goto(base + "/held", wait_until="commit")
        pg.wait_for_function("p => +document.getElementById('boot')?.getAttribute('aria-valuenow') >= p", arg=HALF * 100 - 3, timeout=15000)
        bar = pg.evaluate(BAR)
        expect(bar["role"] == "progressbar" and HALF * 100 - 3 <= int(bar["now"]) <= HALF * 100 and bar["inert"] and pg.evaluate(INK) > 500,
               f"half of the page has come: the bar says {bar['now']}%, is drawn on the screen, the panel waits")
        pg.screenshot(path=str(lib.OUT / "web-boot.png"))
        rest.set()
        pg.wait_for_function("window.tc !== undefined", timeout=15000)
        expect(pg.evaluate("tc.programId()") == "launcher" and pg.evaluate(BAR) is None and not pg.evaluate("document.getElementById('panel').inert"), "the rest of the page: the launcher runs, no bar, the panel works")
        for path, name in (("/half", "in the middle"), ("/tail", "in its last script")):
            pg.goto(base + path)
            bar = pg.evaluate(BAR)
            expect(bar["role"] == "alert" and "loaded only partly" in bar["text"] and pg.evaluate(INK) > 200, f"a page cut {name}: {bar['text']!r}")
    finally:
        rest.set()
        ctx.close()
        server.shutdown()


if __name__ == "__main__":
    lib.standalone(check_boot)
