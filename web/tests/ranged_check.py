"""Check ranged data carts on the page.
Standalone: PLAYWRIGHT_BROWSERS_PATH=<browsers dir> python web/tests/ranged_check.py"""
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2] / "engine"
sys.path.insert(0, str(ROOT.parent / "web/tests"))
from lib import rafs, tap_key, test_program  # noqa: E402

WORK = ROOT / "build" / "ranged"
SIZE = 768 * 1024


def mix(i):
    x = (i * 2654435761) & 0xFFFFFFFF
    x ^= x >> 15
    x = (x * 2246822519) & 0xFFFFFFFF
    x ^= x >> 13
    return x >> 24


def program_cart():
    WORK.mkdir(parents=True, exist_ok=True)
    out = WORK / "rgprog.t9"
    subprocess.run([sys.executable, str(ROOT / "tools/pack.py"), "--type", "wasm", "--id", "rgprog", "--name", "Ranged program", "--opens", "rgb", str(test_program("ranged_prog")), str(out)], check=True, capture_output=True)
    return list(out.read_bytes())


START = """key => {                                       // what the launcher does: only the header of the cart goes to the engine
  const bytes = TCCarts.bytes(key), hl = bytes[10] | bytes[11] << 8, e = tc.exports, at = e.prog_alloc(hl);
  new Uint8Array(e.memory.buffer).set(bytes.subarray(0, hl), at);
  e.boot_cart(at, hl);
  return { error: tc.error(), id: tc.programId(), flags: bytes[6], min: bytes[8] | bytes[9] << 8, length: bytes.length };
}"""


def give_file(pg, path, remembered=False):
    pg.set_input_files("#game-file", str(path))
    pg.wait_for_function("() => tc.programId() === 'launcher'", timeout=8000)
    rafs(pg, 12)
    if not remembered:
        tap_key(pg, "z")
        rafs(pg, 6)
    tap_key(pg, "x")


def check_ranged(env):
    expect = env.expect
    pg = env.page(env.page_url, "ranged")
    pg.evaluate("async a => { await TCCarts.install(Uint8Array.from(a), 'shared'); }", program_cart())
    WORK.mkdir(parents=True, exist_ok=True)
    good = WORK / "good.rgb"
    good.write_bytes(bytes(mix(i) for i in range(SIZE)))
    (WORK / "wrong.rgb").write_bytes(bytes((mix(i) + 1) & 255 for i in range(SIZE)))
    give_file(pg, good)
    pg.wait_for_function("n => tc.entries().some(e => e.type === 3 && e.target === 'rgprog' && e.name === n)", arg="good", timeout=20000)
    rafs(pg, 6)
    r = pg.evaluate(START, "d/rgprog/good")
    expect(r["flags"] & 64 and r["min"] == 1 and r["length"] > 448 * 1024 and r["error"] is None and r["id"] == "rgprog/good", f"the stored cart is ranged, min_engine 1, {r['length']} bytes, and the program started with its header only reads it right: {r}")
    give_file(pg, WORK / "wrong.rgb", remembered=True)
    pg.wait_for_function("n => tc.entries().some(e => e.type === 3 && e.target === 'rgprog' && e.name === n)", arg="wrong", timeout=20000)
    rafs(pg, 6)
    r = pg.evaluate(START, "d/rgprog/wrong")
    expect(r["error"] and "refused the cart data" in r["error"], f"a ROM with other bytes is refused by the program (so the reads above were checked): {r['error']!r}")
    bad = pg.evaluate("""async () => {                                       // one flipped byte deep in the body: the streamed CRC-32 refuses the install
      const b = TCCarts.bytes('d/rgprog/good').slice();
      b[600000] ^= 1;
      const r = await TCCarts.install(b, 'shared');
      return { code: r.code, message: r.message };
    }""")
    expect(bad["code"] == -1 and "CRC" in bad["message"], f"a flipped byte of the body is refused at install: {bad}")
    body = WORK / "blocks.bin"
    body.write_bytes(bytes(mix(i) if (i >> 16) % 5 == 2 else mix(i >> 5) for i in range(5 * 65536 + 12345)))        # The data must match blocky() in tests/ranged_prog.c.
    for kb in (4, 8, 16, 32, 64):
        cart = WORK / f"b{kb}.t9"
        subprocess.run([sys.executable, str(ROOT / "tools/pack.py"), "--type", "data", "--target", "rgprog", "--name", f"B{kb}", "--ranged", "--block-kb", str(kb), str(body), str(cart)], check=True, capture_output=True)
        pg.evaluate("async a => { await TCCarts.install(Uint8Array.from(a), 'shared'); }", list(cart.read_bytes()))
        r = pg.evaluate(START, f"d/rgprog/B{kb}")
        expect(r["flags"] & 65 == 65 and r["error"] is None and r["id"] == f"rgprog/B{kb}", f"blocks of {kb} KB: the program reads the right bytes, also across block boundaries: {r}")
    pg.evaluate("async () => { await tc.offerFile(new Uint8Array(5000), 'Odd name.zzz', 'rgprog'); }")
    pg.wait_for_function("tc.entries().some(e => e.type === 3 && e.target === 'rgprog' && e.name === 'Odd name')", timeout=20000)
    expect(True, "offerFile(bytes, name, programId): a .zzz file is packed and installed as a data cart of the chosen program")
    pg.evaluate("async () => { for (const e of tc.entries()) if (e.target === 'rgprog' || e.id === 'rgprog') await tc.storeDelete(e.key); }")
    pg.close()


if __name__ == "__main__":
    import lib
    lib.standalone(check_ranged, (390, 844), 2)
