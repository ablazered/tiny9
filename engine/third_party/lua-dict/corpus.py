"""Collects the Lua files that train the dictionary: only openly licensed third-party code, never the code of this project."""
import hashlib, json, os

CORPUS_DIR = os.environ.get("LUA_DICT_CORPUS") or os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../build/lua-dict-src"))
PROJECT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
FILE_MIN, FILE_MAX, LINE_AVG_MAX = 300, 60000, 120   # Limits in bytes. A long average line indicates a data table or minified code.
REPO_CAP = 150000                                    # Bytes per repository. The cap keeps a single project from dominating the dictionary.


def digest(b):
    return hashlib.sha256(b).hexdigest()


def own_hashes():
    out = set()
    for root, _, files in os.walk(PROJECT):
        if root.startswith(CORPUS_DIR):
            continue
        for f in files:
            if f.endswith((".lua", ".p8")):
                try:
                    out.add(digest(lua_part(f, open(os.path.join(root, f), "rb").read()) or b""))
                except OSError:
                    pass
    return out


def usable(b):
    if not FILE_MIN <= len(b) <= FILE_MAX:
        return False
    try:
        b.decode("utf-8")
    except UnicodeDecodeError:
        return False
    return len(b) / (b.count(b"\n") + 1) <= LINE_AVG_MAX


def lua_part(name, b):
    if name.endswith(".lua"):
        return b
    if name.endswith(".p8"):
        text = b.decode("utf-8", "replace").replace("\r\n", "\n")
        start = text.find("\n__lua__\n")
        if start < 0:
            return None
        rest = text[start + 9:]
        end = [i for i in (rest.find("\n__" + s + "__\n") for s in ("gfx", "gff", "label", "map", "sfx", "music")) if i >= 0]
        return (rest[:min(end)] if end else rest).encode()
    return None


def load():
    repos = json.load(open(os.path.join(CORPUS_DIR, "repos.json")))
    mine, seen, out = own_hashes(), set(), []
    for r in repos:
        base = os.path.join(CORPUS_DIR, r["repo"].replace("/", "__"))
        files = []
        for root, dirs, names in os.walk(base):
            dirs[:] = [d for d in dirs if d != ".git"]
            for n in names:
                p = os.path.join(root, n)
                b = lua_part(n, open(p, "rb").read()) if n.endswith((".lua", ".p8")) else None
                if b is not None:
                    if usable(b) and digest(b) not in mine and digest(b) not in seen:
                        files.append((digest(b), os.path.relpath(p, base), b))
        used = 0
        for h, rel, b in sorted(files):
            if used + len(b) > REPO_CAP:
                continue
            seen.add(h)
            used += len(b)
            out.append((r["repo"], rel, b))
    return out
