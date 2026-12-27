#!/usr/bin/env python3
"""Tests of the minimum engine version of a cart. Run from engine/ (tests/run.sh)."""
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ENGINE = os.path.join(HERE, "..")
sys.path.insert(0, os.path.join(ENGINE, "tools"))
sys.path.insert(0, HERE)
import engine_need  # noqa: E402
import gen_bindings  # noqa: E402
import mkwasm  # noqa: E402
import pack  # noqa: E402

failures = 0


def check(cond, what):
    global failures
    if not cond:
        failures += 1
        print(f"FAIL test_engine_need: {what}")


def refused(text):
    try:
        gen_bindings.parse(text)
    except AssertionError:
        return True
    return False


def min_engine(type_name, raw, since, min_eng=1, blobs=None):
    head, _ = pack.build(type_name, "" if type_name == "data" else "x", "X", "tgt" if type_name == "data" else "", min_eng, True, raw, blobs=blobs, since=since)
    return int.from_bytes(head[8:10], "little")


check(refused("void foo() = tc_foo()"), "a function line without ` @N` is refused")
check(refused("const FOO = 1"), "a constant line without ` @N` is refused")
check(not refused("void foo() = tc_foo() @3") and not refused("const FOO = 1 @3"), "a line with ` @N` is accepted")
with open(os.path.join(ENGINE, "core", "cart.h"), encoding="utf-8") as f:
    engine_version = int(re.search(r"#define TC_ENGINE_VERSION (\d+)", f.read())[1])
check(engine_version == pack.ENGINE_VERSION, "pack.py ENGINE_VERSION is TC_ENGINE_VERSION")
real = engine_need.since_table()
check(real and all(1 <= v <= engine_version for v in real.values()), f"every api.def version is 1..{engine_version}")
check(real["engine_version"] == 1 and real["cls"] == 1 and real["BTN_A"] == 1, "api.def: the names of 1.0 are 1, engine_version and a constant included")
check(real["spr"] == 1 and real["hints"] == 1 and real["engine"] == 1, "lua_names.def: the hand-written Lua globals have their version too")

def refused_name(text):
    try:
        gen_bindings.parse_lua_names(text, {"cls"})
    except SystemExit:
        return True
    return False


check(refused_name("foo") and refused_name("cls @2") and refused_name("foo @2\nfoo @2") and not refused_name("foo @2"), "lua_names.def: a line without ` @N`, an api.def name and a repeated name are refused")
check("sys_count" not in real, "the shell's sys group is not a name a cart can use")

# 2. Lua: global names of the source and of its parts; fields, strings and comments do not count
T = {"old": 2, "new": 3, "newer": 4}
need = lambda src: engine_need.lua_need([src], T)
check(need("old()") == 2 and need("old() new()") == 3 and need("x = 1") == 0, "Lua: the largest version of the names used")
check(need("t.new = 1; o:newer()") == 0 and need("-- new\nx = 1") == 0 and need("x = 'new' --[[ newer ]] .. [==[ new ]==]") == 0, "Lua: a field, a comment and a string are no use")
check(need("local new = 1") == 3 and need("t = {new = 1}") == 3, "Lua: a local or a table key of an engine name counts (never too low)")
check(need("a..new") == 3 and need("x = ... new") == 3, "Lua: a name after .. or ... is a global")

check(min_engine("lua", b"old()\n", T) == 2 and min_engine("lua", b"x = 1\n", T) == 1, "pack: Lua min_engine from the names used; 1 when none")
check(min_engine("lua", b"old() new()\n", T) == 3, "pack: a name of a later version raises min_engine")
check(min_engine("lua", b"old()\n", T, min_eng=5) == 5 and min_engine("lua", b"new()\n", T, min_eng=2) == 3, "pack: --min-engine raises, never lowers")
check(min_engine("lua", b"x = 1\n", T, blobs=[("part.lua", b"newer()\n"), ("data.bin", b"new")]) == 4, "pack: the Lua parts count, other blobs do not")
check(min_engine("wasm", mkwasm.module(["old", "new"]), T) == 3 and min_engine("wasm", mkwasm.module(["unknown"]), T) == 1, "pack: WASM imports; an unknown import adds nothing")
check(min_engine("wasm", b"\0asm\1\0\0\0\x02\xff", T) == 1, "pack: a broken module adds nothing")
check(min_engine("data", b"rom", T, min_eng=1) == 1, "pack: a data cart has no names")

B = os.path.join(ENGINE, "build", "engine_need")
os.makedirs(B, exist_ok=True)
shutil.copy(os.path.join(ENGINE, "..", "cli", "src", "engine_need.c"), B)            # The source is copied so that its #include "..." lines find the test tables in the same directory first.
S = {"bell": 2, "guitar": 3}
for name, table in (("api_since.inc", T), ("instrument_since.inc", S)):
    with open(os.path.join(B, name), "w", encoding="utf-8") as f:
        f.writelines(f'    {{"{n}", {v}}},\n' for n, v in sorted(table.items()))
subprocess.run([*os.environ["CC"].split(), "-std=c11", "-O1", "-Wall", "-Wextra", "-Werror", "-D_POSIX_C_SOURCE=200809L", "-I../cli/src", "-Icore", os.path.join(B, "engine_need.c"), "tests/engine_need_main.c", "-o", os.path.join(B, "need")], cwd=ENGINE, check=True)


def c_need(kind, data):
    return int(subprocess.run([os.path.join(B, "need"), kind], input=data, capture_output=True, check=True).stdout)


for src in ("old()", "old() new()", "x = 1", "t.new = 1; o:newer()", "-- new\nx = 1", "x = 'new' --[[ newer ]] .. [==[ new ]==]", "local new = 1", "t = {new = 1}", "a..new", "x = ... new", "newer()"):
    check(c_need("lua", src.encode()) == need(src), f"C, Lua: {src!r} needs {need(src)}, as in engine_need.py")
for names in (["old", "new"], ["unknown"], ["newer"]):
    module = mkwasm.module(names)
    check(c_need("wasm", module) == engine_need.wasm_need(module, T), f"C, WASM: imports {names}")
for text in (b'wave="@Guitar"', b"inst 1 @bell", b"@bell @guitar", b"@nothing"):
    check(c_need("text", text) == engine_need.text_need(text, S), f"C, instruments: {text!r}")

sys.exit(1 if failures else 0)
