#!/usr/bin/env python3
"""The 1-bit tiles of the game, as sheets of 20 x 9 tiles. Shapes use 20 x 20 tile coordinates.

Usage: tiles.py OUT_DIR"""
import math, os, sys
from PIL import Image, ImageDraw

CLEAR, PAPER, INK = 0, 1, 2


class Tile:
    def __init__(self, size, margin=0):
        self.s, self.k, self.m = size, size / 20, margin
        self.im = Image.new("L", (size + 2 * margin, size + 2 * margin), CLEAR)
        self.d = ImageDraw.Draw(self.im)
        self.small = size < 18

    def p(self, v):
        return round((v + .5) * self.k - .5) + self.m

    def pts(self, xy):
        return [(self.p(x), self.p(y)) for x, y in zip(xy[::2], xy[1::2])]

    def dot(self, *xy, c=INK):
        for q in self.pts(xy):
            self.d.point(q, c)

    def line(self, *xy, c=INK, w=1):
        self.d.line(self.pts(xy), c, w)

    def dither(self, paint):
        m = Image.new("L", self.im.size, 0)
        paint(ImageDraw.Draw(m), 1)
        for y in range(self.s):
            for x in range(self.s):
                if m.getpixel((x, y)):
                    self.im.putpixel((x, y), INK if (x + y) % 2 == 0 else PAPER)

    def poly(self, *xy, fill=PAPER, line=INK):
        q = self.pts(xy)
        if fill == "half":
            self.dither(lambda d, v: d.polygon(q, v))
        elif fill is not None:
            self.d.polygon(q, fill)
        if line is not None:
            self.d.line(q + q[:1], line)

    def box(self, x0, y0, x1, y1, fill=PAPER, line=INK):
        self.poly(x0, y0, x1, y0, x1, y1, x0, y1, fill=fill, line=line)

    def oval(self, x0, y0, x1, y1, fill=PAPER, line=INK):
        b = [self.p(x0), self.p(y0), self.p(x1), self.p(y1)]
        if fill == "half":
            self.dither(lambda d, v: d.ellipse(b, v))
            self.d.ellipse(b, None, line)
        else:
            self.d.ellipse(b, fill, line)

    def round_off(self, x0, y0, x1, y1):
        """Clears the two lower corners of a wheel: Pillow draws an ellipse of 5 x 5 as a square."""
        for x in (x0, x1):
            self.d.point((self.p(x), self.p(y1)), CLEAR)

    def disc(self, x, y, r, fill=PAPER, line=INK):
        self.oval(x - r, y - r, x + r, y + r, fill, line)


def crystal(t, f):
    x, y = (3, 7, 12, 16), (6, 7.5, 7.5, 6)
    dark = ((2,), (1,), (0,))[f]
    for i in (0, 2, 1):
        l, r = x[i], x[i + 1]
        a, b = y[i], y[i + 1]
        t.poly(l, a, r, b, r, 19 - b, l, 19 - a, fill=INK if i in dark else PAPER)
        t.poly(9.5, .5, r, b, l, a, fill=INK if (i + 1) % 3 in dark and not t.small else PAPER)
        t.poly(9.5, 18.5, r, 19 - b, l, 19 - a, fill=INK if i in dark else PAPER)


def crown(t, f):
    t.poly(2, 16, 2, 6, 6, 10, 9.5, 4, 13, 10, 17, 6, 17, 16)
    t.box(2, 15, 17, 17, fill=INK)
    for x, y in ((2, 4), (9.5, 2.5), (17, 4)):
        t.disc(x, y, 1, fill=INK)
    for i, x in enumerate((5, 9.5, 14)):
        t.disc(x, 12.5, 1, fill=INK if i == f or t.small else PAPER)


def tree(t, f):
    t.poly(8, 12, 8, 18, 11, 18, 11, 12, fill=INK)
    t.line(6, 18, 13, 18)
    t.disc(9.5, 7, 6.5)
    t.dither(lambda d, v: d.pieslice([t.p(3), t.p(.5), t.p(16), t.p(13.5)], -50, 100, v))
    t.d.ellipse([t.p(3), t.p(.5), t.p(16), t.p(13.5)], None, INK)
    if not t.small:
        for x, y in (((6, 5), (9, 3), (7, 9)), ((7, 4), (10, 6), (6, 8)), ((6, 6), (8, 3), (9, 9)))[f]:
            t.line(x, y, x + 1, y)


