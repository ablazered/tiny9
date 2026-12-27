"""Rewrites Playdate's `x //= y` as `x = x // (y)`, because the engine's Lua lacks this compound operator."""
import lua_lex

STOP = {"end", "else", "elseif", "until"}
CONT = {"+", "-", "*", "/", "//", "%", "^", "..", "==", "~=", "<", ">", "<=", ">=", "<<", ">>", "&", "|", "~", "and", "or", "not", ",", "(", "[", "{"}


def _lhs_start(toks, k):
    j = k - 1
    while j >= 0:
        t = toks[j]
        if t.kind == "op" and t.text in ")]":
            depth = 0
            while j >= 0:
                x = toks[j]
                if x.kind == "op" and x.text in ")]}":
                    depth += 1
                elif x.kind == "op" and x.text in "([{":
                    depth -= 1
                    if depth == 0:
                        break
                j -= 1
            j -= 1
        elif t.kind == "name":
            if j > 0 and toks[j - 1].kind == "op" and toks[j - 1].text in (".", ":"):
                j -= 2
            else:
                return j
        else:
            break
    raise ValueError("no assignment target before //= at offset %d" % toks[k].start)


def _rhs_end(src, toks, k):
    depth, j = 0, k
    while j < len(toks):
        t = toks[j]
        if t.kind == "op" and t.text in "([{":
            depth += 1
        elif t.kind == "op" and t.text in ")]}":
            depth -= 1
        elif depth == 0 and j > k:
            prev = toks[j - 1]
            if t.text == ";" or (t.kind == "name" and t.text in STOP):
                break
            if "\n" in src[prev.end:t.start] and prev.text not in CONT and not (t.kind == "op" and t.text in CONT - {"(", "[", "{", "not", "-"}):
                break
        j += 1
    return j


def floor_assign(src):
    toks = lua_lex.tokenize(src)
    edits = []
    for k in range(len(toks) - 1):
        if toks[k].text == "//" and toks[k].kind == "op" and toks[k + 1].text == "=" and toks[k].end == toks[k + 1].start:
            a, b = _lhs_start(toks, k), _rhs_end(src, toks, k + 2)
            lhs = src[toks[a].start:toks[k - 1].end]
            rhs = src[toks[k + 2].start:toks[b - 1].end]
            edits.append((toks[a].start, toks[b - 1].end, "%s = %s // (%s)" % (lhs, lhs, rhs)))
    for s, e, text in reversed(edits):
        src = src[:s] + text + src[e:]
    return src
