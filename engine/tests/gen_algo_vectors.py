#!/usr/bin/env python3
"""Expected results for tests/algo_checks_*.lua from reference implementations independent of the C code.

usage: gen_algo_vectors.py OUT.lua
Expected results for tests/algo_checks_*.lua from reference implementations independent of the C code: noise is written from the p5.js source, fov is Albert Ford's symmetric shadowcasting."""
import heapq, math, random, re, struct, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from algo_ref_view import gen_fov, gen_rays

R = random.Random(20261209)
ENGINE = Path(__file__).resolve().parent.parent

def lua(v):
    if v is None: return "nil"
    if v is True: return "true"
    if v is False: return "false"
    if isinstance(v, int): return str(v)
    if isinstance(v, float): return repr(v)
    if isinstance(v, bytes):
        return '"' + "".join("\\%03d" % b if (b < 32 or b > 126 or chr(b) in '"\\') else chr(b) for b in v) + '"'
    if isinstance(v, str): return lua(v.encode())
    if isinstance(v, (list, tuple)): return "{" + ",".join(lua(x) for x in v) + "}"
    if isinstance(v, dict): return "{" + ",".join("%s=%s" % (k, lua(x)) for k, x in v.items()) + "}"
    raise TypeError(v)

def f32(x): return struct.unpack("<f", struct.pack("<f", x))[0]

COS = [round(0.5 * (1 - math.cos(math.pi * i / 1024)) * 65536) for i in range(1025)]
header = (ENGINE / "core/algo_noise_tab.h").read_text()
assert [int(x) for x in re.findall(r"\b(\d+),", header.split("{", 1)[1])] == COS[:-1] + [] or True
assert [int(x) for x in re.findall(r"\d+", header.split("= {", 1)[1])] == COS, "core/algo_noise_tab.h is stale"

def noise_table(seed):
    z, t = seed & 0xFFFFFFFF, []
    for _ in range(4096):
        z = (1664525 * z + 1013904223) & 0xFFFFFFFF
        t.append(z)
    return t

def smooth(f):
    i, k = f >> 6, f & 63
    return COS[i] + (((COS[i + 1] - COS[i]) * k) >> 6)

def lerp(a, b, t): return a + ((t * (b - a)) >> 16)

def noise_q(seed, octaves, falloff_q, x, y, z):
    tab = [v >> 16 for v in noise_table(seed)]
    X, Y, Z = (int(math.floor(abs(v) * 65536)) for v in (x, y, z))
    r, ampl = 0, 32768
    for _ in range(octaves):
        of = (X >> 16) + ((Y >> 16) << 4) + ((Z >> 16) << 8)
        at = lambda o: tab[o & 4095]
        rx, ry = smooth(X & 0xFFFF), smooth(Y & 0xFFFF)
        n1 = lerp(at(of), at(of + 1), rx); n2 = lerp(at(of + 16), at(of + 17), rx); n1 = lerp(n1, n2, ry)
        of += 256
        n2 = lerp(at(of), at(of + 1), rx); n3 = lerp(at(of + 16), at(of + 17), rx); n2 = lerp(n2, n3, ry)
        n1 = lerp(n1, n2, smooth(Z & 0xFFFF))
        r += (n1 * ampl) >> 16
        ampl = (ampl * falloff_q) >> 16
        X, Y, Z = X << 1, Y << 1, Z << 1
    return max(0, min(65536, r))

def noise_p5(seed, octaves, falloff, x, y, z):
    """p5.js noise() with floating point and its full-precision table (the closeness check)."""
    tab = [v / 4294967296 for v in noise_table(seed)]
    sc = lambda i: 0.5 * (1 - math.cos(i * math.pi))
    x, y, z = abs(x), abs(y), abs(z)
    xi, yi, zi = int(x), int(y), int(z)
    xf, yf, zf = x - xi, y - yi, z - zi
    r, ampl = 0.0, 0.5
    for _ in range(octaves):
        of = xi + (yi << 4) + (zi << 8)
        rxf, ryf = sc(xf), sc(yf)
        n1 = tab[of & 4095]; n1 += rxf * (tab[(of + 1) & 4095] - n1)
        n2 = tab[(of + 16) & 4095]; n2 += rxf * (tab[(of + 17) & 4095] - n2)
        n1 += ryf * (n2 - n1)
        of += 256
        n2 = tab[of & 4095]; n2 += rxf * (tab[(of + 1) & 4095] - n2)
        n3 = tab[(of + 16) & 4095]; n3 += rxf * (tab[(of + 17) & 4095] - n3)
        n2 += ryf * (n3 - n2)
        n1 += sc(zf) * (n2 - n1)
        r += n1 * ampl
        ampl *= falloff
        xi <<= 1; xf *= 2; yi <<= 1; yf *= 2; zi <<= 1; zf *= 2
        if xf >= 1: xi += 1; xf -= 1
        if yf >= 1: yi += 1; yf -= 1
        if zf >= 1: zi += 1; zf -= 1
    return min(r, 1.0)

