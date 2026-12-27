import base64
import pathlib
import re
import struct

_CORE = pathlib.Path(__file__).resolve().parents[2] / "engine" / "core"
_ROW = r'\{ "((?:[^"\\]|\\.)*)", "((?:[^"\\]|\\.)*)" \}'
LANGS = re.findall(r'\{ "([A-Za-z-]+)", "[^"]+" \}', (_CORE / "lang.inc").read_text(encoding="utf-8"))
_TABLES = {"en": dict(re.findall(_ROW, (_CORE / "lang_shell.inc").read_text(encoding="utf-8")))}
_LAUNCHER = _CORE.parent / "build" / "launcher.lua"
def _table(name: str) -> list[str]:
    if not _LAUNCHER.exists():
        return []
    return re.findall(r'"([^"]+)"', (re.findall(rf"^{name} = \{{(.*)\}}$", _LAUNCHER.read_text(encoding="utf-8"), re.M) or [""])[-1])


FEATURED, FEATURED_SHELVES, SHELF_ORDER = _table("FEATURED"), _table("FEATURED_SHELVES"), _table("SHELF_ORDER")
for f in _CORE.glob("lang_shell_*.inc"):
    _TABLES[f.stem.removeprefix("lang_shell_")] = dict(re.findall(_ROW, f.read_text(encoding="utf-8")))

# Cart header: 24 fixed bytes, header_len at 10, three u8-prefixed strings, then records.
_HEADERS = """() => tc.entries().map(e => {
  const b = TCCarts.bytes(e.key), hlen = b[10] | b[11] << 8;
  let p = 24; const strs = []; for (let i = 0; i < 3; i++) { strs.push(new TextDecoder().decode(b.subarray(p + 1, p + 1 + b[p]))); p += 1 + b[p]; }
  let shelf = "", opens = "";
  const text = (a, n) => new TextDecoder().decode(b.subarray(a, a + n));
  while (p + 3 <= hlen) { const t = b[p], n = b[p + 1] | b[p + 2] << 8; if (t === 6) shelf = text(p + 3, n); if (t === 9) opens = text(p + 3, n); p += 3 + n; }
  return { ...e, id: strs[2], shelf, opens };
})"""


def tr(page, ru: str) -> str:
    code = LANGS[page.evaluate("tc.exports.lang_get()")]
    return ru if code == "ru" else _TABLES[code.split("-")[0]].get(ru) or _TABLES["en"].get(ru, ru)


def saved_state(page) -> tuple[str, str, list[str]]:
    """Returns the last launched key, its group key and the launched keys (newest first). Each launch in the save is a key and a u32 time in seconds."""
    raw = page.evaluate("localStorage.getItem('tc-save-v1:launcher')")
    if not raw:
        return "", "", []
    b = base64.b64decode(raw + "=" * (-len(raw) % 4)) + bytes(2048)
    magic, = struct.unpack_from("<H", b)
    if magic != 0x4C45:
        return "", "", []
    pos = 2

    def text() -> str:
        nonlocal pos
        n = b[pos]; pos += 1 + n
        return b[pos - n:pos].decode()
    last, shelf = text(), text()
    openers, pos = b[pos], pos + 1
    for _ in range(2 * openers + 2):
        text()
    pos += 1
    seen, = struct.unpack_from("<H", b, pos)
    pos += 2 + 2 * seen
    count, pos, recent = b[pos], pos + 1, []
    for _ in range(min(count, 24)):
        recent.append(text()); pos += 4
    return last, shelf, recent


def _by_name(e: dict):
    return (e["name"].encode().lower(), e["key"])     # Sort order: the name lowercased like Lua string.lower (ASCII only), then the key.


