"""Generates core/lang_data.inc (compressed UI texts) from the core/lang*.inc source tables.

  python3 tools/gen_lang.py          writes core/lang_data.inc
  python3 tools/gen_lang.py --check  exits with status 1 when core/lang_data.inc does not match the sources"""
import pathlib
import re
import sys
import zlib

CORE = pathlib.Path(__file__).resolve().parent.parent / "core"
OUT = CORE / "lang_data.inc"
LANGS = ["en", "ru", "uk", "zh", "es", "pt", "de", "fr", "ja"]         # The order matches TC_LANG_* in tc.h and langs[] in core/lang.inc.
STR = r'"(?:[^"\\]|\\.)*"'
BLOCK = 1024                                                         # Maximum unpacked block size in bytes. The cache in core/lang_pack.inc holds several blocks.


def uncomment(src: str) -> str:
    out, i = [], 0
    while i < len(src):
        if src[i] == '"':
            m = re.compile(STR).match(src, i)
            out.append(m.group(0)); i = m.end()
        elif src.startswith("/*", i):
            i = src.index("*/", i) + 2
        elif src.startswith("//", i):
            i = src.find("\n", i) if src.find("\n", i) >= 0 else len(src)
        else:
            out.append(src[i]); i += 1
    return "".join(out)


def cbytes(lits: str) -> bytes:
    out = bytearray()
    for lit in re.findall(STR, lits):
        b, i = lit[1:-1].encode("utf-8"), 0
        while i < len(b):
            c = b[i]
            if c != 0x5C:
                out.append(c); i += 1; continue
            n = chr(b[i + 1])
            if n == "x":
                j = i + 2
                while j < len(b) and chr(b[j]) in "0123456789abcdefABCDEF":
                    j += 1
                out.append(int(b[i + 2:j], 16) & 255); i = j
            elif n in "01234567":
                j = i + 1
                while j < len(b) and j < i + 4 and chr(b[j]) in "01234567":
                    j += 1
                out.append(int(b[i + 1:j], 8) & 255); i = j
            else:
                out.append({"n": 10, "t": 9, "r": 13, '"': 34, "\\": 92, "'": 39, "?": 63, "a": 7}[n]); i += 2
    return bytes(out)


def ids(name: str) -> list[str]:
    m = re.search(rf"#define {name}\(X\) \\?\n?(.*?)\n(?!\s+X\()", uncomment((CORE / "lang.inc").read_text(encoding="utf-8")), re.S)
    return re.findall(r"X\((S_\w+)\)", m.group(1))


def menu_texts(code: str) -> dict[str, tuple[bytes, bytes]]:
    src = uncomment((CORE / f"lang_{code}.inc").read_text(encoding="utf-8"))
    out = {}
    for m in re.finditer(rf"T\(\s*(S_\w+)\s*,\s*((?:{STR}\s*)+),\s*((?:{STR}\s*)+)\)", src):
        out[m.group(1)] = (cbytes(m.group(2)), cbytes(m.group(3)))
    return out


def shell_rows(path: pathlib.Path) -> list[tuple[bytes, bytes]]:
    src = uncomment(path.read_text(encoding="utf-8"))
    return [(cbytes(a), cbytes(b)) for a, b in re.findall(rf"\{{\s*((?:{STR}\s*)+),\s*((?:{STR}\s*)+)\}}", src)]


def reasons() -> tuple[int, list[list[bytes]]]:
    src = uncomment((CORE / "lang_launch.inc").read_text(encoding="utf-8"))
    n = len(re.search(r"enum \{([^}]*)\}", src).group(1).split(",")) - 1
    body = src[src.index("reasons[TC_LANGS][REASONS] = {"):]
    rows = [[cbytes(x) for x in re.findall(STR, r)] for r in re.findall(r"\{([^{}]*)\}", body.split("=", 1)[1])]
    return n, rows


def fnv(b: bytes) -> int:
    h = 0x811C9DC5
    for c in b:
        h = ((h ^ c) * 0x01000193) & 0xFFFFFFFF
    return h


def clit(b: bytes) -> str:
    """Use three-digit octal escapes so that a following digit is not read as part of the escape."""
    out = bytearray(b'"')
    for c in b:
        out += b"\\\\" if c == 92 else b'\\"' if c == 34 else b"\\n" if c == 10 else f"\\{c:03o}".encode() if c < 32 or c == 127 else bytes([c])
    return (out + b'"').decode("utf-8")


def deflate(b: bytes) -> bytes:
    co = zlib.compressobj(9, zlib.DEFLATED, -15)
    return co.compress(b) + co.flush()


def carray(name: str, b: bytes) -> list[str]:
    lines = [f"static const uint8_t {name}[{len(b)}] = {{"]
    for i in range(0, len(b), 24):
        lines.append("    " + ", ".join(f"0x{x:02x}" for x in b[i:i + 24]) + ",")
    return lines + ["};"]