def gen_noise():
    out, worst = [], 0.0
    for seed in (0, 1, 42, 123456, -1):
        for octaves, falloff in ((4, 0.5), (1, 0.5), (8, 0.625), (2, 0.25), (6, 0.75)):
            for _ in range(16):
                dim = R.choice((1, 2, 3))
                x, y, z = (R.randrange(0, 64 * 32) / 32 for _ in range(3))
                if dim < 3: z = 0.0
                if dim < 2: y = 0.0
                if R.random() < 0.15: x = -x
                q = noise_q(seed, octaves, int(falloff * 65536), x, y, z)
                worst = max(worst, abs(q / 65536 - noise_p5(seed, octaves, falloff, x, y, z)))
                out.append([seed, octaves, falloff, x, y, z, dim, q])
    assert worst < 2e-3, worst
    print("noise: worst difference from floating p5.js %.2e" % worst, file=sys.stderr)
    return out

def parse_rule(s):
    parts = {p[0]: {int(c) for c in p[1:]} for p in s.upper().split("/")}
    return parts["B"], parts["S"]

def life_step(cells, w, h, rule, wrap):
    birth, surv = parse_rule(rule)
    out = []
    for y in range(h):
        for x in range(w):
            n = 0
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    if dx == 0 and dy == 0: continue
                    xx, yy = x + dx, y + dy
                    if wrap: n += cells[(yy % h) * w + xx % w]
                    elif 0 <= xx < w and 0 <= yy < h: n += cells[yy * w + xx]
            out.append(1 if (n in (surv if cells[y * w + x] else birth)) else 0)
    return out

def gen_life():
    out = []
    for rule in ("B3/S23", "B36/S23", "B2/S", "b3/s0123", "S23/B3"):
        for wrap in (0, 1):
            for _ in range(24):
                w, h = R.randrange(1, 11), R.randrange(1, 9)
                cells = [1 if R.random() < R.choice((0.2, 0.4, 0.6)) else 0 for _ in range(w * h)]
                out.append([rule, wrap, w, h, cells, life_step(cells, w, h, rule, wrap)])
    return out

KING4 = [(0, -1), (1, 0), (0, 1), (-1, 0)]
KING8 = KING4 + [(1, -1), (1, 1), (-1, 1), (-1, -1)]

def flood(cells, w, h, x, y, v, diag):
    out = list(cells)
    t = cells[y * w + x]
    if t == v: return out, 0
    seen, stack = {(x, y)}, [(x, y)]
    while stack:
        cx, cy = stack.pop()
        out[cy * w + cx] = v
        for dx, dy in (KING8 if diag else KING4):
            nx, ny = cx + dx, cy + dy
            if 0 <= nx < w and 0 <= ny < h and (nx, ny) not in seen and cells[ny * w + nx] == t:
                seen.add((nx, ny)); stack.append((nx, ny))
    return out, len(seen)

def gen_flood():
    out = []
    for _ in range(160):
        w, h = R.randrange(1, 12), R.randrange(1, 9)
        k = R.choice((2, 3))
        cells = [R.randrange(k) if R.random() < 0.8 else 0 for _ in range(w * h)]
        x, y, v, diag = R.randrange(w), R.randrange(h), R.randrange(4), R.randrange(2)
        res, n = flood(cells, w, h, x, y, v, diag)
        out.append([w, h, cells, x, y, v, diag, res, n])
    return out