def apple(t, f):
    t.disc(7.5, 12, 5.5, fill=INK), t.disc(11.5, 12, 5.5, fill=INK)
    t.dot(9, 6, 10, 6, c=CLEAR)
    t.line(9.5, 6, (10, 9.5, 9)[f], 2)
    t.poly(10, 5, (15, 16, 14)[f], 2, 14, 5, fill=PAPER)
    t.line(5, 10, 5, 12, c=PAPER), t.line(6, 9, 7, 8, c=PAPER)


def cow(t, f):
    y = (0, 0, 1)[f]
    t.line(3, 8, 1, 10, (1, 1, 2)[f], 14)
    t.poly(3, 7, 13, 7, 13, 13, 3, 13)
    for x in (3, 11):
        t.poly(x, 12, x + 2, 12, x + 2, 18, x, 18)
    t.poly(5, 7, 9, 7, 9, 10, 6, 10, fill=INK), t.poly(10, 11, 13, 11, 13, 13, 10, 13, fill=INK)
    t.poly(11, 3 + y, 16, 3 + y, 18, 6 + y, 18, 8 + y, 14, 8 + y, 11, 8 + y)
    t.line(11, 1 + y, 12, 3 + y), t.line(16, 1 + y, 15, 3 + y)
    t.poly(11, 3 + y, 13, 3 + y, 13, 6 + y, 11, 6 + y, fill=INK)
    t.dot(15, 5 + y), t.line(17, 7 + y, 18, 7 + y)


def cherry(t, f):
    d = (0, .7, 1.4)[f]
    t.line(5 + d, 12, 7, 6, 11, 2), t.line(14 - d, 12, 13, 6, 11, 2)
    t.poly(11, 2, 14, 1, 18, 3, 14, 5, fill="half" if not t.small else INK)
    for x in (5 + d, 14 - d):
        t.disc(x, 14, 3.6, fill=INK)
        t.line(x - 1.5, 13, x - .5, 12, c=PAPER)


def pool(t, f):
    for x, h in ((13, 1), (15.5, 3), (11, 4)):
        t.line(x, h, x, 11)
        t.poly(x - .6, h + 1, x + .6, h + 1, x + .6, h + 4, x - .6, h + 4, fill=INK)
    t.oval(1, 9, 18, 18)
    for i, (x, y) in enumerate(((4, 12), (10, 13), (6, 15))):
        x += (f + i) % 3
        t.line(x, y, x + 1, y - 1, x + 2, y, x + 3, y - 1, x + 4, y)


def giraffe(t, f):
    y = (0, 1, 0)[f]
    t.poly(4, 10, 11, 10, 13, 12, 13, 14, 4, 14)
    t.poly(10, 12, 11, 2 + y, 13, 2 + y, 14, 12)
    for x in (4, 11):
        t.poly(x, 13, x + 2, 13, x + 2, 18, x, 18)
    t.line(4, 10, 2, 12, 2, 14)
    t.poly(11, 2 + y, 14, 2 + y, 17, 4 + y, 17, 5 + y, 11, 5 + y)
    t.line(11, y, 11, 2 + y), t.line(13, y, 13, 2 + y)
    t.dot(14, 3 + y)
    if not t.small:
        for x, q in ((6, 11), (9, 12), (12, 7), (12, 10), (6, 13)):
            t.box(x, q, x + 1, q + 1, fill=INK)


def icecream(t, f):
    t.poly(5, 9, 14, 9, 9.5, 18.5)
    if not t.small:
        t.line(7, 9, 11, 15), t.line(12, 9, 8, 15), t.line(9.5, 9, 12.5, 12), t.line(9.5, 9, 6.5, 12)
    t.disc(6.8, 7, 2.9), t.disc(12.2, 7, 2.9, fill=INK), t.disc(9.5, 3.6, 3.1, fill="half")
    t.line(5, 10, 14, 10)
    if f:
        t.line(13, 11, 13, 10 + f * 2)


