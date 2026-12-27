"""Lua source for a small cart: comments and indentation dropped (other spacing becomes one space), every line kept where it was
(error line numbers stay those of main.lua). The comment lines at the top become empty lines too: the cart carries how and
controls in its header records, which pack.sh fills from main.lua with --field.
--short also puts the program on one line, drops the spaces Lua does not need and gives every name of the program that is not a field, a table key, a Lua keyword or a global of the engine
a name of one or two letters, the most used names first, and a local copy with such a name to each engine function the
program calls often (for a game that would not fit a 4 KB cart otherwise).
Usage: python3 minify.py [--short] main.lua > out/main.min.lua;  python3 minify.py --field how main.lua  (the text of one header field)"""
import os, subprocess, sys, tempfile
from collections import Counter
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../engine/tools"))
from lua_lex import TokenStream, tokenize
from pack import head_fields

TINY9 = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../cli/dist/tiny9-linux-x86_64")
KEYWORDS = set("and break do else elseif end false for function goto if in local nil not or repeat return then true until while const close".split())


def engine_globals(used):
    """Returns name -> Lua type for each _G name at program start. Adds names in `used` that the engine creates on first read (`unpack`)."""
    with tempfile.TemporaryDirectory(dir=os.path.dirname(os.path.abspath(__file__))) as d:
        with open(os.path.join(d, "g.lua"), "w") as f:
            f.write("local t, seen = {}, {}\nfor k, v in pairs(_G) do t[#t + 1] = k .. ':' .. type(v) seen[k] = true end\n"
                    "for k in ('" + " ".join(sorted(used)) + "'):gmatch('%S+') do if not seen[k] and _G[k] ~= nil then t[#t + 1] = k .. ':' .. type(_G[k]) end end\nprinth(table.concat(t, ' '))\nfunction _draw() cls(0) end\n")
        subprocess.run([TINY9, "run", "g.lua", "--frames", "1", "--out", "o"], cwd=d, capture_output=True, check=True)
        log = open(os.path.join(d, "o", "engine.log")).read()
    return dict(w.rsplit(":", 1) for w in log.replace("[tiny9]", " ").split())


def functions(ts):
    out, depth, start = [], 0, None
    for k, t in enumerate(ts.toks):
        if t.kind != "name":
            continue
        if t.text in ("function", "if", "do", "repeat"):
            if depth == 0 and t.text == "function":
                start = k
            depth += 1
        elif t.text in ("end", "until"):
            depth -= 1
            if depth == 0 and start is not None:
                out.append((start, k))
                start = None
    decl = []
    for s, e in out:
        d, k = set(), s
        while k <= e:
            x = ts.toks[k].text
            if x in ("local", "for") or x == "(" and ts.toks[k - 1].kind == "name" and ts.toks[k - 2].text == "function" or x == "(" and ts.toks[k - 1].text == "function":
                k += 1
                while k <= e and (ts.toks[k].kind == "name" or ts.toks[k].text == ","):
                    if ts.toks[k].kind == "name" and ts.toks[k].text not in KEYWORDS:
                        d.add(ts.toks[k].text)
                    k += 1
            else:
                k += 1
        decl.append(d)
    return out, decl


def short_names(src):
    """Returns a map of old names to new names, and a line that makes short local copies of common engine functions the program never assigns."""
    ts = TokenStream(src, "main.lua")
    g = engine_globals({t.text for k, t in enumerate(ts.toks) if t.kind == "name" and not ts.is_field(k) and not ts.is_key(k)} - KEYWORDS)
    keep = KEYWORDS | set(g)
    plain = [(k, t) for k, t in enumerate(ts.toks) if t.kind == "name" and not t.text.startswith("_") and not ts.is_field(k) and not ts.is_key(k)]
    use = Counter(t.text for k, t in plain if t.text not in keep)
    assigned = {t.text for k, t in plain if ts.toks[k - 1].text in ("function", "local") or k + 1 < len(ts.toks) and ts.toks[k + 1].text == "="}
    fn = Counter(t.text for k, t in plain if g.get(t.text) == "function" and t.text not in assigned)
    for f, n in fn.items():
        if n * (len(f) - 2) > len(f) + 4:
            use[f] = n
    ranges, decl = functions(ts)
    where = {}
    for k, t in plain:
        if t.text in use:
            i = next((i for i, (s, e) in enumerate(ranges) if s <= k <= e), -1)
            where.setdefault(t.text, set()).add(i)
    local = {n for n, w in where.items() if n not in g and -1 not in w and all(n in decl[i] for i in w)}
    letters = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"
    free = [n for n in list(letters) + [a + b for a in letters for b in letters + "0123456789"] if n not in keep]
    names, taken = {}, {}
    order = [n for n, _ in use.most_common()]
    glob = [n for n in order if n not in local]
    for i, n in enumerate(glob):
        names[n] = free[i]
    gset = set(names.values())
    for n in order:
        if n in local:
            busy = set()
            for i in where[n]:
                busy |= taken.get(i, set()) | {names[m] for m in glob if i in where[m]}
            names[n] = next(f for f in free if f not in busy)
            for i in where[n]:
                taken.setdefault(i, set()).add(names[n])
    copies = [f for f in glob if f in g]
    head = "local %s=%s " % (",".join(names[f] for f in copies), ",".join(copies)) if copies else ""
    return names, head


def apart(a, b):
    w = lambda c: c.isalnum() or c == "_"
    return w(a[-1]) and w(b[0]) or a[-1] + b[0] in ("--", "..", "==", "~=", "<=", ">=", "//", "::", "<<", ">>", "[[", "[=", "-=", "+=", "*=", "/=", "%=", "|=", "&=", "^^", "!=") \
        or (a[0].isdigit() or a[0] == ".") and b[0] == "." or a[-1] == "." and b[0].isdigit()


def minify(src, short=False):
    toks, head = tokenize(src), ""
    if short:
        ts, (names, head) = TokenStream(src, "main.lua"), short_names(src)
        for k, t in enumerate(ts.toks):
            if t.kind == "name" and t.text in names and not ts.is_field(k) and not ts.is_key(k):
                t.text = names[t.text]
        toks = ts.toks
    if not toks:
        return src
    out, prev = [head if short else "\n" * src[:toks[0].start].count("\n")], None
    for t in toks:
        if prev is not None:
            gap = src[prev.end:t.start]
            nl = gap.count("\n")
            if nl and not short:
                out.append("\n" * nl)
            elif gap and (not short or apart(prev.text, t.text) or nl and prev.kind == "str" and t.kind == "str"):
                out.append(" ")
        out.append(t.text)
        prev = t
    return "".join(out) + "\n"


if __name__ == "__main__":
    if sys.argv[1] == "--field":
        sys.stdout.write(head_fields(open(sys.argv[3], "rb").read()).get(sys.argv[2], ""))
    else:
        short = sys.argv[1] == "--short"
        sys.stdout.write(minify(open(sys.argv[-1], encoding="utf-8").read(), short))
