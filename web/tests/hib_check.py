import subprocess
import sys

from lib import OUT, ROOT, standalone

HOLD = "window.requestAnimationFrame = () => 0;"
SCREEN_CRC = """(() => { const e = tc.exports, b = tc.board(), m = new Uint8Array(e.memory.buffer, e.screen(), b.w * b.h / 8); let c = 0 >>> 0;
  for (let i = 0; i < m.length; i++) { c = (Math.imul(c, 31) + m[i]) >>> 0; } return c; })()"""
RUN = """([from, n]) => { const out = []; for (let i = 1; i <= n; i++) { tc.exports.advance(from + i * 34); out.push(%s); } return out; }""" % SCREEN_CRC
FRAME = "tc.dbg(5)"
KEEP = "if (!window.name.startsWith('t9-keep-hib')) window.name = 't9-keep-hib'"      # Keeps the snapshots of this tab across page loads (see lib.ISOLATE_HIB).


def check_hib(env) -> None:
    expect = env.expect
    ctx = env.ctx.browser.new_context()                   # Use a new context because a snapshot depends on the settings and carts in localStorage, which other checks change.
    page = ctx.new_page()
    page.on("pageerror", lambda e: env.errors.append(f"hib: {e}"))
    page.add_init_script(KEEP)
    page.goto(env.page_url + "?cart=lua-example")
    page.wait_for_function("window.tc !== undefined", timeout=8000)
    page.wait_for_function(f"{FRAME} > 40", timeout=15000)
    page.evaluate("""async () => { const raf = window.requestAnimationFrame.bind(window); window.requestAnimationFrame = () => 0;
        await new Promise(done => raf(() => raf(done))); }""")
    frame0, crc0, now0 = page.evaluate(f"[{FRAME}, {SCREEN_CRC}, tc.lastNow()]")
    expect(frame0 > 30, f"hib: the game ran before the reload (frame {frame0})")
    mem0 = page.evaluate("(() => { window.__m0 = tc.exports.memory.buffer.slice(0); return 1; })()")
    control = page.evaluate(RUN, [now0, 120])
    expect(len(set(control)) > 3, "hib: the control run moves (the picture changes)")
    page.evaluate("(() => { new Uint8Array(tc.exports.memory.buffer).set(new Uint8Array(window.__m0)); return 1; })()")
    expect(page.evaluate(f"{SCREEN_CRC}") == crc0, "hib: the memory put back by the test is the state it took")
    expect(page.evaluate("tc.hibernate()"), "hib: the snapshot is committed to IndexedDB")      # Wait for the commit because a write that starts during page unload can be lost.
    page.add_init_script(HOLD)
    page.reload()
    page.wait_for_function("window.tc !== undefined", polling=50, timeout=8000)    # The default polling uses requestAnimationFrame, which is held. tc exists after the snapshot is restored.
    frame1, crc1 = page.evaluate(f"[{FRAME}, {SCREEN_CRC}]")
    expect(frame1 == frame0 and crc1 == crc0, f"hib: after the reload the same frame and the same picture (frame {frame0} -> {frame1}, crc {crc0:08x} -> {crc1:08x})")
    again = page.evaluate(RUN, [now0, 120])
    expect(again == control, f"hib: 120 frames after the reload are the 120 frames without it ({sum(a == b for a, b in zip(again, control))} of 120 equal)")
    page.close()

    check_native(env, ctx)

    page = ctx.new_page()
    page.on("pageerror", lambda e: env.errors.append(f"hib: {e}"))
    page.add_init_script(KEEP)
    page.goto(env.page_url + "?cart=lua-example")
    page.wait_for_function("window.tc !== undefined", timeout=8000)
    page.wait_for_function(f"{FRAME} > 20", timeout=15000)
    expect(page.evaluate("tc.hibernate()"), "hib: a snapshot of lua-example is committed")
    page.goto(env.page_url + "?cart=br8kout")
    page.wait_for_function("window.tc !== undefined", timeout=8000)
    expect("lua-example" not in page.evaluate("tc.programId()"), "hib: another address starts its own cart, not the snapshot")
    page.close()
    ctx.close()

    check_rebuilt(env)