def cake(t, f):
    t.box(2, 12, 17, 18), t.box(5, 7, 14, 12)
    q = [2, 12, 2, 14, 4, 15, 6, 14, 8, 15, 10, 14, 12, 15, 14, 14, 16, 15, 17, 14, 17, 12]
    t.poly(*q, fill=INK)
    t.line(5, 8, 14, 8), t.line(5, 9, 14, 9)
    for i, x in enumerate((7, 9.5, 12)):
        t.line(x, 4, x, 7)
        t.dot(x + (0, .8, -.8)[(f + i) % 3] * (not t.small), 2), t.dot(x, 1 if (f + i) % 3 else 2)


def computer(t, f):
    t.box(4, 1, 15, 11), t.box(6, 3, 13, 9, fill=INK)
    for i, w in enumerate(((5, 3, 4), (2, 5, 3), (4, 2, 5))[f]):
        if not t.small or i < 2:
            t.line(7, 4 + i * 2, 7 + w, 4 + i * 2, c=PAPER)
    t.box(8, 11, 11, 12, fill=INK), t.box(2, 13, 17, 15)
    t.line(12, 14, 15, 14)
    t.poly(3, 16, 16, 16, 18, 18, 1, 18, fill="half")


def car(t, f):
    y = (0, .6, 0)[f]
    t.poly(5, 9 + y, 7, 5 + y, 13, 5 + y, 16, 9 + y)
    t.poly(1, 9 + y, 17, 9 + y, 18.5, 11 + y, 18.5, 14, 1, 14, fill=INK)
    t.line(10, 5 + y, 10, 9 + y)
    t.dot(17, 11, c=PAPER), t.line(2, 11, 3, 11, c=PAPER)
    for x in (5, 14):
        t.disc(x, 14.5, 2.5)
        t.dot(x, 14.5)


def balloon(t, f):
    r = (4.5, 5.5, 6.5)[f]
    t.line(9.5, 8 + r, 8.5, 12 + r / 2 - 1, 10.5, 16, 9.5, 18.5)
    t.oval(9.5 - r, 7.5 - r, 9.5 + r, 7.5 + r + .5, fill="half" if t.s > 12 else INK)
    t.oval(9.5 - r * .6, 7.5 - r * .7, 9.5, 7.5, fill=PAPER, line=PAPER)
    t.poly(8.5, 9.5 + r, 10.5, 9.5 + r, 9.5, 8 + r, fill=INK)


def clock(t, f):
    t.line(5, 15, 3, 18), t.line(14, 15, 16, 18)
    t.disc(4.5, 4, 2.6, fill=INK), t.disc(14.5, 4, 2.6, fill=INK)
    t.line(9.5, 1, 9.5, 4)
    t.disc(9.5, 10.5, 7)
    a = (-90, 30, 150)[f] * math.pi / 180
    t.line(9.5, 10.5, 9.5 + 4.6 * math.cos(a), 10.5 + 4.6 * math.sin(a), w=1 if t.small else 2)
    t.line(9.5, 10.5, 12, 10.5)
    if not t.small:
        t.dot(9.5, 5, 4, 10.5, 15, 10.5, 9.5, 16)


def elephant(t, f):
    t.poly(3, 5, 11, 4, 12, 13, 3, 13, 1, 9)
    for x in (3, 9):
        t.poly(x, 12, x + 3, 12, x + 3, 18, x, 18)
    t.line(1, 9, .5, 13)
    e = (0, 1, 0)[f]
    t.poly(11, 3, 15, 3, 18, 6, 18, 16 - e * 2, 16, 17 - e * 2, 16, 11, 11, 11)
    t.poly(9, 3, 13, 4, 13.5 - e, 9, 11, 11, 8, 8, fill="half" if t.s > 12 else INK)
    t.dot(15, 6), t.line(14, 11, 15, 13)


def glass(t, f):
    t.poly(2, 3, 17, 3, 9.5, 11), t.poly(4, 5, 15, 5, 9.5, 11, fill=INK)
    t.line(9.5, 11, 9.5, 17), t.line(5, 18, 14, 18), t.line(6, 17, 13, 17)
    t.line(12, 7, 16, 1)
    t.disc((7, 8, 9)[f], 6, 1.2, line=PAPER)


