#!/usr/bin/env python3
"""check_api_names.py LUA_GLOBALS.txt - the three lists of the API must say the same (nothing is generated for the Lua functions that api.def marks `wasm`, and for those that are not
in api.def at all, so this is what stops them drifting): tools/api.def (the functions and constants of both runtimes and the shell's sys group), the Lua function globals of a plain
program (build/lua_globals.txt, written by test_api_names in tests/test_api.c) and docs/api.md (the names in backticks).
  1. every function of api.def (groups base and wasm) is a Lua function, the wasm_only ones are not (unless tools/lua_names.def has the same name: printh), and every `both` row of docs/api.md names a function of api.def;
  2. the sys group is not a global of a normal program;
  3. every function and constant of api.def (not the sys group, whose list is api.def itself; the wasm_only ones too) is in docs/api.md;
  4. every Lua function a game can call is in api.def or in docs/api.md, or in tests/api_internal.txt (helpers of the prelude that are not API);
  5. every Lua function a program can call that is not a Lua base library function has an engine version in api.def or tools/lua_names.def, and lua_names.def lists no name that is not a Lua function;
  6. the constants of the camera record and the grid faces in api.def (CAM_*, COL_*, GRID_E..GRID_CEIL) have the names and values of the enums in core/cols.h and core/grid.h."""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import gen_bindings  # noqa: E402

fns, consts = gen_bindings.parse((ROOT / "tools/api.def").read_text(encoding="utf-8"))
lua_names = gen_bindings.load_lua_names(fns, consts)
lua = set((pathlib.Path(sys.argv[1]).read_text(encoding="utf-8")).split("\n")) - {""}
docs_text = (ROOT.parent / "docs/api.md").read_text(encoding="utf-8")
documented = {w for span in re.findall(r"`([^`]*)`", docs_text) for w in re.findall(r"[A-Za-z_]\w*", span)}
both = {w for row in docs_text.splitlines() if row.startswith("|") and len(cells := [c.strip() for c in row.strip("|").split("|")]) >= 4 and cells[3] == "both"
        for span in re.findall(r"`([^`]*)`", cells[0]) for w in re.findall(r"[A-Za-z_]\w*", span)}
LUA_BASE = set("assert collectgarbage error getmetatable ipairs next pairs pcall rawequal rawget rawlen rawset select setmetatable tonumber tostring type warn xpcall".split())
internal = LUA_BASE | {n for line in (ROOT / "tests/api_internal.txt").read_text(encoding="utf-8").splitlines() if not line.startswith("#") for n in line.split()}


def header_consts():
    out = {}
    cols = (ROOT / "core/cols.h").read_text(encoding="utf-8")
    grid = (ROOT / "core/grid.h").read_text(encoding="utf-8")
    for text, start, end in ((cols, "enum {\n    CAM_EX", "};"), (cols, "enum { COL_RIDGE", "};"), (grid, "enum { GRID_E,", "};")):
        i = text.index(start)
        body = re.sub(r"/\*.*?\*/", "", text[i + len("enum {"):text.index(end, i)], flags=re.S)
        n = 0
        for item in body.split(","):
            m = re.match(r"\s*(\w+)\s*(?:=\s*(\d+))?\s*$", item)
            if not m:
                continue
            n = int(m[2]) if m[2] else n
            if m[1].startswith(("CAM_", "COL_")) or m[1] in ("GRID_E", "GRID_N", "GRID_W", "GRID_S", "GRID_FLOOR", "GRID_CEIL"):
                out[m[1]] = n
            n += 1
    return out


header = header_consts()
api_consts = {n: v for n, v, g, _ in consts if g == "base" and n.startswith(("CAM_", "COL_", "GRID_"))}
shared = {f.name for f in fns if f.group in ("base", "wasm")}
wasm_only = {f.name for f in fns if f.group == "wasm_only"}
sys_only = {f.name for f in fns if f.group == "sys"}
problems = [
    ("api.def functions that are not Lua functions", sorted(shared - lua)),
    ("api.def sys and wasm_only functions that a normal Lua program sees", sorted((sys_only | wasm_only) & lua - lua_names.keys())),
    ("docs/api.md rows marked `both` that api.def does not have", sorted(both - shared)),
    ("api.def functions missing from docs/api.md", sorted((shared | wasm_only) - documented)),
    ("api.def constants missing from docs/api.md", sorted(n for n, _, g, _ in consts if g == "base" and n not in documented)),
    ("Lua functions in neither api.def, docs/api.md nor tests/api_internal.txt", sorted(lua - shared - documented - internal)),
    ("Lua functions with no engine version (add `NAME @N` to tools/lua_names.def)", sorted(lua - LUA_BASE - shared - wasm_only - sys_only - lua_names.keys())),
    ("names in tools/lua_names.def that are not Lua functions", sorted(lua_names.keys() - lua)),
    ("constants of cols.h and grid.h that api.def does not have, or has with another value, or api.def constants the headers do not have", sorted(n for n in header.keys() | api_consts.keys() if header.get(n) != api_consts.get(n))),
    ("names in tests/api_internal.txt that are not Lua functions or are documented anyway", sorted(n for n in internal - LUA_BASE if n not in lua or n in documented or n in shared)),
]
bad = [(what, names) for what, names in problems if names]
for what, names in bad:
    print(f"api names: {what}: {' '.join(names)}")
if bad:
    sys.exit(1)
print(f"api names: {len(shared)} shared functions, {len(sys_only)} shell functions, {len(lua)} Lua functions, {len(documented)} documented names: no drift")