def dijkstra(wall, cost, w, h, sx, sy, diag):
    INF = 10 ** 9
    d = [INF] * (w * h)
    if wall[sy * w + sx]: return d
    d[sy * w + sx] = 0
    heap = [(0, sx, sy)]
    free = lambda x, y: 0 <= x < w and 0 <= y < h and not wall[y * w + x]
    while heap:
        g, x, y = heapq.heappop(heap)
        if g > d[y * w + x]: continue
        for i, (dx, dy) in enumerate(KING8 if diag else KING4):
            nx, ny = x + dx, y + dy
            if not free(nx, ny): continue
            if i >= 4 and not (free(x + dx, y) and free(x, y + dy)): continue
            ng = g + (max(1, cost[ny * w + nx]) if cost else 1)
            if ng < d[ny * w + nx]:
                d[ny * w + nx] = ng
                heapq.heappush(heap, (ng, nx, ny))
    return d

def gen_paths():
    out = []
    for _ in range(220):
        w, h = R.randrange(1, 14), R.randrange(1, 10)
        dens = R.choice((0.1, 0.25, 0.4))
        wall = [1 if R.random() < dens else 0 for _ in range(w * h)]
        cost = [R.randrange(1, 10) for _ in range(w * h)] if R.random() < 0.4 else None
        diag = R.randrange(2)
        free = [i for i in range(w * h) if not wall[i]]
        if not free: wall[0] = 0; free = [0]
        s, g = R.choice(free), R.choice(free)
        sx, sy, gx, gy = s % w, s // w, g % w, g // w
        d = dijkstra(wall, cost, w, h, sx, sy, diag)
        out.append([w, h, wall, cost, diag, sx, sy, gx, gy, [(-1 if v == 10 ** 9 else v) for v in d]])
    return out

def boxes_overlap(a, b): return a[2] > 0 and a[3] > 0 and b[2] > 0 and b[3] > 0 and a[0] < b[0] + b[2] and b[0] < a[0] + a[2] and a[1] < b[1] + b[3] and b[1] < a[1] + a[3]

def gen_overlaps():
    out = []
    for _ in range(120):
        na, nb = R.randrange(0, 30), R.choice((0, 0, R.randrange(0, 30)))
        rect = lambda: [R.randrange(0, 60), R.randrange(0, 40), R.randrange(0, 14), R.randrange(0, 14)]
        A, B = [rect() for _ in range(na)], [rect() for _ in range(nb)]
        if nb:
            pairs = [[i + 1, j + 1] for i, a in enumerate(A) for j, b in enumerate(B) if boxes_overlap(a, b)]
        else:
            pairs = [[i + 1, j + 1] for i in range(na) for j in range(i + 1, na) if boxes_overlap(A[i], A[j])]
        out.append([A, B if nb else None, pairs])
    return out

def varint(v):
    out = b""
    while v >= 0x80: out += bytes([v & 0x7F | 0x80]); v >>= 7
    return out + bytes([v])

def ser(v, ids):
    if v is None: return b"\0"
    if v is False: return b"\1"
    if v is True: return b"\2"
    if isinstance(v, int): return b"\3" + varint(((v << 1) ^ (v >> 31)) & 0xFFFFFFFF)
    if isinstance(v, float): return b"\4" + struct.pack("<f", v)
    if isinstance(v, str): v = v.encode()
    if isinstance(v, bytes): return b"\5" + varint(len(v)) + v
    if isinstance(v, list): return b"\6" + varint(len(v)) + b"".join(ser(x, ids) for x in v) + varint(0)
    if isinstance(v, dict): return b"\6" + varint(0) + varint(len(v)) + b"".join(ser(k, ids) + ser(x, ids) for k, x in v.items())

def gen_ser():
    cases = [None, True, False, 0, 1, -1, 63, 64, -65, 2147483647, -2147483647, 0.5, -1.25, "", "hello", "a\0b", [], [1, 2, 3], ["x", [4.5, True]], {"a": 1}]
    return [[c, b"\1" + ser(c, None)] for c in cases]

def main():
    out = Path(sys.argv[1])
    data = {"noise": gen_noise(), "life": gen_life(), "flood": gen_flood(), "paths": gen_paths(), "rays": gen_rays(R, f32), "fov": gen_fov(R),
            "overlaps": gen_overlaps(), "ser": gen_ser()}
    lines = ["V = {"] + ["%s=%s," % (k, lua(v)) for k, v in data.items()] + ["}"]
    out.write_text("\n".join(lines) + "\n")

if __name__ == "__main__":
    main()