def money(t, f):
    t.box(1, 8, 15, 16), t.disc(8, 12, 2.6, fill=INK), t.dot(3, 10, 13, 10, 3, 14, 13, 14)
    for i, (x, y) in enumerate(((14, 4), (17, 8))):
        y += (0, -1, 0)[(f + i) % 3]
        t.disc(x - 2, y + 1, 2.8), t.line(x - 2, y, x - 2, y + 2)
    t.line(2, 17, 16, 17, 16, 10)


def airplane(t, f):
    y = (0, -1, 1)[f]
    t.poly(1, 3 + y, 4, 3 + y, 7, 8 + y, 16, 8 + y, 19, 10 + y, 16, 12 + y, 4, 12 + y, 2, 9 + y)
    t.poly(8, 10 + y, 12, 10 + y, 7, 17 + y, 5, 17 + y, fill=INK)
    t.poly(9, 8 + y, 12, 8 + y, 9, 4 + y, 7, 4 + y, fill=INK)
    t.poly(1, 3 + y, 4, 3 + y, 6, 7 + y, 3, 7 + y, fill=INK)
    t.line(16, 9 + y, 17, 9 + y), t.dot(13, 10 + y, 14.5, 10 + y)


def lemming(t, f):
    t.poly(7, 5, 12, 5, 12, 8, 7, 8)
    t.poly(5, 2, 12, 1, 14, 4, 11, 5, 7, 8, 5, 7, fill="half" if t.s > 12 else INK)
    t.dot(11, 6)
    t.poly(6, 9, 12, 9, 13, 14, 6, 14, fill=INK)
    a = (3, 0, -2)[f]
    t.line(9, 10, 9 + a, 13, c=PAPER)
    t.line(8, 14, 8 - (2, 0, -2)[f], 18, 9 - (2, 0, -2)[f], 18), t.line(11, 14, 11 + (2, 0, -2)[f], 18, 12 + (2, 0, -2)[f], 18)


THINGS = (crystal, crown, tree, apple, cow, cherry, pool, giraffe, icecream, cake, computer, car, balloon, clock, elephant, glass, money, airplane, lemming)


def l_crystal(t):
    t.poly(.5, 7.5, 5, 2.5, 14, 2.5, 18.5, 7.5, 14, 12.5, 5, 12.5)
    t.poly(5, 9, 14, 9, 14, 12.5, 5, 12.5, fill=INK), t.poly(14, 9, 18.5, 7.5, 14, 12.5, fill=INK)
    t.line(.5, 7.5, 5, 6, 14, 6, 18.5, 7.5), t.line(5, 2.5, 5, 12), t.line(14, 2.5, 14, 12), t.line(.5, 7.5, 5, 9)


def l_chest(t):
    t.oval(2, 2, 17, 11), t.box(2, 7, 17, 12, fill=INK)
    t.box(8, 6, 11, 9), t.line(4, 4, 4, 7), t.line(15, 4, 15, 7)


def l_logs(t):
    for x, y in ((4, 10.5), (9.5, 10.5), (15, 10.5), (6.7, 6), (12.3, 6), (9.5, 1.8)):
        t.disc(x, y, 2.6)
        if not t.small:
            t.dot(x, y)


def l_apples(t):
    for x, y in ((4, 6), (8, 4.5), (12, 5), (15, 6)):
        t.disc(x, y, 2.3, fill=INK)
        t.dot(x - 1, y - 1, c=PAPER)
    t.box(1, 7, 18, 12), t.line(1, 9.5, 18, 9.5), t.line(6, 7, 6, 12), t.line(13, 7, 13, 12)


def l_milk(t):
    for x in (2, 11):
        t.poly(x + 1, 5, x + 5, 5, x + 6, 7, x + 6, 12, x, 12, x, 7)
        t.box(x + 1, 3, x + 5, 4.5, fill=INK), t.line(x, 8, x + 6, 8), t.line(x + 3, 1.5, x + 3, 3)


def l_cherries(t):
    for x, y in ((4, 10), (9.5, 10), (15, 10), (7, 5.6), (12.3, 5.6)):
        t.disc(x, y, 2.4, fill=INK)
        t.line(x, y - 2, x + 2, y - 5), t.dot(x - 1, y - 1, c=PAPER)


