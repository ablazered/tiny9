"""Checks instruments/ against tools/instruments.def and writes the fixtures of test_instruments.c to build/instruments."""
import pathlib
import struct
import subprocess
import sys
import zlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import engine_need
import pack

OUT = ROOT / "build/instruments"
lines = engine_need.instrument_rows()
files = {f.name: f.read_bytes() for f in (ROOT / "instruments").iterdir()}
names = [n for r in lines for n in (r[0], *r[4])]
assert len(set(names)) == len(names), "a name is in instruments.def twice"
assert all(len(n) <= 20 and n.replace("_", "a").isalnum() and n == n.lower() for n in names)
assert {r[0] + ".xmi" for r in lines} == set(files), "instruments/ and instruments.def have different names"
for name, since, crc, like, _ in lines:
    data = files[name + ".xmi"]
    assert 1 <= since <= pack.ENGINE_VERSION and like in ("lead", "pluck", "pad", "bass", "drum"), name
    assert f"{zlib.crc32(data):08x}" == crc, f"{name}.xmi changed: a shared instrument never changes, a new sound is a new name"
    assert data[4:26].rstrip(b"\0").decode() == name, name


def song(instruments):
    cells = b"".join(bytes((0x83, 40 + r % 12, 1 + r // 4 % 3)) + b"\x80" if r % 4 == 0 else b"\x80\x80" for r in range(64))
    head = b"Extended Module: " + b"test".ljust(20) + b"\x1a" + b"test".ljust(20) + struct.pack("<H", 0x104)
    head += struct.pack("<IHHHHHHHH", 276, 1, 0, 2, 1, 4, 1, 6, 125) + bytes(256)
    return head + struct.pack("<IBHH", 9, 0, 64, len(cells)) + cells + b"".join(instruments)


def named(name):
    return struct.pack("<I", 29) + name.encode().ljust(22, b"\0") + bytes(3)


NAMES = ("gtr", "kick", "sbass", "acc")
blobs = OUT / "blobs"
blobs.mkdir(parents=True, exist_ok=True)
(OUT / "joined.xm").write_bytes(song(files[n + ".xmi"] for n in NAMES))
(blobs / "named.xm").write_bytes(song(named("@" + n) for n in NAMES))
(blobs / "padded.xm").write_bytes(song(named(("@" + n).ljust(22)) for n in NAMES))
(blobs / "grid.txt").write_text("tracker\ntempo 120 rows 4\ninst 1 @guitar vol=0.5\ninst 2 @kick vol=0.6\n" + "A-4 01 ... ... | C-4 02 ... ...\n... .. ... ... | ... .. ... ...\nE-4 .. v40 ... | ... .. ... ...\n=== .. ... ... | C-4 02 v30 ...\n" * 4, encoding="utf-8")
(OUT / "unknown.xm").write_bytes(song(named(n) for n in ("@gtr", "@kick", "@no_such", "@acc")))
(OUT / "main.lua").write_text("function _draw() end\n", encoding="utf-8")
subprocess.run([sys.executable, "tools/pack.py", "--type", "data", "--target", "wprog", "--name", "Songs", "--blob-dir", str(blobs), str(OUT / "songs.t9")], cwd=ROOT, check=True, stdout=subprocess.DEVNULL)
subprocess.run(["sh", "tools/instruments.sh", str(OUT / "instruments.t9")], cwd=ROOT, check=True)

table = engine_need.instrument_table()
assert engine_need.song_need((blobs / "named.xm").read_bytes(), {**table, "sbass": 7}) == 7
assert engine_need.song_need((blobs / "padded.xm").read_bytes(), {**table, "sbass": 7}) == 7
assert engine_need.song_need((OUT / "joined.xm").read_bytes(), {**table, "sbass": 7}) == 0
assert engine_need.song_need((blobs / "named.xm").read_bytes()[:90], table) == 0
assert engine_need.song_need((blobs / "grid.txt").read_bytes(), {**table, "guitar": 7}) == 7
assert engine_need.text_need(b'music{tracks={{wave="@Hi-Hat"}}}', {**table, "hi_hat": 7}) == 7 and engine_need.text_need(b"@nothing user@mail", table) == 0
subprocess.run([sys.executable, "tools/pack.py", "--type", "lua", "--id", "song", "--name", "Song", "--blob-dir", str(blobs), str(OUT / "main.lua"), str(OUT / "game.t9")], cwd=ROOT, check=True, stdout=subprocess.DEVNULL)
assert pack.parse((OUT / "game.t9").read_bytes())["min_engine"] == 1
print("instruments:", len(lines), "files as in instruments.def")
