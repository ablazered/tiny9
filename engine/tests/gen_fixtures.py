#!/usr/bin/env python3
"""Write the test_cart fixtures to OUTDIR: cartridges (made by tools/pack.py) and raw deflate streams (zlib)."""
import os
import random
import subprocess
import sys
import zlib

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import pack as packer  # noqa: E402

out = sys.argv[1]
here = os.path.dirname(os.path.abspath(__file__))
pack = os.path.join(here, "..", "tools", "pack.py")
os.makedirs(out, exist_ok=True)
rng = random.Random(42)


def put(name, data):
    with open(os.path.join(out, name), "wb") as f:
        f.write(data)


def run_pack(src, dst, *args):
    subprocess.run([sys.executable, pack, *args, os.path.join(out, src), os.path.join(out, dst)],
                   check=True, stderr=subprocess.DEVNULL)


def text(n):
    words = ["lamp", "swan", "raven", "tower", "bridge", "thames", "light", "keeper", "shift", "gas"]
    s = b""
    while len(s) < n:
        s += rng.choice(words).encode() + rng.choice([b" ", b" ", b", ", b".\n"])
    return s[:n]


def deflate(data, level):
    co = zlib.compressobj(level, zlib.DEFLATED, -15)
    return co.compress(data) + co.flush()


put("hello.lua", text(3000) + "\n-- Привет\n".encode())
put("prog.wasm", b"\0asm\1\0\0\0" + bytes(rng.randrange(256) for _ in range(500)) + bytes(2000))
put("rom.bin", bytes(rng.randrange(256) for _ in range(300)) + text(700))
run_pack("hello.lua", "lua.t9", "--type", "lua", "--id", "example", "--name", "Пример")
run_pack("hello.lua", "lua_raw.t9", "--type", "lua", "--id", "example", "--name", "Пример", "--no-compress")
run_pack("prog.wasm", "wasm.t9", "--type", "wasm", "--id", "sample", "--name", "Sample")
run_pack("rom.bin", "data.t9", "--type", "data", "--target", "chip8", "--name", "Pong ROM")
put("noise.bin", bytes(rng.randrange(256) for _ in range(400)))
put("empty.bin", b"")
run_pack("noise.bin", "noise.t9", "--type", "wasm", "--id", "noise", "--name", "Noise")
run_pack("empty.bin", "empty.t9", "--type", "data", "--target", "chip8", "--name", "Empty")
run_pack("hello.lua", "min2.t9", "--type", "lua", "--id", "x", "--name", "Future", "--min-engine", "2")

for size in (0, 1, 1024, 65536):
    kinds = {"rand": bytes(rng.randrange(256) for _ in range(size)), "text": text(size), "zeros": bytes(size)}
    for kind, data in kinds.items():
        put(f"{kind}_{size}.raw", data)
        for level in (0, 1, 9):
            put(f"{kind}_{size}_l{level}.def", deflate(data, level))

ranges = []
for cp in range(0x110000):
    try:
        packer.check_name(chr(cp))
    except packer.CartError:
        if ranges and ranges[-1][1] == cp - 1:
            ranges[-1][1] = cp
        else:
            ranges.append([cp, cp])
lua_sample = open(os.path.join(here, "..", "..", "examples", "lua-example", "main.lua"), "rb").read()
put("dict.lua", lua_sample)
run_pack("dict.lua", "dict.t9", "--type", "lua", "--id", "dict-on", "--name", "Dict")
run_pack("dict.lua", "dict_off.t9", "--type", "lua", "--id", "dict-off", "--name", "Dict", "--no-dict")
for dlen in (1, 100, 32768):
    zd = bytes(rng.randrange(256) for _ in range(dlen // 2)) + text(dlen - dlen // 2)
    data = zd[-300:] + text(2000) + zd[:200] + zd[dlen // 3:dlen // 3 + 500]
    co = zlib.compressobj(9, zlib.DEFLATED, -15, 9, zlib.Z_DEFAULT_STRATEGY, zd)
    put(f"zd{dlen}.dict", zd)
    put(f"zd{dlen}.raw", data)
    put(f"zd{dlen}.def", co.compress(data) + co.flush())

put("name_reject.txt", "".join(f"{lo:x} {hi:x}\n" for lo, hi in ranges).encode())
