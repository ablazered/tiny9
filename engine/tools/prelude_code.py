"""Bytecode of the parts of the API prelude in core/p8_lua.inc (written by tools/gen_bindings.py).
`prelude_code.py --check` fails when the Lua texts or the Lua core changed after core/p8_lua.inc was made."""
import hashlib
import os
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = ROOT / "core/p8_lua.inc"
MARK = "/* made from: "


def sources() -> list[pathlib.Path]:
    lua = ROOT / "third_party/lua"
    return [*sorted((ROOT / "core").glob("p8*.lua")), ROOT / "core/fx.lua", *sorted(lua.glob("*.c")), *sorted(lua.glob("*.h")), ROOT / "tools/prelude_code.c"]


def mark() -> str:
    h = hashlib.sha256()
    for p in sources():
        h.update(p.name.encode() + b"\0" + p.read_bytes().replace(b"\r\n", b"\n") + b"\0")
    return f"{MARK}{h.hexdigest()[:32]} (tools/prelude_code.py --check) */\n"


def compiler() -> pathlib.Path:
    exe = ROOT / "build/prelude_code"
    if exe.exists() and all(p.stat().st_mtime < exe.stat().st_mtime for p in [*sources(), ROOT / "tools/sources.sh"]):
        return exe
    exe.parent.mkdir(exist_ok=True)
    cmd = '. tools/env.sh; for f in $LUA_SRC; do set -- "$@" third_party/lua/$f.c; done; $CC -std=gnu11 -O1 -w $LUA_FLAGS tools/prelude_code.c "$@" -lm -o "$OUT"'
    tmp = exe.with_suffix(f".{os.getpid()}")
    subprocess.run(["sh", "-euc", cmd], cwd=ROOT, env={**os.environ, "OUT": str(tmp)}, check=True)
    tmp.replace(exe)
    return exe


def compile_part(text: str) -> bytes:
    return subprocess.run([str(compiler())], input=text.encode(), stdout=subprocess.PIPE, check=True).stdout


if __name__ == "__main__":
    if sys.argv[1:] != ["--check"]:
        sys.exit("usage: prelude_code.py --check   (tools/gen_bindings.py writes core/p8_lua.inc)")
    if mark() not in OUT.read_text(encoding="utf-8"):
        sys.exit("core/p8_lua.inc is stale (core/p8*.lua, core/fx.lua or third_party/lua changed): run python3 tools/gen_bindings.py")
