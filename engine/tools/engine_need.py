"""engine_need.py: the lowest engine version a program needs, from the engine names it uses (docs/versioning.md "The minimum engine of a cart").

Every function and constant of tools/api.def, and every hand-written Lua global of tools/lua_names.def, carries the engine version it first appeared in (` @N`). A cart's min_engine_version is the largest of them over what the
program uses: a Lua program's global names that are api.def names (a local variable or a table key of the same name counts too: the answer may be too high, never too low),
a WASM program's imports of module "env". cli/src/engine_need.c does the same for `tiny9 pack` and `tiny9 check` from the table gen_bindings.py writes."""
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "aot"))
import gen_bindings  # noqa: E402
import lua_lex  # noqa: E402
import wasminfo  # noqa: E402

API_DEF = os.path.join(HERE, "api.def")


def since_table(api_def=API_DEF):
    """{name: engine version} of every name a cart can use: api.def (the shell's sys group is not one) and tools/lua_names.def (the hand-written Lua globals)."""
    with open(api_def, encoding="utf-8") as f:
        fns, consts = gen_bindings.parse(f.read())
    return {**{f.name: f.since for f in fns if f.group != "sys"}, **{c.name: c.since for c in consts if c.group == "base"}, **gen_bindings.load_lua_names(fns, consts)}


def lua_need(sources, since):
    need = 0
    for src in sources:
        toks = lua_lex.tokenize(src.decode("utf-8", "replace") if isinstance(src, bytes) else src)
        for prev, tok in zip([None] + toks, toks):
            if tok.kind == "name" and tok.text in since and not (prev and prev.kind == "op" and prev.text in (".", ":")):
                need = max(need, since[tok.text])
    return need


def instrument_table(path=os.path.join(HERE, "instruments.def")):
    """{name: engine version} of the shared instruments and their other names (tools/instruments.def)"""
    return {n: r[1] for r in instrument_rows(path) for n in (r[0], *r[4])}


def instrument_rows(path=os.path.join(HERE, "instruments.def")):
    """[(name, engine version, crc32, fallback synth voice, [other names])]"""
    with open(path, encoding="utf-8") as f:
        return [(n, int(v.lstrip("@")), crc, like, [] if other == "-" else other.split(",")) for n, v, crc, like, other in (line.split() for line in f if line.strip() and not line.startswith("#"))]


def text_need(text, table):
    return max((table.get(m[1].lower().replace(b"-", b"_").decode(), 0) for m in re.finditer(rb"@([A-Za-z0-9_-]+)", text)), default=0)


def song_need(data, table):
    """Engine version that the "@NAME" shared instruments of tracker grid text or of a sampleless XM need. Any other file gives 0."""
    if data.lstrip()[:7].lower() == b"tracker":
        return text_need(data, table)
    if len(data) < 80 or data[:17] != b"Extended Module: ":
        return 0
    need = 0
    try:
        npat, nins = struct.unpack_from("<HH", data, 70)
        at = 60 + struct.unpack_from("<I", data, 60)[0]
        for _ in range(npat):
            at += struct.unpack_from("<I", data, at)[0] + struct.unpack_from("<H", data, at + 7)[0]
        for _ in range(nins):
            head, samples = at + struct.unpack_from("<I", data, at)[0], struct.unpack_from("<H", data, at + 27)[0]
            if not samples and data[at + 4:at + 5] == b"@":
                need = max(need, table.get(data[at + 5:at + 26].split(b"\0")[0].strip().decode("latin-1"), 0))
            at = head + 40 * samples + sum(struct.unpack_from("<I", data, head + 40 * k)[0] for k in range(samples))
    except struct.error:
        pass
    return need


def wasm_need(module, since):
    """Highest engine version of the "env" imports. An unknown import counts as 0 because the loader rejects it."""
    if module[:4] != b"\0asm":
        return 0
    try:
        imports = wasminfo.parse(module)["imports"]
    except (IndexError, ValueError, UnicodeDecodeError):
        return 0
    return max([since.get(name, 0) for mod, name, _, _ in imports if mod == "env"], default=0)
