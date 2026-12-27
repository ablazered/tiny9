import subprocess
import sys
from pathlib import Path

ENGINE = Path(__file__).resolve().parent.parent.parent / "engine"
PACK = [sys.executable, str(ENGINE / "tools" / "pack.py")]


def pack_cart(*a):
    r = subprocess.run([*PACK, *map(str, a)], capture_output=True, text=True)
    assert r.returncode == 0, r.stderr
    return r


def wasm_module(update_body):
    sec = lambda i, b: bytes([i, len(b)]) + b
    names = b"".join(bytes([len(n)]) + n.encode() + b"\x00" + bytes([i]) for i, n in enumerate(["init", "update", "draw"]))
    bodies = [b"\x00\x0b", b"\x00" + update_body + b"\x0b", b"\x00\x0b"]
    code = b"\x03" + b"".join(bytes([len(b)]) + b for b in bodies)
    return b"\0asm\1\0\0\0" + sec(1, b"\x01\x60\x00\x00") + sec(3, bytes([3, 0, 0, 0])) + sec(7, b"\x03" + names) + sec(10, code)


def broken_carts(out):
    out.mkdir(parents=True, exist_ok=True)
    (out / "trap.wasm").write_bytes(wasm_module(b"\x00"))
    pack_cart("--type", "wasm", "--id", "trap", "--name", "Trap", out / "trap.wasm", out / "trap.t9")
    (out / "bigrom.bin").write_bytes(bytes(200000))
    pack_cart("--type", "data", "--target", "chip8", "--name", "Big ROM", out / "bigrom.bin", out / "bigrom.t9")
    (out / "badrom.bin").write_bytes(b"\xff\xff\xff\xff")
    pack_cart("--type", "data", "--target", "chip8", "--name", "Bad ROM", out / "badrom.bin", out / "badrom.t9")
    (out / "blobgame.lua").write_text('-- id: noblob\n-- how: x\n-- controls: A=x\nlocal d = data("pic")\nx = 100\nfunction _update() if btn(1) then x = x + 2 end end\n'
                                      'function _draw() cls(0) print("blob " .. #d, 4, 4) circfill(x, 120, 8, 1) end\n')
    (out / "other.bin").write_bytes(bytes(range(256)))
    pack_cart("--type", "lua", "--id", "noblob", "--name", "No blob", "--blob", "other=" + str(out / "other.bin"), out / "blobgame.lua", out / "noblob.t9")
    return {n: out / f for n, f in (("trap", "trap.t9"), ("bigrom", "bigrom.t9"), ("badrom", "badrom.t9"), ("noblob", "noblob.t9"))}
