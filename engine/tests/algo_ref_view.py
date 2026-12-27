"""Field-of-view reference is Albert Ford's symmetric shadowcasting from his article."""
import math
from fractions import Fraction

def raycast(solid, w, h, x, y, dx, dy, maxd):
    x, y, dx, dy = Fraction(x), Fraction(y), Fraction(dx), Fraction(dy)
    cx, cy = math.floor(x), math.floor(y)
    if solid[cy * w + cx]: return (0.0, cx, cy, 0, 0.0)
    L = math.sqrt(float(dx * dx + dy * dy))
    t = Fraction(0)
    while True:
        tx = (cx + (1 if dx > 0 else 0) - x) / dx if dx != 0 else None
        ty = (cy + (1 if dy > 0 else 0) - y) / dy if dy != 0 else None
        if tx is not None and ty is not None and abs(float(tx - ty)) < 1e-4: return "tie"   # the float32 walk may choose the other side
        if ty is None or (tx is not None and tx < ty): t, side, cx = tx, 0, cx + (1 if dx > 0 else -1)
        else: t, side, cy = ty, 1, cy + (1 if dy > 0 else -1)
        if float(t) * L > maxd or not (0 <= cx < w and 0 <= cy < h): return None
        if solid[cy * w + cx]:
            at = float((y + t * dy) if side == 0 else (x + t * dx))
            return (float(t) * L, cx, cy, side, at - math.floor(at))

def gen_rays(R, f32):
    out = []
    while len(out) < 400:
        w, h = R.randrange(2, 13), R.randrange(2, 11)
        solid = [1 if R.random() < R.choice((0.1, 0.25)) else 0 for _ in range(w * h)]
        x, y = R.randrange(1, w * 16) / 16 - 1 / 32, R.randrange(1, h * 16) / 16 - 1 / 32
        x, y = max(0.01, min(w - 0.01, x)), max(0.01, min(h - 0.01, y))
        x, y = f32(x), f32(y)
        dx, dy = R.randrange(-7, 8), R.randrange(-7, 8)
        if dx == 0 and dy == 0: continue
        maxd = R.choice((1e30, 1e30, R.randrange(1, 20)))
        r = raycast(solid, w, h, x, y, dx, dy, maxd)
        if r == "tie": continue
        if r and 0.002 < r[4] < 0.998 or r is None or r[0] == 0: out.append([w, h, solid, x, y, dx, dy, maxd, list(r) if r else None])
    return out

# FOV is Albert Ford's symmetric shadowcasting (the reference implementation of his article).
def fov(opaque, w, h, ox, oy, radius):
    seen = set()
    def blocked(x, y): return not (0 <= x < w and 0 <= y < h) or opaque[y * w + x]
    def mark(x, y):
        if 0 <= x < w and 0 <= y < h and (x - ox) ** 2 + (y - oy) ** 2 <= radius * radius: seen.add((x, y))
    if not (0 <= ox < w and 0 <= oy < h): return []
    mark(ox, oy)
    tf = [lambda row, col: (ox + col, oy - row), lambda row, col: (ox + row, oy + col), lambda row, col: (ox + col, oy + row), lambda row, col: (ox - row, oy + col)]
    for q in tf:
        wall = lambda t: t is not None and blocked(*q(*t))
        floor = lambda t: t is not None and not blocked(*q(*t))
        def scan(depth, start, end):
            if depth > radius: return
            lo = math.floor(depth * start + Fraction(1, 2))
            hi = math.ceil(depth * end - Fraction(1, 2))
            prev = None
            for col in range(lo, hi + 1):
                tile = (depth, col)
                if wall(tile) or (col >= depth * start and col <= depth * end): mark(*q(*tile))
                if wall(prev) and floor(tile): start = Fraction(2 * col - 1, 2 * depth)
                if floor(prev) and wall(tile): scan(depth + 1, start, Fraction(2 * col - 1, 2 * depth))
                prev = tile
            if floor(prev): scan(depth + 1, start, end)
        scan(1, Fraction(-1), Fraction(1))
    return sorted(y * w + x for x, y in seen)

def gen_fov(R):
    out = []
    for _ in range(260):
        w, h = R.randrange(1, 16), R.randrange(1, 12)
        opaque = [1 if R.random() < R.choice((0.1, 0.2, 0.35)) else 0 for _ in range(w * h)]
        ox, oy = R.randrange(w), R.randrange(h)
        radius = R.randrange(0, 12)
        out.append([w, h, opaque, ox, oy, radius, fov(opaque, w, h, ox, oy, radius)])
    return out

