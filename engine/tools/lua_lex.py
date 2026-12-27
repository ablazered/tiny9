"""Small Lua tokenizer and token-stream helpers for a source rewriter. Positions are character offsets into the source."""
import re

NAME_RE = re.compile(r"[A-Za-z_][A-Za-z_0-9]*")
NUM_RE = re.compile(r"0[xX][0-9a-fA-F]+|\d+\.?\d*(?:[eE][+-]?\d+)?|\.\d+")
OPS3 = ("...",)
OPS2 = ("==", "~=", "<=", ">=", "//", "::", "..", "<<", ">>")


class Tok:
    __slots__ = ("kind", "text", "start", "end")

    def __init__(self, kind, text, start, end):
        self.kind, self.text, self.start, self.end = kind, text, start, end


def tokenize(src):
    toks, i, n = [], 0, len(src)
    while i < n:
        c = src[i]
        if c in " \t\r\n":
            i += 1
        elif src.startswith("--", i):
            m = re.match(r"--\[(=*)\[", src[i:])
            if m:
                close = "]" + m.group(1) + "]"
                j = src.find(close, i + 2)
                i = n if j < 0 else j + len(close)
            else:
                j = src.find("\n", i)
                i = n if j < 0 else j
        elif c in "\"'":
            j = i + 1
            while j < n and src[j] != c:
                j += 2 if src[j] == "\\" else 1
            toks.append(Tok("str", src[i:j + 1], i, j + 1))
            i = j + 1
        elif c == "[" and re.match(r"\[=*\[", src[i:]):
            m = re.match(r"\[(=*)\[", src[i:])
            close = "]" + m.group(1) + "]"
            j = src.find(close, i)
            j = n if j < 0 else j + len(close)
            toks.append(Tok("str", src[i:j], i, j))
            i = j
        elif c.isalpha() or c == "_":
            m = NAME_RE.match(src, i)
            toks.append(Tok("name", m.group(0), i, m.end()))
            i = m.end()
        elif c.isdigit() or (c == "." and i + 1 < n and src[i + 1].isdigit()):
            m = NUM_RE.match(src, i)
            toks.append(Tok("num", m.group(0), i, m.end()))
            i = m.end()
        else:
            op = c
            for o in OPS3 + OPS2:
                if src.startswith(o, i):
                    op = o
                    break
            toks.append(Tok("op", op, i, i + len(op)))
            i += len(op)
    return toks


class TokenStream:

    def __init__(self, src, path):
        self.src, self.path = src, path
        self.toks = tokenize(src)
        self.warn = []

    def line(self, k):
        return self.src.count("\n", 0, self.toks[k].start) + 1

    def match(self, k):
        depth = 0
        for j in range(k, len(self.toks)):
            x = self.toks[j].text
            if self.toks[j].kind == "op" and x in "([{":
                depth += 1
            elif self.toks[j].kind == "op" and x in ")]}":
                depth -= 1
                if depth == 0:
                    return j
        raise ValueError("unbalanced bracket at line %d" % self.line(k))

    def split_args(self, open_k, close_k):
        args, start, depth = [], open_k + 1, 0
        for j in range(open_k + 1, close_k):
            t = self.toks[j]
            if t.kind == "op" and t.text in "([{":
                depth += 1
            elif t.kind == "op" and t.text in ")]}":
                depth -= 1
            elif t.kind == "op" and t.text == "," and depth == 0:
                args.append((start, j))
                start = j + 1
        if close_k > open_k + 1:
            args.append((start, close_k))
        return args

    def is_field(self, k):
        return k > 0 and self.toks[k - 1].kind == "op" and self.toks[k - 1].text in (".", ":")

    def is_key(self, k):
        nxt = self.toks[k + 1].text if k + 1 < len(self.toks) else ""
        prev = self.toks[k - 1].text if k else ""
        return nxt == "=" and prev in ("{", ",", ";") and self.in_table(k)

    def in_table(self, k):
        depth = 0
        for j in range(k - 1, -1, -1):
            x = self.toks[j].text if self.toks[j].kind == "op" else ""
            if x in (")", "]", "}"):
                depth += 1
            elif x in ("(", "[", "{"):
                if depth == 0:
                    return x == "{"
                depth -= 1
        return False

    def simple(self, a, b):
        t = self.toks[a:b]
        if len(t) == 1:
            return True
        return all((x.kind == "name") if n % 2 == 0 else x.text == "." for n, x in enumerate(t)) and len(t) % 2 == 1

    def lit_int(self, a, b):
        if b - a == 1 and self.toks[a].kind == "num" and re.fullmatch(r"\d+", self.toks[a].text):
            return int(self.toks[a].text)
        return None

    def is_decl_target(self, k):
        j = k
        while j + 1 < len(self.toks) and self.toks[j + 1].text == ",":
            j += 2
        if j + 1 >= len(self.toks) or self.toks[j + 1].text != "=" or self.toks[j].kind != "name":
            return False
        i = k
        while i > 0 and self.toks[i - 1].text == "," and self.toks[i - 2].kind == "name":
            i -= 2
        return i == 0 or self.toks[i - 1].text in ("local", ";", "end", "do", "then", "else") or self.toks[i - 1].kind == "str" or self.line(i - 1) != self.line(i)