def shelves(page) -> list[dict]:
    page.evaluate("tc.flushSave()")
    entries = page.evaluate(_HEADERS)
    for e in entries:
        e["shelf"] = re.sub(r"^[ \t\n\v\f\r]+|[ \t\n\v\f\r]+$", "", e["shelf"])     # Like Lua's %s: ASCII space characters only.
    progs = [e for e in entries if e["type"] != 3]
    kids: dict[str, list] = {}
    for e in entries:
        if e["type"] == 3:
            kids.setdefault(e["target"], []).append(e)
    out, plats, named, own, opens, merged = [], [], {}, [], [], []
    # A platform is a WASM program that opens files or that data carts name. The data carts of a Lua program are packs, not games.
    platform = lambda e: e["type"] == 1 and (e["id"] in kids or bool(e["opens"]))
    games_tag = {e["shelf"] for e in progs if not platform(e) and e["shelf"]}
    shelf_name = {"Classics": tr(page, "Классика"), "Examples": tr(page, "Примеры")}

    def on_shelf(e, tag=None):
        tag = e["shelf"] if tag is None else tag
        if tag in FEATURED_SHELVES:
            merged.append(e)
        elif tag or e["builtin"]:
            if tag not in named:
                named[tag] = {"tag": tag, "key": "s/" + tag, "name": shelf_name.get(tag, tag) if tag else tr(page, "Другие"), "items": []}
                out.append(named[tag])
            named[tag]["items"].append(e)

    for e in progs:
        games = sorted(kids[e["id"]], key=_by_name) if e["type"] == 1 and e["id"] in kids else None
        for k in games or []:
            k["platform"] = e
            if not k["builtin"]:
                own.append(k)
        if not platform(e) or (e["shelf"] and e["shelf"] in games_tag):
            if not e["builtin"]:
                own.append(e)
            on_shelf(e)
            for k in games or []:
                on_shelf(k, e["shelf"])
        elif games:
            plats.append({"tag": e["shelf"] or e["name"], "key": "p/" + e["id"], "name": tr(page, "Музыка") if e["id"] == "music" and e["builtin"] else e["name"], "items": games})
    for s in named.values():
        s["items"].sort(key=_by_name)
    star = SHELF_ORDER.index("*")
    rank = {n: i if i < star else 1001 + i for i, n in enumerate(SHELF_ORDER)} | {"": 1001}
    out.extend(plats)
    out.sort(key=lambda s: (rank.get(s["tag"], 1000), s["name"].encode().lower(), s["key"]))
    by_key = {e["key"]: e for e in entries}
    top = []
    _, _, recent = saved_state(page)
    rec = [by_key[k] for k in recent if k in by_key and (by_key[k]["type"] != 3 or "platform" in by_key[k])][:8]
    if rec:
        top.append({"key": "recent", "name": tr(page, "Недавние"), "items": rec})
    if own:
        top.append({"key": "own", "name": tr(page, "Мои игры"), "items": sorted(own, key=_by_name)})
    by_id = {e["id"]: e for e in progs}
    pick = []
    for i in FEATURED:
        if i in by_id and not by_id[i]["opens"] and by_id[i] not in pick:
            pick.append(by_id[i])
    pick += [e for e in sorted(merged, key=_by_name) if e not in pick]
    if pick:
        top.append({"key": "featured", "name": tr(page, "Лучшее"), "items": pick})
    add = [{"key": "+file", "name": tr(page, "Выбрать файл"), "special": "file"}]
    if page.evaluate("tc.exports.board_num(tc.board().index, 11)"):         # True if the board profile has the sound receiver.
        add.append({"key": "+rx", "name": tr(page, "Принять звуком"), "special": "rx"})
    return top + out + [{"key": "add", "name": tr(page, "Добавить игру"), "items": add}]


class Nav:
    """Level 0 is the groups column. Level 1 is the games column."""

    def __init__(self, page, tap):
        self.page, self.tap = page, tap
        self.reload()

    def reload(self) -> None:
        self.shelves = shelves(self.page)
        last, shelf, _ = saved_state(self.page)
        self.si, self.col, self.level = 0, {}, 0
        for i, s in enumerate(self.shelves):
            if s["key"] == shelf:
                self.si, self.level = i, 1
                self.col[s["key"]] = next((j for j, e in enumerate(s["items"]) if e["key"] == last), 0)

    def find(self, shelf: str, item: str) -> tuple[int, int]:
        si = next((i for i, s in enumerate(self.shelves) if s["name"] == shelf), None)
        if si is None:
            raise LookupError(f"no group {shelf!r} in {[s['name'] for s in self.shelves]}")
        j = next((j for j, e in enumerate(self.shelves[si]["items"]) if e["name"] == item), None)
        if j is None:
            raise LookupError(f"no game {item!r} in {shelf!r}")
        return si, j

    def to(self, shelf: str, item: str) -> dict:
        si, j = self.find(shelf, item)
        if self.si != si:
            if self.level == 1:
                self.tap(self.page, "ArrowLeft")
                self.level = 0
            while self.si != si:
                self.tap(self.page, "ArrowDown" if si > self.si else "ArrowUp")
                self.si += 1 if si > self.si else -1
        if self.level == 0:
            self.tap(self.page, "ArrowRight")
            self.level = 1
        key = self.shelves[si]["key"]
        c = self.col.get(key, 0)
        while c != j:
            self.tap(self.page, "ArrowDown" if j > c else "ArrowUp")
            c += 1 if j > c else -1
        self.col[key] = c
        return self.shelves[si]["items"][j]
