import base64
import pathlib

import lib  # noqa: E402
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[2] / "engine" / "tools"))
import png  # noqa: E402
from paste_check import W  # noqa: E402
from lib import rafs  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parents[2] / "engine"
TINY = ROOT.parent / "cli" / "dist" / "tiny9-linux-x86_64"
WORK = ROOT / "build" / "img" / "page"
GAME = """-- id: imgtest
-- name: Image test
-- goal: draw an imported picture
-- how: nothing to do
-- controls: none
n = 0
function _init() sheet(1, data("pic"), %d, %d) end
function _update() if btn(1) then n = n + 1 end end
function _draw()
  cls(7)                                         -- a full-screen rectfill costs 37 ms on the board (core/chip.inc): the page check would call this game too slow
  sheet(1) sspr(0, 0, %d, %d, 0, 0)
  sheet(0)
  rectfill(300, 190, 300 + n %% 50, 199, 0)      -- reacts to the buttons: the page's check holds back a game that ignores them
end
"""
LIGHT = "(() => { const g = document.getElementById('screen').getContext('2d'), d = g.getImageData(0, 0, 400, 240).data, o = []; for (let i = 0; i < 400 * 240; i++) o.push(d[4 * i] > 128 ? 1 : 0); return o; })()"
STORED = "JSON.parse(localStorage.getItem('tc-images-v1') || '{}')"


def png_rgba(w, h, pixel):
    return png.encode(w, h, [b"".join(bytes(pixel(x, y)) for x in range(w)) for y in range(h)], png.RGBA)


def blob_picture(x, y):
    """Alpha is 0 or 255 only, so the browser's canvas round trip changes nothing."""
    d = ((x - 32) ** 2 + (y - 24) ** 2) ** 0.5
    if 10 <= d <= 18:
        return (20, 20, 20, 255)
    if 24 <= y <= 30 and 48 <= x <= 60:
        return (120, 120, 120, 255)
    if d < 10:
        return (250, 250, 250, 255)
    return (255, 255, 255, 0)


def tone_picture(x, y):
    v = 40 + (x + y) * 170 // 640
    if ((x - 140) ** 2 + (y - 110) ** 2) ** 0.5 < 70:
        v = 30 + (x * 3 + y) % 50
    elif abs(x - 2 * y - 60) < 12:
        v = 235
    return (v, v, v, 255)


def tiny9(*args):
    return subprocess.run([str(TINY), "image", *map(str, args)], capture_output=True, text=True, check=True)


def corner(pg, w=64, h=48):
    light = pg.evaluate(LIGHT)
    return [light[y * 400 + x] for y in range(h) for x in range(w)]


def planes(data, w, h, n):
    stride = (w + 7) // 8
    bit = lambda plane, x, y: (data[plane * stride * h + y * stride + (x >> 3)] >> (7 - (x & 7))) & 1
    return [[bit(p, x, y) for y in range(h) for x in range(w)] for p in range(n)]


def convert_in_page(pg, file, name, **opts):
    pg.evaluate("location.hash = '#picture'; document.getElementById('image-more').open = true")
    pg.fill("#image-name", name)
    pg.set_input_files("#image-file", str(file))
    for key, value in opts.items():
        if isinstance(value, bool):
            pg.set_checked("#image-" + key, value)
        elif key in ("fit", "method", "trans", "bayer"):
            pg.select_option("#image-" + key, value)
        else:
            pg.fill("#image-" + key, str(value))
    pg.wait_for_function("document.getElementById('image-add').disabled === false", timeout=8000)
    rafs(pg, 24)
    pg.click("#image-add")
    rafs(pg, 12)
    return pg.evaluate("n => " + STORED + "[n]", name)


