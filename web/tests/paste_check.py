"""The base32768 checks use the published test vectors."""
import base64
import http.server
import json
import os
import pathlib

import lib  # noqa: E402
import random
import threading
import urllib.parse
from lib import rafs  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parents[2] / "engine"
LANG = "ru" if os.environ.get("TINY9_LANG") == "ru" else "en"
LOCALE = "ru-RU" if LANG == "ru" else "en-US"


def W(en: str, ru: str) -> str:
    return ru if LANG == "ru" else en


# The test game must pass the automatic page check (web/check.js): movement, button response and drawing across the screen.
LUA = ("-- id: {id}\n-- name: {name}\n-- how: Move the box\n-- controls: left/right=move\nlocal x = 0\nfunction _init() end\n"
       "function _update() x = (x + (btn(1) and 3 or 1)) % 380 end\nfunction _draw() cls(0) rectfill(x, 100, x + 19, 119, 7) print('{tag}', 4, 4) end\n")
CANVAS_PNG = "document.getElementById('screen').toDataURL()"


class Serve:
    def __init__(self, files: dict[str, bytes]):
        class Handler(http.server.BaseHTTPRequestHandler):
            def do_GET(self):
                body = files.get(self.path)
                self.send_response(404 if body is None else 200)
                self.send_header("Access-Control-Allow-Origin", "*")
                self.end_headers()
                self.wfile.write(body or b"")

            def log_message(self, *args):
                pass
        self.httpd = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)

    def __enter__(self):
        threading.Thread(target=self.httpd.serve_forever, daemon=True).start()
        self.base = f"http://127.0.0.1:{self.httpd.server_address[1]}"
        return self

    def __exit__(self, *exc):
        self.httpd.shutdown()
        self.httpd.server_close()


class Env:
    def __init__(self, ctx, page_url, expect, tap_key, errors):
        self.ctx, self.page_url, self.expect, self.tap_key, self.errors = ctx, page_url, expect, tap_key, errors

    def page(self, url, name):
        pg = self.ctx.new_page()
        pg.on("pageerror", lambda e: self.errors.append(f"{name}: {e}"))
        pg.goto(url)
        pg.wait_for_function("window.tc !== undefined", timeout=8000)
        rafs(pg, 18)
        return pg

    @staticmethod
    def entry(pg, key):
        return next((e for e in pg.evaluate("tc.entries()") if e["key"] == key), None)

    @staticmethod
    def status(pg):
        return pg.inner_text("#game-status")

    @staticmethod
    def cart(pg, id, name, tag, version=1):
        return bytes(pg.evaluate("async ([i, n, s, v]) => Array.from(await TCCart.packLua(i, n, s, v))", [id, name, LUA.format(id=id, name=name, tag=tag), version]))

    @staticmethod
    def b32(pg, data):
        return pg.evaluate("b => TCB32768.encode(Uint8Array.from(b))", list(data))

    @staticmethod
    def delete(pg, *ids):
        for i in ids:
            pg.evaluate("k => tc.storeDelete(k)", "p/" + i)

    @staticmethod
    def settle(pg):
        pg.wait_for_function("document.getElementById('game-status').textContent !== ''", timeout=45000)
        if pg.is_visible("#game-check-play"):
            pg.click("#game-check-play")

    @staticmethod
    def paste(pg, text, wait=500, play_anyway=False):
        pg.evaluate("document.getElementById('game-status').textContent = ''")
        pg.fill("#game-code", text)
        pg.click("#game-run")
        pg.wait_for_function("document.getElementById('game-status').textContent !== ''", timeout=45000)
        if play_anyway:
            Env.settle(pg)
        if wait:
            rafs(pg, max(1, round(wait * 0.06)))

    def confirm_and_run(self, pg, id, label):
        self.expect(pg.is_visible("#game-confirm") and W("Install", "Установить") in pg.inner_text("#game-confirm-text"), f"{label}: asks before installing")
        self.tap_key(pg, "z")
        try:
            pg.wait_for_function("i => tc.programId() === i", arg=id, timeout=4000)
        except Exception:
            pass
        e = self.entry(pg, "p/" + id)
        self.expect(pg.evaluate("tc.programId()") == id and pg.evaluate("tc.error()") is None and e is not None and e["origin"] == "shared",
                    f"{label}: installed as shared and running ({self.status(pg)!r})")