def l_fish(t):
    t.box(1, 2, 18, 12)
    t.line(2, 4, 5, 3, 8, 4, 11, 3, 14, 4, 17, 3)
    t.oval(6, 5.5, 14, 10.5, fill=INK), t.poly(2.5, 5, 7, 8, 2.5, 11, fill=INK), t.dot(12, 7.5, c=PAPER)


def l_cage(t):
    t.box(4, 5, 17, 12)
    for x in (8, 12.5) if t.small else (6.5, 9, 11.5, 14):
        t.line(x, 5, x, 12)
    t.box(4, 3.5, 17, 5, fill=PAPER if t.small else INK)
    t.poly(13, 4, 14, 0, 17, 0, 19, 2, 16, 2, 16, 4)


def l_popsicle(t):
    t.poly(1, 3, 18, 3, 18, 13, 1, 13)
    t.poly(4, 5, 11, 5, 12.5, 6, 12.5, 9, 11, 10, 4, 10, fill=INK), t.line(12, 7.5, 16, 7.5, w=1 if t.small else 2)
    t.line(5, 6, 10, 6, c=PAPER)


def l_cake(t):
    t.poly(1, 6, 18, 2, 18, 12, 1, 12), t.poly(1, 6, 18, 2, 18, 5, 1, 8, fill=INK)
    t.line(1, 10, 18, 9)
    t.disc(15, 1.5, 1.3, fill=INK)


def l_computer(t):
    t.box(2, 4, 9, 12), t.line(4, 6, 7, 6), t.dot(7, 10)
    t.box(10, 2, 18, 9), t.box(11.5, 3.5, 16.5, 7.5, fill=INK), t.box(12, 10, 16, 12, fill=INK)


def l_car(t):
    t.poly(5, 5, 7, 1, 12, 1, 15, 5), t.poly(2, 5, 16, 5, 18, 7, 18, 9.5, 2, 9.5, fill=INK), t.line(9.5, 1, 9.5, 5)
    for x in (6, 14):
        t.disc(x, 10, 2)


def l_balloons(t):
    for x, y, fl in ((4, 4, INK), (15, 4, "half" if t.s > 12 else INK), (9.5, 3, PAPER)):
        t.line(x, y, 9.5, 12)
        t.disc(x, y, 3.2, fill=fl)


def l_clocks(t):
    for x in (5, 14):
        t.line(x - 3, 3, x - 2, 4), t.line(x + 3, 3, x + 2, 4), t.line(x, 1, x, 3)
        t.disc(x, 7.5, 4.4)
        t.line(x, 7.5, x, 4.5), t.line(x, 7.5, x + 2, 8.5)


def l_elephant(t):
    t.poly(3, 3, 11, 3, 12, 12, 1, 12, 1, 6), t.poly(11, 1, 15, 2, 18, 5, 18, 8, 16, 8, 14, 9, 11, 9)
    t.poly(9, 1, 12, 2, 12, 7, 10, 8, 8, 6, fill="half" if t.s > 12 else INK)
    t.dot(15, 4), t.line(1, 9, 18, 9), t.line(4, 9, 4, 12), t.line(8, 9, 8, 12), t.line(12, 9, 12, 12), t.line(16, 9, 16, 12)


def l_bottle(t):
    t.poly(1, 5, 10, 5, 13, 7, 18, 7, 18, 9.5, 13, 9.5, 10, 12, 1, 12, fill=INK)
    t.box(3, 7, 8, 10, line=PAPER)


def l_bags(t):
    for x in (5, 14):
        t.poly(x - 1.5, 4, x + 1.5, 4, x + 4, 8, x + 3.5, 12, x - 3.5, 12, x - 4, 8)
        t.poly(x - 2.5, 1.5, x + 2.5, 1.5, x + 1, 4, x - 1, 4, fill=INK)
        t.line(x, 6.5, x, 10.5), t.line(x - 1.5, 7, x + 1.5, 7), t.line(x - 1.5, 10, x + 1.5, 10)


def l_airplane(t):
    t.poly(1, 1, 4, 1, 6, 5, 15, 5, 19, 7.5, 16, 10, 4, 10, 2, 7)
    t.poly(1, 1, 4, 1, 5.5, 4.5, 3, 4.5, fill=INK), t.poly(7, 7.5, 13, 7.5, 9, 12, 5, 12, fill=INK), t.dot(15, 7, 13, 6.5)


