import pathlib

import lib  # noqa: E402

from paste_check import LUA, Env, W
from launcher_shelves import Nav, tr
from lib import rafs  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parents[2] / "engine"
CANVAS_PNG = "document.getElementById('screen').toDataURL()"
KEEP = 10


def lua(id, name, tag):
    return LUA.format(id=id, name=name, tag=tag)


def check_versions(env: Env) -> None:
    expect, tap_key, page_url = env.expect, env.tap_key, env.page_url
    pg = env.page(page_url, "versions")
    env.delete(pg, "chk-ver")
    for n in range(1, 13):
        env.paste(pg, lua("chk-ver", "Chk Ver", f"v{n}"), 250)
    head = env.entry(pg, "p/chk-ver")
    versions = [h["version"] for h in pg.evaluate("tc.history('chk-ver')")]
    top = head["version"]
    expect(head["origin"] == "local" and versions == list(range(top, top - KEEP, -1)),
           f"12 runs of changed code with one id: versions {versions} (the last {KEEP} are kept), the current one is {top}")
    other = env.page(page_url, "versions reload")
    expect([h["version"] for h in other.evaluate("tc.history('chk-ver')")] == versions, "after a reload the versions are the same (IndexedDB)")
    other.close()

    lp = env.page(page_url, "launcher versions")
    lp.evaluate("localStorage.removeItem('tc-save-v1:launcher')")
    lp.goto(page_url)
    lp.wait_for_function("window.tc !== undefined", timeout=8000)
    rafs(lp, 24)
    Nav(lp, tap_key).to(tr(lp, "Мои игры"), "Chk Ver")
    rafs(lp, 18)
    card = lp.evaluate(CANVAS_PNG)
    tap_key(lp, "a")
    tap_key(lp, "a")
    info = lp.evaluate(CANVAS_PNG)
    lp.locator("#screen").screenshot(path=str(lib.OUT / "web-launcher-versions.png"))
    expect(info != card, "X twice on a user cart with versions: the info screen")
    tap_key(lp, "ArrowRight")
    tap_key(lp, "ArrowRight")
    chosen = lp.evaluate(CANVAS_PNG)
    expect(chosen != info, "RIGHT: another version is chosen on the info screen")
    tap_key(lp, "a")
    ask = lp.evaluate(CANVAS_PNG)
    lp.locator("#screen").screenshot(path=str(lib.OUT / "web-launcher-rollback.png"))
    tap_key(lp, "x")
    expect(lp.evaluate(CANVAS_PNG) == chosen and env.entry(lp, "p/chk-ver")["version"] == top, "X asks, B cancels: nothing changes")
    tap_key(lp, "a")
    tap_key(lp, "z")
    rafs(lp, 18)
    lp.locator("#screen").screenshot(path=str(lib.OUT / "web-launcher-rolled-back.png"))
    want = top - 3
    got = env.entry(lp, "p/chk-ver")
    src = lp.evaluate("async () => (await TCCart.readCart(TCCarts.bytes('p/chk-ver'))).source")
    expect(got["version"] == want and f"print('v{want + 1}'" in src, f"rollback: the current version is {want}, the code is that of run {want + 1} ({got['version']})")
    expect([h["version"] for h in lp.evaluate("tc.history('chk-ver')")] == list(range(want, top - KEEP, -1)), "rollback: the newer versions are gone, the older ones stay")
    tap_key(lp, "z")
    expect(lp.evaluate("tc.error()") is None and lp.evaluate("tc.programId()") == "launcher", "the launcher runs after a rollback")
    lp.close()
    pg.reload()
    pg.wait_for_function("window.tc !== undefined", timeout=8000)
    rafs(pg, 18)
    env.paste(pg, lua("chk-ver", "Chk Ver", "new"), 400)
    expect(env.entry(pg, "p/chk-ver")["version"] == want + 1, "typing code after a rollback gives the next version")
    env.delete(pg, "chk-ver")
    expect(pg.evaluate("tc.history('chk-ver')") == [] and not any(e["key"].startswith(("h/", "p/chk-ver")) for e in pg.evaluate("tc.entries()")), "deleting the cart removes its versions")

    env.delete(pg, "chk-clash", "chk-clash-2", "chk-clash-3")
    env.paste(pg, lua("chk-clash", "Chk Clash", "mine"), 500)
    mine = env.entry(pg, "p/chk-clash")
    expect(mine["origin"] == "local", "typed here: origin local")

    def shared(tag):
        return "Tiny9 cart:\n" + env.b32(pg, env.cart(pg, "chk-clash", "Chk Clash", tag))

    def clash_dialog(label):
        expect(pg.is_visible("#game-confirm") and W("You already have \"Chk Clash\"", "У тебя уже есть «Chk Clash»") in pg.inner_text("#game-confirm-text") and W("version", "версия") in pg.inner_text("#game-confirm-text"),
               f"{label}: {pg.inner_text('#game-confirm-text')!r}")

    env.paste(pg, shared("theirs"), 400)
    tap_key(pg, "z")
    rafs(pg, 24)
    clash_dialog("a shared cart with my id: the dialog")
    pg.screenshot(path=str(lib.OUT / "web-game-clash.png"))
    expect(all(pg.is_visible(f"#game-opt-{o}") for o in ("replace", "copy", "cancel")), "the dialog has Replace, Install as a copy, Cancel")
    pg.click("#game-opt-copy")
    pg.wait_for_function("tc.programId() === 'chk-clash-2'", timeout=4000)
    copy = env.entry(pg, "p/chk-clash-2")
    same = env.entry(pg, "p/chk-clash")
    expect(copy and copy["name"] == W("Chk Clash (copy)", "Chk Clash (копия)") and copy["origin"] == "shared" and same["version"] == mine["version"] and same["origin"] == "local",
           f"Поставить копией: «{copy and copy['name']}» is a new id, mine is untouched (version {same['version']})")
    env.paste(pg, shared("theirs"), 400)
    tap_key(pg, "z")
    rafs(pg, 24)
    clash_dialog("the same id again")
    tap_key(pg, "x")
    rafs(pg, 18)
    expect(not pg.is_visible("#game-confirm") and W("canceled", "отмен") in env.status(pg) and env.entry(pg, "p/chk-clash")["version"] == mine["version"] and env.entry(pg, "p/chk-clash-3") is None,
           f"Отмена (B): nothing changes ({env.status(pg)!r})")
    env.paste(pg, shared("theirs"), 400)
    tap_key(pg, "z")
    rafs(pg, 24)
    clash_dialog("the third time")
    tap_key(pg, "z")
    pg.wait_for_function("tc.programId() === 'chk-clash'", timeout=4000)
    now = env.entry(pg, "p/chk-clash")
    src = pg.evaluate("async () => (await TCCart.readCart(TCCarts.bytes('p/chk-clash'))).source")
    expect(now["version"] == mine["version"] + 1 and "print('theirs'" in src and now["origin"] == "shared", f"Заменить (A): a new version {now['version']} with their code, origin shared")
    expect([h["version"] for h in pg.evaluate("tc.history('chk-clash')")] == [now["version"], mine["version"]], "Заменить: my version is kept in the history")
    env.paste(pg, shared("theirs2"), 400)
    tap_key(pg, "z")
    pg.wait_for_function("tc.programId() === 'chk-clash'", timeout=4000)
    rafs(pg, 18)
    expect(not pg.is_visible("#game-confirm") and env.entry(pg, "p/chk-clash")["version"] == now["version"] + 1, "a shared cart over a shared one: no dialog, a new version")
    env.paste(pg, lua("chk-clash", "Chk Clash", "mine2"), 500)
    expect(not pg.is_visible("#game-confirm") and env.entry(pg, "p/chk-clash")["origin"] == "local" and env.entry(pg, "p/chk-clash")["version"] == now["version"] + 2,
           "typed here over a shared cart: no dialog, a new version, origin local")
    same_code = "Tiny9 cart:\n" + env.b32(pg, env.cart(pg, "chk-clash", "Chk Clash", "mine2"))
    env.paste(pg, same_code, 400)
    tap_key(pg, "z")
    pg.wait_for_function("tc.programId() === 'chk-clash'", timeout=4000)
    rafs(pg, 18)
    expect(not pg.is_visible("#game-confirm") and env.entry(pg, "p/chk-clash")["version"] == now["version"] + 2, "a shared cart with the same code as mine: no dialog, no new version")
    env.delete(pg, "chk-clash", "chk-clash-2", "chk-clash-3")
    pg.close()
