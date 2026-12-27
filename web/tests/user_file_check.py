"""Check that a user's file opened on the page becomes a data cart for the program that opens the file's extension.
Standalone run: PLAYWRIGHT_BROWSERS_PATH=<browsers dir> python web/tests/user_file_check.py"""
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2] / "engine"
sys.path.insert(0, str(ROOT.parent / "web/tests"))
from lib import rafs, tap_key, test_program  # noqa: E402

WORK = ROOT / "build" / "userfile"


def program_cart(opens):
    WORK.mkdir(parents=True, exist_ok=True)
    out = WORK / "player.t9"
    subprocess.run([sys.executable, str(ROOT / "tools/pack.py"), "--type", "wasm", "--id", "cartprog", "--name", "Player", "--opens", opens, str(test_program("cart_prog")), str(out)], check=True, capture_output=True)
    return list(out.read_bytes())


def data_entries(pg):
    return pg.evaluate("tc.entries().filter(e => e.type === 3 && e.target === 'cartprog').map(e => e.name)")


def check_user_file(env):
    expect = env.expect
    pg = env.page(env.page_url, "user-file")
    expect(pg.evaluate("document.getElementById('game-file').hasAttribute('accept')") is False, "the file field accepts any file")
    before = pg.evaluate("document.querySelectorAll('input[type=file], #game-run, #game-share').length")
    pg.evaluate("async a => { await TCCarts.install(Uint8Array.from(a), 'shared'); }", program_cart("tst bin2"))
    seen_ext = set()
    for name, data in (("Game One.tst", b"xyz123"), ("second.BIN2", b"\x00\x01\x02\x03"), ("empty-ish.tst", b"q")):
        (WORK / name).write_bytes(data)
        pg.evaluate("document.getElementById('game-status').textContent = ''; delete document.getElementById('game-check').dataset.state")
        pg.set_input_files("#game-file", str(WORK / name))
        stem = name.rsplit(".", 1)[0]
        pg.wait_for_function("() => tc.programId() === 'launcher'", timeout=8000)
        rafs(pg, 12)
        ext = name.rsplit(".", 1)[1].lower()
        if ext not in seen_ext:
            tap_key(pg, "z")
            rafs(pg, 6)
            seen_ext.add(ext)
        tap_key(pg, "x")
        pg.wait_for_function("n => tc.entries().some(e => e.type === 3 && e.target === 'cartprog' && e.name === n)", arg=stem, timeout=8000)
        expect(any(e == stem for e in data_entries(pg)), f"{name}: installed as a data cart for the program chosen in the launcher")
    expect(sorted(data_entries(pg)) == ["Game One", "empty-ish", "second"], f"one data cart per file, named after it: {data_entries(pg)}")
    (WORK / "other.zzz").write_bytes(b"\x01\x02 not anything")
    pg.set_input_files("#game-file", str(WORK / "other.zzz"))
    pg.wait_for_function("() => tc.programId() === 'launcher'", timeout=8000)
    rafs(pg, 12)
    tap_key(pg, "x")
    rafs(pg, 30)
    expect(data_entries(pg).count("other") == 0, "a file no program declares goes to the program choice, and B there installs nothing")
    expect(pg.evaluate("document.querySelectorAll('input[type=file], #game-run, #game-share').length") == before, "the page has the same controls as before")
    pg.evaluate("async () => { for (const e of tc.entries()) if (e.target === 'cartprog' || e.id === 'cartprog') await tc.storeDelete(e.key); }")
    pg.close()


if __name__ == "__main__":
    import lib
    lib.standalone(check_user_file, (390, 844), 2)