def generate() -> str:
    main, rx = ids("STR_LIST"), ids("STR_LIST_RX")
    menu = {c: menu_texts(c) for c in LANGS}
    en_rows = shell_rows(CORE / "lang_shell.inc")
    keys = [k for k, _ in en_rows]
    hashes = [fnv(k) for k in keys]
    if len(set(hashes)) != len(hashes):
        sys.exit("gen_lang.py: two launcher keys have the same FNV-1a hash: give one of them other words")
    shell = {"en": [t for _, t in en_rows], "ru": [b"" for _ in keys]}                 # Russian entries are empty: the key is the Russian text, and tc_sys_tr returns the key.
    for c in LANGS[2:]:
        rows = dict(shell_rows(CORE / f"lang_shell_{c}.inc"))
        shell[c] = [rows.get(k, t) for k, t in en_rows]
    nreasons, reason_rows = reasons()
    if len(reason_rows) != len(LANGS) or any(len(r) != nreasons for r in reason_rows):
        sys.exit("gen_lang.py: lang_launch.inc does not have every reason in every language")

    def texts(c: str, id_list: list[str]) -> list[bytes]:
        out = []
        for i in id_list:
            full, brief = menu[c].get(i) or menu["en"][i]
            out += [full, brief]
        return out

    L = ["/* lang_data.inc - generated by tools/gen_lang.py from core/lang_<code>.inc, lang_shell*.inc and lang_launch.inc; do not edit (tests/run.sh checks it is current).",
         " * English as plain strings, every other language as raw deflate blocks of its texts (core/lang_pack.inc). Included by lang_pack.inc. */",
         f"enum {{ LP_MAIN = {len(main)}, LP_SHELL = {len(keys)}, LP_REASONS = {nreasons}, LP_RX = {len(rx)} }};"]
    L.append(f"static const uint32_t lp_shell_hash[LP_SHELL] = {{ {', '.join(f'0x{h:08x}' for h in hashes)} }};   /* FNV-1a of each Russian key */")
    en_main = texts("en", main)
    L.append("static const char *const lp_en_main[LP_MAIN * 2] = {")
    L += [f"    {clit(en_main[2 * i])}, {clit(en_main[2 * i + 1])},   /* {main[i]} */" for i in range(len(main))]
    L.append("};")
    L.append("static const char *const lp_en_shell[LP_SHELL] = {")
    L += [f"    {clit(t)}," for t in shell["en"]]
    L.append("};")
    L.append("static const char *const lp_en_reason[LP_REASONS] = {")
    L += [f"    {clit(t)}," for t in reason_rows[0]]
    L.append("};")
    L.append("#if TC_RECEIVE_SCREEN")
    en_rx = texts("en", rx)
    L.append("static const char *const lp_en_rx[LP_RX * 2] = {")
    L += [f"    {clit(en_rx[2 * i])}, {clit(en_rx[2 * i + 1])},   /* {rx[i]} */" for i in range(len(rx))]
    L.append("};")
    L.append("#endif")
    blocks_raw = []

    def packed(c: str, name: str, sections: list[list[bytes]]) -> str:
        z_all, table, index = bytearray(), [], 0
        for sec in sections:
            cur, first = b"", index
            for t in sec + [None]:
                item = t + b"\0" if t is not None else None
                if item is not None and len(item) > BLOCK:
                    sys.exit(f"gen_lang.py: a text of {c} is longer than a block ({len(item)} > {BLOCK} bytes)")
                if cur and (item is None or len(cur) + len(item) > BLOCK):
                    z = deflate(cur)
                    assert zlib.decompress(z, -15) == cur
                    table.append((len(z_all), len(z), len(cur), first))
                    z_all.extend(z)
                    blocks_raw.append(len(cur))
                    cur, first = b"", index
                if item is not None:
                    cur += item
                    index += 1
        L.extend(carray(f"lp_{name}_z_{c}", bytes(z_all)))
        L.append(f"static const lp_block lp_{name}_b_{c}[] = {{ " + ", ".join(f"{{ {o}, {n}, {r}, {f} }}" for o, n, r, f in table) + " };")
        return f"{{ lp_{name}_z_{c}, lp_{name}_b_{c}, {len(table)} }}"

    langs = [packed(c, "t", [texts(c, main), shell[c], reason_rows[li]]) for li, c in enumerate(LANGS[1:], 1)]
    L.append("static const lp_lang lp_langs[TC_LANGS] = { { 0, 0, 0 }, " + ", ".join(langs) + " };   /* English: the plain strings above */")
    L.append("#if TC_RECEIVE_SCREEN")
    rxl = [packed(c, "rx", [texts(c, rx)]) for c in LANGS[1:]]
    L.append("static const lp_lang lp_rx_langs[TC_LANGS] = { { 0, 0, 0 }, " + ", ".join(rxl) + " };")
    L.append("#endif")
    L.insert(4, f"enum {{ LP_BLOCK = {max(blocks_raw)} }};   /* bytes of the largest block unpacked */")
    L.insert(5, "typedef struct { uint16_t z_off, z_len, raw_len, first; } lp_block;   /* a block of a language: where its deflate stream is, its size unpacked, the index of its first text */")
    L.insert(6, "typedef struct { const uint8_t *z; const lp_block *block; uint16_t blocks; } lp_lang;")
    return "\n".join(L) + "\n"


if __name__ == "__main__":
    text = generate()
    if sys.argv[1:] == ["--check"]:
        if not OUT.exists() or OUT.read_text(encoding="utf-8") != text:
            sys.exit("core/lang_data.inc is not what core/lang*.inc make: run python3 tools/gen_lang.py")
    else:
        OUT.write_text(text, encoding="utf-8")
