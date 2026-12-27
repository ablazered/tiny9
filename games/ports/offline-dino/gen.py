"""Make art.lua (full size) and art_small.lua (128x64) from orig/100-offline-sprite.png. Needs Pillow.
Pixels: '#' ink, 'o' opaque paper (white border), '.' clear."""
from PIL import Image
import os, sys
os.chdir(os.path.dirname(os.path.abspath(__file__)))
im = Image.open('orig/100-offline-sprite.png').convert('RGBA')
def px(x, y):
    r, g, b, a = im.getpixel((x, y))
    return '.' if a < 128 else 'o' if r > 240 else '#'
def cut(x, y, w, h): return [''.join(px(x + i, y + j) for i in range(w)) for j in range(h)]
T, Y = 848, 2
L = [('stand', T, 44, 47), ('blink', T + 44, 44, 47), ('run1', T + 88, 44, 47), ('run2', T + 132, 44, 47), ('crash', T + 220, 44, 47),
     ('duck1', T + 264, 59, 47), ('duck2', T + 323, 59, 47), ('p1', 134, 46, 40), ('p2', 180, 46, 40),
     ('s1', 228, 17, 35), ('s2', 245, 34, 35), ('s3', 279, 51, 35), ('l1', 332, 25, 50), ('l2', 357, 50, 50), ('l3', 407, 75, 50),
     ('cloud', 86, 46, 14), ('m1', 484, 20, 40), ('m2', 504, 20, 40), ('m3', 524, 20, 40), ('m4', 544, 40, 40)]
full = {n: cut(x, Y, w, h) for n, x, w, h in L}
order = [n for n, *_ in L]
half = {}
def shrink(g, gx, gy):               # The dinosaur and bird art is drawn on a 2x2 grid.
    h, w = len(g), len(g[0]); out = []
    at = lambda x, y: g[y][x] if 0 <= y < h and 0 <= x < w else '.'
    for y in range(-gy, h, 2):
        r = ''
        for x in range(-gx, w, 2):
            c = [at(x + i, y + j) for j in (0, 1) for i in (0, 1)]
            r += '#' if c.count('#') >= 2 else 'o' if 'o' in c or '#' in c else '.'
        out.append(r)
    return out
for n in order: half[n] = shrink(full[n], 0, 0 if n[0] in 'pmc' and n != 'crash' else 1)
for i in range(12): full['d%d' % i] = cut(655 + 10 * i, Y, 10, 13)
full['over'] = cut(655, 15, 191, 11); full['icon'] = cut(2 + 252, 68, 36, 32)
full['t1'] = cut(645, 2, 9, 9); full['t2'] = cut(645, 11, 9, 9)
extra = ['t1', 't2'] + ['d%d' % i for i in range(12)] + ['over', 'icon']
def hollow(g):
    at = lambda x, y: g[y][x] if 0 <= y < len(g) and 0 <= x < len(g[0]) else '.'
    return [''.join('o' if c == '#' and all(at(x + i, y + j) == '#' for i in (-1, 0, 1) for j in (-1, 0, 1)) else c for x, c in enumerate(r)) for y, r in enumerate(g)]
for n in order[:7]: full['o' + n] = hollow(full[n]); extra.append('o' + n)
def lua(d, names): return '"' + '\\n'.join(r.rstrip('.') or '.' for n in names for r in d[n]) + '"'
runs = []
for y in range(12):
    r = ''.join(px(2 + x, 54 + y) for x in range(1200)); x = 0
    while x < 1200:
        if r[x] == '#':
            e = x
            while e < 1200 and r[e] == '#': e += 1
            runs.append((x, y, e - x)); x = e
        x += 1
runs.sort()
def ground(rs):
    out, last = [], 0
    for x, y, n in rs: out += [x - last, y, n]; last = x
    return '"' + ','.join(map(str, out)) + '"'
halfruns = sorted({(x // 2, y // 2, max(1, n // 2)) for x, y, n in runs})
open('art.lua', 'w').write('A=%s\nG,U=%s,1\n' % (lua(full, order + extra), ground(runs)))
open('art_small.lua', 'w').write('A=%s\nG,U=%s,2\n' % (lua(half, order[:16]), ground(halfruns)))
s = half['stand']; ic = Image.new('L', (16, 16), 255)
for y in range(16):
    for x in range(16):
        if s[y][x + 6] == '#': ic.putpixel((x, y), 0)
ic.save('icon.png')
import zlib
for l in [*open('art.lua'), *open('art_small.lua')]: print(l[:3], len(l), len(zlib.compress(l.encode(), 9)))
print(len(runs), runs[:8], [len(full[n]) for n in order + extra], [len(half[n]) for n in order])
if 'show' in sys.argv:
    for n in order: print(n); print('\n'.join(half[n]))
    for r in runs:
        if r[1] < 7: print(r)