def check_image(env) -> None:
    expect = env.expect
    WORK.mkdir(parents=True, exist_ok=True)
    photo = WORK / "photo.png"
    photo.write_bytes(png_rgba(400, 240, tone_picture))
    ring = WORK / "ring.png"
    ring.write_bytes(png_rgba(64, 48, blob_picture))
    page = env.page(env.page_url, "image")
    page.evaluate("localStorage.removeItem('tc-images-v1')")

    for method, cli in (("fs", "fs"), ("bayer", "bayer"), ("outline", "outline"), ("thresh", "thresh")):
        got = convert_in_page(page, photo, "p-" + method, w=400, h=240, method=method)
        want = WORK / f"p-{method}.sheet"
        tiny9(photo, "--size", "400x240", "--method", cli, "-o", want)
        expect(got and base64.b64decode(got["b64"]) == want.read_bytes() and (got["w"], got["h"]) == (400, 240), f"image: the page makes the bytes of `tiny9 image --method {cli}` ({method})")
    page.screenshot(path=str(lib.OUT / "web-image.png"))

    got = convert_in_page(page, ring, "pic", w=64, h=48, method="outline", trans="alpha", tw=16, th=16)
    want = WORK / "pic.sheet"
    out = tiny9(ring, "--size", "64x48", "--method", "outline", "--transparent", "alpha", "--tile", "16x16", "-o", want).stdout
    expect(got and base64.b64decode(got["b64"]) == want.read_bytes() and got["tw"] == 16 and "tile 16x16 (12 tiles)" in out, "image: RGBA picture, alpha mask, 16x16 tiles: page equals the CLI")
    ink, mask = planes(want.read_bytes(), 64, 48, 2)
    expect(sum(ink) > 100 and sum(mask) < 64 * 48 - 500 and all(m >= i for i, m in zip(ink, mask)), f"image: ink inside the mask, the ground is clear (ink {sum(ink)}, opaque {sum(mask)})")
    expect(page.is_visible("#image-snippet") and 'sheet(1, data("pic"), 64, 48, 16, 16)' in page.input_value("#image-snippet"), "image: the text for the AI names the sheet and its size")

    page.fill("#game-code", GAME % (64, 48, 64, 48))
    page.click("#game-run")
    page.wait_for_function("tc.programId() === 'imgtest'", timeout=15000)
    rafs(page, 24)
    entry = env.entry(page, "p/imgtest")
    expect(entry is not None and page.evaluate("tc.error()") is None, f"image: the game runs ({env.status(page)!r})")
    opaque_paper = [1 if (m and not i) else 0 for i, m in zip(ink, mask)]
    seen = corner(page)
    expect(seen == opaque_paper, f"image: the engine draws the sheet: paper where opaque and not ink, ink and clear dark ({sum(seen)} light of {sum(opaque_paper)} expected)")

    stored = page.evaluate("""async () => {
        const db = await new Promise((ok, no) => { const r = indexedDB.open('tiny9'); r.onsuccess = () => ok(r.result); r.onerror = no; });
        return await new Promise((ok, no) => { const r = db.transaction('carts').objectStore('carts').get('p/imgtest'); r.onsuccess = () => ok(r.result ? Array.from(r.result) : null); r.onerror = no; });
    }""")
    cart_file = WORK / "imgtest.t9"
    cart_file.write_bytes(bytes(stored or b""))
    info = subprocess.run([sys.executable, str(ROOT / "tools" / "pack.py"), "--info", str(cart_file)], capture_output=True, text=True)
    expect(stored and info.returncode == 0 and "pic" in info.stdout and "blob" in info.stdout.lower(), f"image: tools/pack.py --info accepts the cart and lists the blob ({info.stdout.strip()[:160]!r} {info.stderr.strip()[:120]!r})")
    blob = page.evaluate("async b => (await TCCart.readCart(Uint8Array.from(b))).blobs.map(x => [x.name, Array.from(x.bytes)])", list(stored or []))
    expect(len(blob) == 1 and blob[0][0] == "pic" and bytes(blob[0][1]) == want.read_bytes(), "image: the blob of the cart is the converted sheet, byte for byte")

    page.goto(env.page_url + "?cart=p/imgtest")
    page.wait_for_function("window.tc !== undefined", timeout=8000)
    rafs(page, 54)
    expect(corner(page) == opaque_paper, "image: after a reload the stored cart draws the same picture")
    page.fill("#game-code", GAME % (64, 48, 64, 48))
    page.click("#game-share")
    rafs(page, 30)
    link = page.input_value("#game-share-url")
    expect("#cart=" in link, f"image: a share link is made ({len(link)} chars)")
    other = env.ctx.new_page()
    other.on("pageerror", lambda e: env.errors.append(f"image link: {e}"))
    other.goto(env.page_url.split("#")[0])
    other.wait_for_function("window.tc !== undefined", timeout=8000)
    other.evaluate("k => tc.storeDelete(k)", "p/imgtest")
    other.evaluate("localStorage.removeItem('tc-images-v1')")
    other.goto(link)
    other.wait_for_function("window.tc !== undefined", timeout=8000)
    rafs(other, 30)
    env.tap_key(other, "z")
    other.wait_for_function("tc.programId() === 'imgtest'", timeout=15000)
    rafs(other, 24)
    expect(corner(other) == opaque_paper, "image: a new page (no stored image) installs the shared cart and draws the same picture")
    other.close()

    page.goto(env.page_url)
    page.wait_for_function("window.tc !== undefined", timeout=8000)
    page.evaluate("location.hash = '#picture'; document.getElementById('image-more').open = true")
    page.set_input_files("#image-file", str(ring))
    page.fill("#image-gc", "4")
    rafs(page, 36)
    expect("плит" in page.inner_text("#image-status").lower() or "tile" in page.inner_text("#image-status").lower(), f"image: a grid without a tile size is explained ({page.inner_text('#image-status')!r})")
    bad = WORK / "not-a-picture.png"
    bad.write_bytes(b"hello")
    page.set_input_files("#image-file", str(bad))
    rafs(page, 30)
    expect(W("Could not read", "Не удалось прочитать") in page.inner_text("#image-status"), "image: a file that is not a picture gives one sentence")
    page.close()


if __name__ == "__main__":
    import lib
    lib.standalone(check_image, (1440, 900), 1)