def check_paste(env):
    page_url = env.page_url
    page = env.page(page_url, "paste")

    # The base32768 test vectors are the published ones.
    vec = json.loads((ROOT.parent / "web/tests/b32768-vectors.json").read_text(encoding="utf-8"))
    result = page.evaluate("""v => {
        const out = { bad: 0, enc: 0, dec: 0, pairs: v.pairs.length, badFailed: [] };
        for (const c of v.pairs) {
          const bin = Uint8Array.from(atob(c.bin), ch => ch.charCodeAt(0));
          if (TCB32768.encode(bin) === c.txt) out.enc++;
          const back = TCB32768.decode(c.txt);
          if (back.length === bin.length && back.every((b, i) => b === bin[i])) out.dec++;
        }
        for (const c of v.bad) { try { TCB32768.decode(c.txt); out.badFailed.push(c.name); } catch { out.bad++; } }
        return out;
      }""", vec)
    env.expect(result["enc"] == result["pairs"] == result["dec"] and result["bad"] == len(vec["bad"]) and not result["badFailed"],
           f"base32768: {result['pairs']} published vectors encode and decode, {result['bad']} bad inputs are refused")
    rnd = random.Random(42069)
    rt = page.evaluate("""seed => { let x = seed, fails = 0, total = 0;
        const next = () => (x = (x * 1103515245 + 12345) >>> 0) >>> 8 & 255;
        for (let len = 0; len < 600; len++) { const d = Uint8Array.from({ length: len }, next); const s = TCB32768.encode(d), back = TCB32768.decode(s);
          total++; if (back.length !== len || back.some((b, i) => b !== d[i])) fails++; }
        return { fails, total }; }""", rnd.randrange(1 << 31))
    env.expect(rt["fails"] == 0, f"base32768: {rt['total']} random round trips (lengths 0..599)")
    data = list(rnd.randbytes(3000))
    norm = page.evaluate("""d => { const s = TCPaste.shareText(Uint8Array.from(d)); const same = ["NFC", "NFD", "NFKC", "NFKD"].map(f => s.normalize(f) === s);
        const json = JSON.parse(JSON.stringify({ text: s })).text === s;
        const back = TCB32768.decode(s.replace(/^Tiny9 cart:\\s*/, "")); return { same, json, ok: back.length === d.length && back.every((b, i) => b === d[i]), len: s.length, units: [...s].length }; }""", data)
    env.expect(all(norm["same"]) and norm["json"] and norm["ok"] and norm["len"] == norm["units"],
           f"base32768 text survives NFC/NFD/NFKC/NFKD, a JSON round trip and decodes back ({norm['len']} chars; a check in a real messenger is pending)")

    forms = {}
    base = env.cart(page, "chk-form", "Chk Form", "form")
    std, url = base64.b64encode(base).decode(), base64.urlsafe_b64encode(base).decode().rstrip("=")
    forms["base64 with line breaks"] = "\n".join(std[i:i + 76] for i in range(0, len(std), 76))
    forms["base64url without padding, with spaces"] = " ".join(url[i:i + 40] for i in range(0, len(url), 40))
    text32 = env.b32(page, base)
    forms["base32768"] = text32
    forms["base32768 with the header and line breaks"] = "Tiny9 cart:\n" + "\n".join(text32[i:i + 60] for i in range(0, len(text32), 60))
    forms["share link (#cart=)"] = page_url + "#cart=" + url
    for label, text in forms.items():
        env.delete(page, "chk-form")
        env.paste(page, text)
        env.confirm_and_run(page, "chk-form", f"paste {label}")
    page.screenshot(path=str(lib.OUT / "web-paste-confirm.png"))

    env.delete(page, "chk-lua")
    env.paste(page, LUA.format(id="chk-lua", name="Chk Lua", tag="lua"), 700)
    e = env.entry(page, "p/chk-lua")
    env.expect(page.evaluate("tc.programId()") == "chk-lua" and not page.is_visible("#game-confirm") and e and e["origin"] == "local", "paste Lua source: runs at once, origin local")

    wrong = [("", W("Nothing to run", "Запускать нечего")), ("hello", W("This is not a game", "Это не игра")), (std[:len(std) // 2], W("game in base64", "Tiny9 в base64")), (text32[:len(text32) // 2], W("copied as text, but", "в виде текста, но")),
             ("file:///etc/passwd", W("not supported", "не подходит")), (page_url + "#cart=AAAA", W("no complete game", "не хватает части игры")), ("https://", W("This is not a game", "Это не игра")), ("https://%", W("not a link", "не ссылка"))]
    before = len(page.evaluate("tc.entries()"))
    for text, want in wrong:
        env.paste(page, text, 250)
        s = env.status(page)
        env.expect(want in s and "\n" not in s and s.count(". ") <= 1 and not any(w in s for w in ("Error", "Traceback", "undefined", "stack", "TypeError")) and not page.is_visible("#game-confirm"),
               f"wrong input {text[:18]!r}: {s!r}")
    env.expect(len(page.evaluate("tc.entries()")) == before, "wrong input installs nothing")
    page.screenshot(path=str(lib.OUT / "web-paste-wrong.png"))

    out = ROOT / "build/check"
    out.mkdir(parents=True, exist_ok=True)
    (out / "f.lua").write_text(LUA.format(id="chk-flua", name="F Lua", tag="f"), encoding="utf-8")
    (out / "f.t9").write_bytes(env.cart(page, "chk-ft9", "F T9", "t"))
    (out / "f.txt").write_text("Tiny9 cart:\n" + env.b32(page, env.cart(page, "chk-ftxt", "F Txt", "x")), encoding="utf-8")
    (out / "f64.txt").write_text(base64.b64encode(env.cart(page, "chk-f64", "F 64", "y")).decode() + "\n", encoding="utf-8")
    (out / "f.bin").write_bytes(b"\x00\x01 not a cart")
    for name, id in (("f.lua", "chk-flua"), ("f.t9", "chk-ft9"), ("f.txt", "chk-ftxt"), ("f64.txt", "chk-f64")):
        env.delete(page, id)
        page.set_input_files("#game-file", str(out / name))
        try:
            page.wait_for_function("i => tc.programId() === i", arg=id, timeout=4000)
        except Exception:
            pass
        e = env.entry(page, "p/" + id)
        env.expect(page.evaluate("tc.programId()") == id and e and e["origin"] == "shared", f"file {name}: installed (origin shared) and running ({env.status(page)!r})")
    page.set_input_files("#game-file", str(out / "f.bin"))
    page.wait_for_function("() => tc.programId() === 'launcher'", timeout=8000)
    env.expect(page.evaluate("tc.programId()") == "launcher", "file of another kind: the launcher asks which program opens it")
    env.tap_key(page, "x")

    lua_src, cart9 = LUA.format(id="chk-src", name="Chk Src", tag="s"), env.cart(page, "chk-srct", "Chk SrcT", "t")
    files = {"/g.lua": lua_src.encode(), "/g.t9": cart9, "/g.txt": ("Tiny9 cart:\n" + env.b32(page, cart9)).encode(), "/junk.txt": b"just words"}
    with Serve(files) as srv:
        for path, id in (("/g.lua", "chk-src"), ("/g.t9", "chk-srct"), ("/g.txt", "chk-srct")):
            env.delete(page, "chk-src", "chk-srct")
            sp = env.page(page_url + "?src=" + urllib.parse.quote(srv.base + path, safe=""), "src")
            rafs(sp, 36)
            env.expect("src=" not in sp.evaluate("location.href"), f"?src={path}: the parameter is removed from the address")
            env.confirm_and_run(sp, id, f"?src={path}")
            sp.close()
        env.delete(page, "chk-src")
        env.paste(page, srv.base + "/g.lua", 700)
        env.confirm_and_run(page, "chk-src", "an address pasted into the box")
        for path, want in (("/missing.lua", "404"), ("/junk.txt", W("This is not a game", "Это не игра"))):
            env.paste(page, srv.base + path, 700)
            env.expect(want in env.status(page) and not page.is_visible("#game-confirm"), f"address {path}: {env.status(page)!r}")
        closed = srv.base
    env.paste(page, closed + "/g.lua", 900)
    env.expect(W("Could not load", "Не удалось загрузить") in env.status(page), f"server not reachable: {env.status(page)!r}")
    sp = env.page(page_url + "?src=file%3A%2F%2F%2Ftmp%2Fx.lua", "src-file")
    rafs(sp, 18)
    env.expect("http" in env.status(sp) and not sp.is_visible("#game-confirm"), f"?src=file://: {env.status(sp)!r}")
    sp.close()

    hp = env.page(page_url, "help")
    hp.fill("#game-code", "")                                 # the draft of the checks above
    hp.click("#add-help-btn")
    env.expect(hp.is_visible("#add-help") and hp.is_visible("#add-example") and "#cart=" in hp.inner_text("#add-help"), "help: the ? shows what can be pasted, with an example of a link")
    hp.click("#add-example")
    hp.click("#game-run")
    hp.wait_for_function("tc.programId() === 'smallest-lua-game'", timeout=20000)
    env.expect(not hp.is_visible("#add-example"), "help: the example runs, and code in the box is not replaced")
    same = hp.input_value("#game-code") == (ROOT.parent / "examples/smallest-lua-game.lua").read_text(encoding="utf-8")
    env.expect(same, "help: the example is examples/smallest-lua-game.lua")
    raw = "https://raw.githubusercontent.com/"
    prompt = hp.inner_text("#ai-prompt")
    hp.context.grant_permissions(["clipboard-read", "clipboard-write"])
    hp.click("#ai-copy")
    hp.wait_for_function("document.getElementById('ai-copy').title === TCI18n.t('copied')", timeout=4000)
    env.expect(raw in prompt and prompt.split()[1].endswith("/main/ai/skill/make-tiny9-game/SKILL.md") and "Tiny9" in prompt.split("\n\n")[1] and prompt.endswith(".") and hp.evaluate("navigator.clipboard.readText()").replace("\r", "") == prompt, f"the prompt for the AI is on the page and is copied: {prompt!r}")
    hp.click("#ai-roll")
    hp.wait_for_function("was => document.getElementById('ai-prompt').innerText !== was", arg=prompt, timeout=4000)
    env.expect(hp.inner_text("#ai-prompt").split("\n\n")[0] == prompt.split("\n\n")[0], "the die gives another idea in the same prompt")
    prompt = hp.inner_text("#ai-prompt")
    hp.check("#ai-graphics")
    env.expect(hp.inner_text("#ai-prompt").startswith(prompt) and "/ai/prompts/advanced-graphics.md" in hp.inner_text("#ai-prompt"), "the graphics box adds its page to the prompt and keeps the idea")
    hp.uncheck("#ai-graphics")
    env.expect(hp.inner_text("#ai-prompt") == prompt, "without the box the prompt is as before")
    for link, want in (("https://github.com/a/b/blob/main/x/g.lua", raw + "a/b/main/x/g.lua"), ("https://gist.github.com/me/0123abcd", "https://gist.githubusercontent.com/me/0123abcd/raw"), (raw + "a/b/main/g.lua", raw + "a/b/main/g.lua")):
        env.expect(hp.evaluate("a => TCPaste.detect(a).url", link) == want, f"{link} is read from {want}")
    hp.click("#game-clear")
    env.expect(hp.input_value("#game-code") == "" and not hp.is_visible("#game-clear") and hp.evaluate("!localStorage.getItem('tc-draft-v1')"), "the box is cleared with its button, and the draft too")
    hp.keyboard.press("Control+z")
    env.expect("Smallest Lua game" in hp.input_value("#game-code") and hp.is_visible("#game-clear"), "Ctrl+Z brings the text back")
    hp.click("#game-clear")
    hp.close()
    bp = env.page(page_url + "?cart=lua-example", "built-in")
    bp.click("#game-share")
    rafs(bp, 24)
    link = bp.input_value("#game-share-url")
    env.expect(link == page_url + "?cart=lua-example" and not bp.is_visible("#game-share-text"), f"a built-in game is shared by its name: {link!r}")
    bp.fill("#game-code", page_url + "?cart=c-example")
    bp.click("#game-run")
    bp.wait_for_function("tc.programId() === 'c-example'", timeout=20000)
    env.expect(True, "a pasted link to a built-in game starts it")
    bp.fill("#game-code", "")
    bp.close()

    big = (ROOT / "build/lua/liero.lua").read_text(encoding="utf-8").replace("-- name: Liero\n-- id: liero\n", "-- id: chk-liero\n", 1)
    page.fill("#game-code", big)
    page.click("#game-share")
    rafs(page, 24)
    link = page.input_value("#game-share-url")
    page.click("#game-share-text")
    rafs(page, 18)
    shared = page.input_value("#game-share-url")
    cart_len = len(bytes(page.evaluate("async s => Array.from(await TCCart.packLua('chk-liero', 'x', s, 1))", big)))
    print(f"     share of a {len(big)} byte game, cart {cart_len} B: base32768 text {len(shared)} chars ({len(shared) * 1024 / cart_len:.0f} per KB of cart), "
          f"base64 link {len(link)} chars ({len(link) * 1024 / cart_len:.0f} per KB); UTF-8 size of the text {len(shared.encode())} B")
    env.expect(shared.startswith("Tiny9 cart:\n") and len(shared) < len(link) * 0.45 and W("copied", "скопирован") in env.status(page), f"Share as text: {env.status(page)!r}")
    env.delete(page, "chk-liero")
    rp = env.page(page_url, "share-text")
    env.paste(rp, shared, 700)
    env.expect(rp.is_visible("#game-confirm") and "chk-liero" in rp.inner_text("#game-confirm-text"), "the shared text is understood by another page")
    rp.close()
    page.close()
