"""Writes the first inputs of the fuzz targets.

Usage, from engine/: seeds.py OUTDIR
Run tests/run.sh and a page build first. Missing input files are skipped.
Output: OUTDIR/seeds-{music,modem_wave,modem_pkt,cart,wasm,wasm_gen}.
With MODEM_REF (see tests/run.sh) and numpy, the output also has short signals of the reference encoder."""
import os, pathlib, random, struct, sys, zlib

OUT = pathlib.Path(sys.argv[1])
B = pathlib.Path("build")


def put(target, name, data):
    d = OUT / f"seeds-{target}"
    d.mkdir(parents=True, exist_ok=True)
    (d / name).write_bytes(data)


def small_mod(tag=b"M.K.", ch=4):
    head = b"seed".ljust(20, b"\0")
    for i in range(31):
        head += b"smp".ljust(22, b"\0") + struct.pack(">HBBHH", 32 if i < 3 else 0, i & 15, 64, 0 if i else 8, 16 if i < 2 else 1)
    head += bytes([2, 0]) + bytes([0, 1]) + bytes(126) + tag
    rng, pat = random.Random(ch), b""
    for c in range(2 * 64 * ch):
        per = rng.choice([0, 0, 214, 428, 856, 113]); ins = rng.randrange(4)
        pat += bytes([per >> 8, per & 255, ins << 4 | c // 3 % 16, rng.choice([0, 1, 0x11, 0x42, 0xF0, 0x7F])])
    return head + pat + bytes(i * 7 & 255 for i in range(3 * 64))


def small_xm(channels=2, linear=1):
    h = b"Extended Module: " + b"seed".ljust(20) + b"\x1a" + b"tests".ljust(20) + struct.pack("<HI", 0x104, 276)
    h += struct.pack("<8H", 2, 0, channels, 2, 2, linear, 6, 125) + bytes([0, 1]).ljust(256, b"\0")
    rng = random.Random(channels)
    for p in range(2):
        rows, d = 40, b""
        for c in range(rows * channels):
            if rng.random() < .3: d += b"\x80"
            else: d += bytes([rng.choice([0, 37, 49, 61, 97]), rng.randrange(3), rng.randrange(256), c % 36, rng.choice([0, 1, 0x21, 0xF3, 0x42])])
        h += struct.pack("<IBHH", 9, 0, rows, len(d)) + d
    for ins in range(2):
        env = struct.pack("<24H", *[v for i in range(12) for v in (i * 8, (i * 13) % 65)])
        h += struct.pack("<I", 263) + b"ins".ljust(22) + struct.pack("<BHI", 0, 2, 40) + bytes(i & 1 for i in range(96)) + env * 2
        h += bytes([4, 3, 1, 0, 2, 1, 0, 2, 7, 7, ins, 4, 5, 6]) + struct.pack("<H", 512) + bytes(22)
        h += struct.pack("<IIIBbBBbB", 64, 8, 32, 64, 5, 2 if ins else 1, 128, 0, 0) + b"smp".ljust(22)
        h += struct.pack("<IIIBbBBbB", 128, 0, 128, 50, -5, 0x11, 20, 12, 0) + b"smp".ljust(22)
        h += bytes(i * 5 & 255 for i in range(64 + 128))
    return h


def small_s3m():
    order = bytes([0, 1, 254, 1, 255, 255])
    n_ins, n_pat = 2, 2
    h = bytearray(b"seed".ljust(28, b"\0") + b"\x1a\x10\0\0" + struct.pack("<HHHHHH", len(order), n_ins, n_pat, 0, 0x1320, 2) + b"SCRM" + bytes([64, 6, 125, 0xB0, 0, 0xFC]) + bytes(10))
    h += bytes([0, 8, 1, 9]) + bytes([255]) * 28 + order
    para = len(h)
    h += bytes(2 * (n_ins + n_pat)) + bytes([0x2C] * 32)
    ptr = []
    pad = lambda: h.extend(bytes(-len(h) % 16))
    for i in range(n_ins):
        pad(); ptr.append(len(h) // 16)
        at = len(h) + 80
        h += bytes([1]) + bytes(12) + bytes([at >> 20 & 255]) + struct.pack("<H", at >> 4 & 0xFFFF) + struct.pack("<III", 64, 8, 48) + bytes([60, 0, 0, i]) + struct.pack("<I", 8363) + bytes(12) + b"smp".ljust(28, b"\0") + b"SCRS"
        h += bytes(i * 9 & 255 for i in range(64))
    rng = random.Random(3)
    for p in range(n_pat):
        pad(); ptr.append(len(h) // 16)
        d = b""
        for row in range(64):
            for c in range(4):
                if rng.random() < .5: d += bytes([0xE0 | c, rng.choice([0x40, 0x52, 254, 255]), rng.randrange(3), rng.randrange(65), 1 + (row + c) % 26, rng.randrange(256)])
            d += b"\0"
        h += struct.pack("<H", len(d) + 2) + d
    h[para:para + 2 * len(ptr)] = struct.pack(f"<{len(ptr)}H", *ptr)
    return bytes(h)


put("music", "small.mod", small_mod()); put("music", "small6.mod", small_mod(b"6CHN", 6)); put("music", "small12.mod", small_mod(b"12CH", 12))
put("music", "small.xm", small_xm()); put("music", "small-amiga.xm", small_xm(4, 0)); put("music", "small.s3m", small_s3m())
put("music", "grid.txt", b"tracker\ntempo 140 rows 4 loop\ninst 1 @guitar vol=0.5\ninst 2 wave=saw vol=0.3 decay=40\ninst 3 @hihat\npattern a\nC-4 01 v40 047 | C-2 02 ... 105 | C-4 03 ... ...\nE-4 .. ... 304 | ... .. v20 A04 | === .. ... ED3\n^^^ .. ... 484 | G-2 02 ... EC2 | C-4 03 v64 F05\norder a a\n")
for f in (B / "instruments" / "blobs" / "named.xm", B / "instruments" / "joined.xm"):
    if f.is_file(): put("music", f.name, f.read_bytes())
for f in sorted((B / "music" / "src").glob("*")) if (B / "music" / "src").is_dir() else []:
    if f.suffix in (".mod", ".xm", ".s3m") and f.stat().st_size < 200000: put("music", f.name, f.read_bytes())

# Each cart seed starts with a flags byte of 15, which corrects every checksum.
carts = [p for d in ("cart", "launch", "aot", "cover", "window", "blobs", "help") for p in sorted((B / d).glob("*.t9")) if not p.name.startswith(("many", "plain"))] + sorted((B / "carts").glob("*.t9"))
for p in carts:
    if p.stat().st_size <= 262000: put("cart", f"{p.parent.name}-{p.name}", b"\x0f" + p.read_bytes())


def tlv(tag, b): return struct.pack("<BH", tag, len(b)) + b
def deflate(b): c = zlib.compressobj(9, zlib.DEFLATED, -15); return c.compress(b) + c.flush()
def blocks(raw, log2=12):
    parts = [raw[i:i + (1 << log2)] for i in range(0, len(raw), 1 << log2)]
    z = [min(deflate(p), p, key=len) for p in parts]
    at, table = 1 + 4 * (len(z) + 1), b""
    for s in z: table += struct.pack("<I", at); at += len(s)
    return bytes([log2]) + table + struct.pack("<I", at) + b"".join(z)
def cart(kind, flags, body, raw_len, ext=b"", part=b"", name=b"Seed", target=b"", ident=b"seed", engine=3):
    strs = b"".join(bytes([len(s)]) + s for s in (name, target, ident)) + ext
    return b"TCRT" + struct.pack("<BBBBHHIII", 1, kind, flags, 0, engine, 24 + len(strs), len(body), raw_len, 0) + strs + body + part


text = b"function _init() x = 1 end function _draw() cls() end " * 200
put("cart", "s-blocks", b"\x0f" + cart(3, 1 | 64, blocks(text), len(text), target=b"prog", ident=b""))
put("cart", "s-ranged", b"\x0f" + cart(3, 64, text, len(text), target=b"prog", ident=b""))
part = blocks(text[::-1])
put("cart", "s-aot", b"\x0f" + cart(1, 1 | 16, deflate(text), len(text), tlv(0x0D, struct.pack("<BHIIII", 1, 2, 65536, len(text), len(part), zlib.crc32(part))), part))
noise = random.Random(9).randbytes(5000)
mixed = text[:4096] + noise + text[:9000]
put("cart", "s-blocks-noise", b"\x0f" + cart(3, 1 | 64, blocks(mixed), len(mixed), target=b"prog", ident=b""))
part = blocks(mixed * 3)
put("cart", "s-aot-noise", b"\x1f" + cart(1, 1 | 16, deflate(text), len(text), tlv(0x0D, struct.pack("<BHIIII", 1, 2, 65536, 3 * len(mixed), len(part), zlib.crc32(part))), part))
names = [b"a", b"b.bin", b"a-name-that-is-longer-than-32-bytes.txt", b"c"]
raws = [text[:3000], noise[:700], text[100:2500], b"x"]
z = [deflate(raws[0]), raws[1], deflate(raws[2]), raws[3]]
at, table = 2 + sum(18 + len(n) for n in names), bytes([1, len(names)])
for n, r, s in zip(names, raws, z): table += bytes([len(n)]) + n + struct.pack("<BIIII", s is not r, at, len(s), len(r), zlib.crc32(r)); at += len(s)
body = table + b"".join(z)
for f in (0x0F, 0x1F): put("cart", f"s-packs-{f}", bytes([f]) + cart(3, 32, body, len(body), target=b"prog", ident=b""))
for z in sorted((B / "cart").glob("*_l9.def")):
    raw = z.with_name(z.name.replace("_l9.def", ".raw"))
    if raw.is_file(): put("cart", "s-" + z.name, b"\x0f" + cart(2, 1, z.read_bytes(), raw.stat().st_size))

script = bytes([0x20, 0x00, 0x0E, 1] + [0] * 8)                  # Script bytes: chirp position, header (8 packets), number, 8 unchanged packets.
obj = cart(2, 1, deflate(text), len(text))
for n, s in (("plain", script * 4), ("parity16", bytes([0, 0, 0x0E, 1] + [0] * 8) * 4), ("noise", bytes([0x21, 0, 0x3E, 1] + [16, 9, 1, 2, 3, 4, 5, 6, 7, 8, 9, 3, 4, 40, 0, 8, 2, 200, 0]) * 6)):
    put("modem_pkt", n, bytes([min(255, (len(s) + 7) // 8)]) + s.ljust((len(s) + 7) // 8 * 8, b"\0") + obj)
    put("modem_pkt", n + "-big", bytes([255]) + (s * 60)[:2040].ljust(2040, b"\0") + bytes(random.Random(5).randrange(256) for _ in range(28000)))
rx = B / "modem" / "rx"
if (rx / "F_exact.s16").is_file():
    put("modem_wave", "exact16", b"\x00" + (rx / "F_exact.s16").read_bytes())
    put("modem_wave", "seed2", b"\x02" + (rx / "F_seed2.s16").read_bytes())
ref = os.environ.get("MODEM_REF")
if ref:
    sys.path.insert(0, ref)
    import numpy as np
    from encode import make_signal16, to_48k
    for name, profile, size, parity, repair, npk in (("f1", "F", 40, 16, 0, 1), ("f2", "F", 300, 128, .5, 2), ("f3", "F", 900, 64, .3, 8), ("a1", "A", 60, 32, 0, 1), ("a2", "A", 150, 32, 0, 1)):
        x, _ = make_signal16(cart(2, 0, text[:size], size)[:size], profile, parity, repair, sid=7, npk=npk)
        put("modem_wave", name, b"\x04" + np.round(x * 30000).astype("<i2").tobytes())
        if name == "f1": first = x
        if name == "a1": x = x.copy(); x[700:700 + len(first)] += first[:len(x) - 700]; put("modem_wave", "two", b"\x02" + np.round(x * 15000).astype("<i2").tobytes())
        if profile == "F": put("modem_wave", name + "-48", b"\x01" + np.round(to_48k(x) * 30000).astype("<i2").tobytes())
sys.path.insert(0, "tools")
import pack
for f in [*B.glob("web-carts/*.t9"), *B.glob("launch/*.wasm"), *B.glob("*.wasm"), *pathlib.Path("tests/fuzz/crash/wasm").glob("*.wasm")]:
    raw = f.read_bytes()
    if f.suffix == ".t9": raw = pack.parse(raw)["raw"]
    if raw[:4] == b"\0asm" and len(raw) < 400000 and f.name not in ("core.wasm", "cart.wasm"): put("wasm", f.stem, raw)
rng = random.Random(9)
for i in range(120): put("wasm_gen", f"{i:03}", rng.randbytes(60 + i * 20))
for d in sorted(OUT.glob("seeds-*")): print(d.name, len(list(d.iterdir())), "files")
