#!/usr/bin/env python3
"""Measure how much the compression dictionary saves on the Lua files. Needs lua-dict-<size>.bin from train.py.
Prints bytes per set and size.
--each    also print one line per file
--minify  also measure comment/space stripping without renaming"""
import glob, hashlib, os, re, struct, sys, time, zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ENGINE = os.path.join(HERE, "..", "..")
sys.path.insert(0, os.path.join(ENGINE, "tools"))
import lua_lex, pack  # noqa: E402

SIZES = (4096, 8192, 16384, 32768)


def cart_code(path):
    try:
        h = pack.parse(open(path, "rb").read())
    except pack.CartError:
        return None
    if h["type"] != 2:
        return None
    raw = h["raw"]
    if h["flags"] & pack.FLAG_BLOBS:
        off, ln, _ = pack.blob_table(raw)
        return raw[off:off + ln]
    return raw


def sets():
    ours, seen = [], set()
    paths = [(p, open(p, "rb").read()) for p in sorted(glob.glob(os.path.join(ENGINE, "..", "examples", "*", "main.lua")))]
    carts = sorted(glob.glob(os.path.join(ENGINE, "build", "web-carts", "*.t9")) + glob.glob(os.path.join(ENGINE, "..", "emulators", "*", "build", "**", "*.t9"), recursive=True)
                   + [os.path.join(ENGINE, "build", "micropolis", "micropolis.t9")])
    for p in carts:
        if os.path.exists(p) and (b := cart_code(p)):
            paths.append((p, b))
    for p, b in paths:
        if 200 <= len(b) and hashlib.sha256(b).digest() not in seen:
            seen.add(hashlib.sha256(b).digest())
            ours.append((os.path.relpath(p, ENGINE), b))
    read = lambda pat: [(os.path.relpath(p, ENGINE), open(p, "rb").read()) for p in sorted(glob.glob(os.path.join(ENGINE, pat)))]
    return {"ours": ours, "examples": read("../cli/tests/examples/*.lua"), "held-out": read("build/aieval3/games/*.lua")}


def deflate(b, zd=b""):
    co = zlib.compressobj(9, zlib.DEFLATED, -15, 9, zlib.Z_DEFAULT_STRATEGY, zd) if zd else zlib.compressobj(9, zlib.DEFLATED, -15)
    return co.compress(b) + co.flush()


def stored(b, zd=b""):
    """Body size as pack.py writes it."""
    best = min(len(deflate(b)), len(b))
    return min(best, len(deflate(b, zd))) if zd else best


def minify(src):
    """Strip comments and extra spaces without renaming. The leading comment block and the line breaks stay."""
    text = src.decode("latin-1")   # Latin-1 keeps every input byte exact. The tokens are ASCII.
    toks = lua_lex.tokenize(text)
    if not toks:
        return src
    out = [text[:toks[0].start]]
    for i, t in enumerate(toks):
        if i:
            gap = text[toks[i - 1].end:t.start]
            prev = toks[i - 1]
            if "\n" in gap:
                out.append("\n")
            elif gap and [x.text for x in lua_lex.tokenize(prev.text + t.text)] != [prev.text, t.text]:
                out.append(" ")
        out.append(t.text)
    res = "".join(out)
    a, b = lua_lex.tokenize(text), lua_lex.tokenize(res)
    nl = lambda s, ts: [("\n" in s[ts[k - 1].end:ts[k].start]) for k in range(1, len(ts))]
    assert [t.text for t in a] == [t.text for t in b] and nl(text, a) == nl(res, b), "minify changed the token stream"
    return res.encode("latin-1")


def main():
    dicts = {s: open(os.path.join(HERE, f"lua-dict-{s}.bin"), "rb").read() for s in SIZES if os.path.exists(os.path.join(HERE, f"lua-dict-{s}.bin"))}
    mini = "--minify" in sys.argv
    for name, items in sets().items():
        variants = [("plain", lambda b: b)] + ([("minified", minify)] if mini else [])
        for vname, f in variants:
            data = [(p, f(b)) for p, b in items]
            raw = sum(len(b) for _, b in data)
            base = sum(stored(b) for _, b in data)
            row = f"{name:9s} {vname:8s} {len(data):4d} files raw {raw:9d} deflate {base:8d}"
            for s, d in dicts.items():
                t = sum(stored(b, d) for _, b in data)
                row += f" | {s // 1024:2d}K {t:8d} ({100 * (1 - t / base):4.1f}%)"
            print(row)
            if "--each" in sys.argv and vname == "plain":
                for p, b in data:
                    print("   ", p, len(b), stored(b), *[stored(b, d) for d in dicts.values()])


if __name__ == "__main__":
    main()