def l_coach(t):
    t.box(1, 3, 18, 13), t.box(0, 1, 19, 1 if t.small else 3, fill=INK)
    for x in (3, 8, 13):
        t.box(x, 5, x + 3, 9, fill=PAPER if t.small else INK)


LOADS = (l_crystal, l_chest, l_logs, l_apples, l_milk, l_cherries, l_fish, l_cage, l_popsicle, l_cake, l_computer, l_car, l_balloons, l_clocks, l_elephant, l_bottle, l_bags, l_airplane, l_coach)


def flat_car(t, load):
    load(t)
    if not t.small:
        t.box(1, 13, 18, 14, fill=INK)
    t.line(-.4, 14, 19.4, 14)
    for x in (5, 14):
        t.disc(x, 16.4, 2.4, fill=INK if t.small else PAPER)
        t.round_off(x - 2.4, 14, x + 2.4, 18.8)
        t.dot(x, 16.4, c=PAPER if t.small else INK)


def margin(size):
    """Pixels around a cell that the locomotive may use, light rim included. The locomotive is higher than the cell."""
    return max(3, round(size * .2))


def loco(t, f):
    t.box(1, 1, 7, 14, fill=INK), t.box(-.5, -1, 8.5, .5, fill=INK)
    t.d.rectangle([t.p(3), t.p(3.5), t.p(5), t.p(7)], PAPER)
    t.box(7, 6, 17, 14, fill=INK), t.box(17, 7, 18.5, 13, fill=INK)
    t.box(13, 0, 15, 6, fill=INK), t.poly(11.5, -2.6, 16.5, -2.6, 15.5, .5, 12.5, .5, fill=INK)
    if not t.small:
        t.box(9.5, 4, 11, 6, fill=INK)
    t.line(0, 14, 19, 14), t.poly(17, 14, 19.5, 16.5, 19.5, 18, 16, 18, fill=INK)
    for x in (4.5, 12.5):
        t.disc(x, 15, 3.4, fill=INK)
        t.disc(x, 15, 1.9, fill=PAPER, line=PAPER)
        a = f * 2 * math.pi / 3
        t.dot(x + 1.2 * math.cos(a), 15 + 1.2 * math.sin(a)) if t.small else t.line(x, 15, x + 1.6 * math.cos(a), 15 + 1.6 * math.sin(a), w=2)
    ink = [(x, y) for y in range(t.im.height) for x in range(t.im.width) if t.im.getpixel((x, y)) == INK]
    for x, y in ink:
        for dx in range(-2, 3):
            for dy in range(-2, 3):
                if abs(dx) + abs(dy) > 3:
                    continue
                q = x + dx, y + dy
                if 0 <= q[0] < t.im.width and 0 <= q[1] < t.im.height and t.im.getpixel(q) == CLEAR:
                    t.im.putpixel(q, PAPER)


def gate(t, f):
    t.box(0, 0, 19, 19, line=None)
    w = (9, 7, 5.5, 4, 2.5, 1)[f]
    for a, b, inner in ((0, w, w), (19 - w, 19, 19 - w)):
        t.box(a, 0, b, 19, fill="half" if t.s > 12 else PAPER)
        t.line(inner, 0, inner, 19, w=1 if t.small else 2)
        if f < 4:
            t.line(a, 6, b, 6), t.line(a, 14, b, 14)
    if f == 0:
        t.line(9.5, 0, 9.5, 19, w=1 if t.small else 2)
        t.box(6, 8, 13, 12), t.dot(9.5, 10)
    for x in (0, 19):
        d = 1 if x == 0 else -1
        t.poly(x, 0, x + 5 * d, 0, x, 5, fill=INK)
    t.line(0, 0, 0, 19), t.line(19, 0, 19, 19)


def wall(t):
    t.d.rectangle([0, 0, t.s, t.s], INK)
    n, half = (3 if t.s < 14 else 4), t.s // 2
    for i in range(n):
        y0, y1 = i * t.s // n, (i + 1) * t.s // n - 1
        t.d.line([0, y1, t.s, y1], PAPER)
        x = half - 1 if i % 2 else half // 2 - 1
        for q in (x, x + half):
            t.d.line([q, y0, q, y1], PAPER)