def check_rebuilt(env) -> None:
    expect, path = env.expect, OUT / "hib-rebuilt.html"
    path.parent.mkdir(parents=True, exist_ok=True)
    def build(other):
        subprocess.run([sys.executable, str(ROOT.parent / "web/assemble.py"), str(ROOT.parent / "web/dist/engine.wasm"), str(path), str(ROOT / "build/web-carts/launcher.t9"),
                        "lua-example=" + str(ROOT / "build/web-carts/lua-example.t9"), "other=" + str(ROOT / "build/carts" / other)], check=True)
    def frame_after_reload(page):
        page.add_init_script(HOLD)
        page.reload()
        page.wait_for_function("window.tc !== undefined", polling=50, timeout=8000)
        return page.evaluate(FRAME)
    def snapshot(page):
        page.on("pageerror", lambda e: env.errors.append(f"hib rebuilt: {e}"))
        page.add_init_script(KEEP)
        page.goto(path.as_uri() + "?cart=lua-example")
        page.wait_for_function("window.tc !== undefined", timeout=8000)
        page.wait_for_function(f"{FRAME} > 40", timeout=15000)
        page.evaluate("""async () => { const raf = window.requestAnimationFrame.bind(window); window.requestAnimationFrame = () => 0;
            await new Promise(done => raf(() => raf(done))); }""")
        expect(page.evaluate("tc.hibernate()"), "hib rebuilt: the snapshot is committed")
        return page.evaluate(FRAME)
    ctx = env.ctx.browser.new_context()
    build("reversi.t9")
    page = ctx.new_page()
    frame0 = snapshot(page)
    build("reversi.t9")
    frame1 = frame_after_reload(page)
    expect(frame1 == frame0, f"hib rebuilt: the page built again from the same files puts the snapshot back (frame {frame0} -> {frame1})")
    page.close()
    page = ctx.new_page()
    frame0 = snapshot(page)
    build("minesweeper.t9")
    frame2 = frame_after_reload(page)
    expect(frame2 < 5, f"hib rebuilt: the page built with another built-in cart starts afresh (frame {frame0} -> {frame2})")
    page.close()
    ctx.close()


def check_native(env, ctx) -> None:
    expect = env.expect
    page = ctx.new_page()
    page.on("pageerror", lambda e: env.errors.append(f"hib native: {e}"))
    page.add_init_script(KEEP)
    page.goto(env.page_url + "?cart=br8kout")
    page.wait_for_function("window.tc !== undefined", timeout=8000)
    expect(page.evaluate("TCNative.active()"), "hib native: br8kout runs in the browser's own engine")
    page.keyboard.press("z")
    page.wait_for_function(f"{FRAME} > 80", timeout=15000)
    page.evaluate("""async () => { const raf = window.requestAnimationFrame.bind(window); window.requestAnimationFrame = () => 0;
        await new Promise(done => raf(() => raf(done))); }""")
    frame0, crc0, now0 = page.evaluate(f"[{FRAME}, {SCREEN_CRC}, tc.lastNow()]")
    page.evaluate("(() => { window.__m0 = tc.exports.memory.buffer.slice(0); window.__n0 = TCNative.snapshot(); return 1; })()")
    expect(page.evaluate("window.__n0 !== null && window.__n0.memory.used.length > 0"), "hib native: the program's memory, globals and module are in the snapshot")
    control = page.evaluate(RUN, [now0, 120])
    expect(len(set(control)) > 3, "hib native: the control run moves (the picture changes)")
    page.evaluate("(() => { new Uint8Array(tc.exports.memory.buffer).set(new Uint8Array(window.__m0)); return TCNative.restore(window.__n0); })()")
    expect(page.evaluate(SCREEN_CRC) == crc0, "hib native: the memory put back by the test is the state it took")
    again = page.evaluate(RUN, [now0, 120])
    expect(again == control, f"hib native: 120 frames in a new instance are the 120 frames of the old one ({sum(a == b for a, b in zip(again, control))} of 120 equal)")
    page.evaluate("(() => { new Uint8Array(tc.exports.memory.buffer).set(new Uint8Array(window.__m0)); return TCNative.restore(window.__n0); })()")
    expect(page.evaluate("tc.hibernate()"), "hib native: the snapshot is committed to IndexedDB")
    page.add_init_script(HOLD)
    page.reload()
    page.wait_for_function("window.tc !== undefined", polling=50, timeout=8000)
    frame1, crc1 = page.evaluate(f"[{FRAME}, {SCREEN_CRC}]")
    expect(page.evaluate("TCNative.active()") and frame1 == frame0 and crc1 == crc0, f"hib native: after the reload the emulator is back at the same frame and picture (frame {frame0} -> {frame1}, crc {crc0:08x} -> {crc1:08x})")
    after = page.evaluate(RUN, [now0, 120])
    expect(after == control, f"hib native: 120 frames after the reload are the 120 frames without it ({sum(a == b for a, b in zip(after, control))} of 120 equal)")
    expect(page.evaluate("document.getElementById('note').hidden"), "hib native: no 'progress is not kept' line after a restored emulator")
    page.close()


if __name__ == "__main__":
    standalone(check_hib)
