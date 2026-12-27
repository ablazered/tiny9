"""Checks cart covers and the `-- shelf:` record (0x06)."""
ROUND_TRIP = """async ([w, h, bits]) => {
  const src = await TCCart.packLua('covcart', 'Cover cart', 'function _update() end function _draw() end', 1);
  const withCover = await TCCart.rewrite(src, { cover: { w, h, bits: Uint8Array.from(bits) } });
  const read = TCCart.readCover(TCCart.parse(withCover).tlvs), plain = TCCart.readCover(TCCart.parse(src).tlvs);
  const removed = TCCart.readCover(TCCart.parse(await TCCart.rewrite(withCover, { cover: null })).tlvs);
  let refused = false;
  try { await TCCart.rewrite(src, { cover: { w: 401, h: 10, bits: new Uint8Array(51 * 10) } }); } catch { refused = true; }
  return { w: read && read.w, h: read && read.h, bits: read && Array.from(read.bits), plain, removed, refused, bytes: Array.from(withCover) };
}"""


def check_cover(env):
    expect = env.expect
    pg = env.page(env.page_url, "cover")
    w, h = 13, 5
    bits = [0b10110011, 0b10101000] * h
    got = pg.evaluate(ROUND_TRIP, [w, h, bits])
    expect(got["w"] == w and got["h"] == h and got["bits"] == bits and got["plain"] is None and got["removed"] is None and got["refused"], "cartfmt.js: cover written, read back, removed; 401 wide refused")
    file = bytes(got["bytes"])
    done = pg.evaluate("async b => { const r = await TCCarts.install(Uint8Array.from(b), 'local'); return { code: r.code, cover: TCCart.readCover(TCCart.parse(TCCarts.bytes('p/covcart')).tlvs) }; }", list(file))
    expect(done["code"] >= 0 and done["cover"] is not None, f"a cart with a cover installs through the engine and keeps it (result {done['code']})")
    expect(any(e["key"] == "p/covcart" for e in pg.evaluate("tc.entries()")), "the engine lists the cart that carries a cover record")
    pg.evaluate("tc.storeDelete('p/covcart')")
    shelf = pg.evaluate("async () => { const c = await TCCart.packLua('shelfcart', 'Shelf', '-- shelf:  Game Boy \\nfunction _update() end function _draw() end', 1); const t = TCCart.parse(c).tlvs.find(r => r.tag === 6); return t ? new TextDecoder().decode(t.data) : null; }")
    expect(shelf == "Game Boy", f"cartfmt.js: `-- shelf:` becomes record 0x06, trimmed ({shelf!r})")
    none = pg.evaluate("async () => { const c = await TCCart.packLua('shelfcart', 'Shelf', '-- shelf: ' + 'x'.repeat(33) + '\\nfunction _update() end function _draw() end', 1); return TCCart.parse(c).tlvs.some(r => r.tag === 6); }")
    expect(none is False, "cartfmt.js: a shelf over 32 bytes is dropped, as the core does")
    pg.close()


if __name__ == "__main__":
    import lib
    lib.standalone(check_cover, (390, 844), 2)