def crash(t, f):
    """The last three of the frames 0 to 9 repeat until a key is pressed."""
    def star(r0, r1, n, fill, turn=0):
        q = []
        for i in range(n * 2):
            a, r = (i / n + turn) * math.pi, r1 if i % 2 == 0 else r0
            q += [9.5 + r * math.cos(a), 9.5 + r * math.sin(a)]
        t.poly(*q, fill=fill)
    if f == 0:
        star(2, 5, 7, INK)
    elif f == 1:
        star(4, 9, 8, PAPER), star(2, 5, 7, INK, .1)
    elif f == 2:
        star(6, 9.8, 9, INK), star(3, 6, 8, PAPER, .06)
    elif f == 3:
        for x, y, r in ((5, 6, 4), (14, 6, 4), (6, 14, 4), (14, 14, 4), (9.5, 9.5, 5)):
            t.disc(x, y, r)
    elif f < 7:
        r = 7 - f
        for x, y in ((5, 5), (14, 4), (9, 9), (4, 13), (15, 13)):
            t.disc(x, y - (f - 4) * 1.5, r + .8, fill="half" if (x + f) % 2 else PAPER)
    if f >= 4:
        t.poly(1, 13, 7, 11, 9, 14, 17, 12, 18, 17, 2, 18, fill=INK)
        t.disc(5, 17, 2), t.disc(14, 16.5, 2), t.line(9, 13, 12, 9)
    if f >= 7:
        for x, h in ((5, (6, 4, 8)[f - 7]), (10, (3, 7, 5)[f - 7]), (14, (7, 5, 3)[f - 7])):
            t.poly(x - 2, 12, x - 1, h + 3, x, h, x + 2, h + 5, x + 2, 12)
            t.line(x, h + 6, x, 12)



def turned(right, d):
    """d: 0 left, 1 up, 2 right, 3 down."""
    if d == 2:
        return right
    left = right.transpose(Image.FLIP_LEFT_RIGHT)
    return left.transpose({1: Image.ROTATE_270, 3: Image.ROTATE_90}[d]) if d else left


def engines(size):
    out = {}
    for f in range(3):
        t = Tile(size, margin(size))
        loco(t, f)
        for d in range(4):
            out[f * 4 + d, 0] = turned(t.im, d)
    return out


def make(size):
    out = {}
    for c, thing in enumerate(THINGS):
        for f in range(3):
            t = Tile(size)
            thing(t, f)
            out[c, f] = t.im
        t = Tile(size)
        flat_car(t, LOADS[c])
        for d in range(4):
            out[c, 3 + d] = turned(t.im, d)
    for f in range(6):
        t = Tile(size)
        gate(t, f)
        out[12 + f, 7] = t.im
    t = Tile(size)
    wall(t)
    out[18, 7] = t.im
    for f in range(10):
        t = Tile(size)
        crash(t, f)
        out[f, 8] = t.im
    return out


def pack(tiles, w, h, cols=20, rows=9):
    """Bytes of the sheet: the ink plane, then the mask plane."""
    planes = []
    for want in ((INK,), (PAPER, INK)):
        im = Image.new("1", (cols * w, rows * h), 0)
        for (c, r), t in tiles.items():
            im.paste(t.point(lambda v: 255 if v in want else 0).convert("1"), (c * w, r * h))
        planes.append(im.tobytes())
    return b"".join(planes)


def view(tiles, w, h, zoom, cols=20, rows=9):
    im = Image.new("L", (cols * w, rows * h), 255)
    for (c, r), t in tiles.items():
        im.paste(t.point(lambda v: (235, 255, 0)[min(v, 2)]), (c * w, r * h))
    return im.resize((im.width * zoom, im.height * zoom), 0)


if __name__ == "__main__":
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    for size in (12, 14, 20, 24, 32):
        tiles = make(size)
        open(os.path.join(out, "t%d" % size), "wb").write(pack(tiles, size, size))
        view(tiles, size, size, max(2, 80 // size)).save(os.path.join(out, "t%d.png" % size))
        e = size + 2 * margin(size)
        view(engines(size), e, e, max(2, 160 // size), 12, 1).save(os.path.join(out, "e%d.png" % size))
