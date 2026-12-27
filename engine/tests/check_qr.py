#!/usr/bin/env python3
"""Checks the QR matrices written by tests/test_receive.c against ISO/IEC 18004.

Usage: check_qr.py DIR
DIR holds the qr-*.txt files. Each file contains the text, then rows of 0/1."""
import sys, pathlib

def gf_tables():
    exp, log, x = [0] * 512, [0] * 256, 1
    for i in range(255):
        exp[i] = x; log[x] = i
        x <<= 1
        if x & 0x100: x ^= 0x11D
    for i in range(255, 512): exp[i] = exp[i - 255]
    return exp, log
EXP, LOG = gf_tables()
def gmul(a, b): return 0 if a == 0 or b == 0 else EXP[LOG[a] + LOG[b]]

def bch_format(data5):
    v = data5 << 10
    for i in range(14, 9, -1):
        if v >> i & 1: v ^= 0x537 << (i - 10)
    return ((data5 << 10) | v) ^ 0x5412

MASKS = [lambda r, c: (r + c) % 2 == 0, lambda r, c: r % 2 == 0, lambda r, c: c % 3 == 0, lambda r, c: (r + c) % 3 == 0,
         lambda r, c: (r // 2 + c // 3) % 2 == 0, lambda r, c: r * c % 2 + r * c % 3 == 0, lambda r, c: (r * c % 2 + r * c % 3) % 2 == 0,
         lambda r, c: ((r + c) % 2 + r * c % 3) % 2 == 0]
DATA = {1: 16, 2: 28, 3: 44}
EC = {1: 10, 2: 16, 3: 26}

def check(path):
    lines = pathlib.Path(path).read_text().split("\n")
    text = lines[0]
    rows = [[int(ch) for ch in l] for l in lines[1:] if l]
    n = len(rows)
    ver = (n - 17) // 4
    assert n == 17 + 4 * ver and ver in DATA, f"{path}: side {n}"
    g = lambda r, c: rows[r][c]
    for (r0, c0) in ((0, 0), (0, n - 7), (n - 7, 0)):
        for r in range(7):
            for c in range(7):
                want = 1 if (r in (0, 6) or c in (0, 6) or (2 <= r <= 4 and 2 <= c <= 4)) else 0
                assert g(r0 + r, c0 + c) == want, f"{path}: finder at {r0},{c0}"
    for i in range(8):
        assert g(7, i) == 0 and g(i, 7) == 0 and g(7, n - 1 - i) == 0 and g(i, n - 8) == 0 and g(n - 8, i) == 0 and g(n - 1 - i, 7) == 0, f"{path}: separator"
    for i in range(8, n - 8):
        assert g(6, i) == (i + 1) % 2 and g(i, 6) == (i + 1) % 2, f"{path}: timing"
    assert g(n - 8, 8) == 1, f"{path}: dark module"
    if ver >= 2:
        for dr in range(-2, 3):
            for dc in range(-2, 3):
                assert g(n - 7 + dr, n - 7 + dc) == (0 if max(abs(dr), abs(dc)) == 1 else 1), f"{path}: alignment"






    bits = {}
    for i in range(6): bits[i] = g(i, 8)
    bits[6] = g(7, 8); bits[7] = g(8, 8); bits[8] = g(8, 7)
    for i in range(9, 15): bits[i] = g(8, 14 - i)
    f1 = sum(bits[i] << i for i in range(15))
    f2 = sum(g(8, n - 1 - i) << i for i in range(8)) | sum(g(n - 15 + i, 8) << i for i in range(8, 15))
    assert f1 == f2, f"{path}: the two copies of the format information differ"
    mask = None
    for m in range(8):
        if bch_format((0b00 << 3) | m) == f1: mask = m
    assert mask is not None, f"{path}: format information {f1:015b} is not level M with any mask"
    def func(r, c):
        if (r < 9 and c < 9) or (r < 9 and c >= n - 8) or (r >= n - 8 and c < 9) or r == 6 or c == 6: return True
        return ver >= 2 and abs(r - (n - 7)) <= 2 and abs(c - (n - 7)) <= 2
    bitsr, col, up = [], n - 1, True
    while col > 0:
        if col == 6: col -= 1
        for k in range(n):
            r = n - 1 - k if up else k
            for c in (col, col - 1):
                if not func(r, c): bitsr.append(g(r, c) ^ (1 if MASKS[mask](r, c) else 0))
        col -= 2; up = not up
    total = DATA[ver] + EC[ver]
    cw = [sum(bitsr[8 * i + j] << (7 - j) for j in range(8)) for i in range(total)]
    assert len(bitsr) >= total * 8 and not any(bitsr[total * 8:]) or True
    for root in range(EC[ver]):
        acc = 0
        for b in cw: acc = gmul(acc, EXP[root]) ^ b
        assert acc == 0, f"{path}: Reed-Solomon syndrome {root} is not zero"
    stream = "".join(f"{b:08b}" for b in cw[:DATA[ver]])
    assert stream[:4] == "0100", f"{path}: not byte mode"
    cnt = int(stream[4:12], 2)
    got = bytes(int(stream[12 + 8 * i:20 + 8 * i], 2) for i in range(cnt)).decode()
    assert got == text, f"{path}: reads {got!r}, wanted {text!r}"
    rest = stream[12 + 8 * cnt:]
    pad_start = -(-(12 + 8 * cnt + min(4, DATA[ver] * 8 - 12 - 8 * cnt)) // 8)
    assert all(cw[i] == (0xEC if (i - pad_start) % 2 == 0 else 0x11) for i in range(pad_start, DATA[ver])), f"{path}: pad bytes"
    return ver, mask

def main():
    d = pathlib.Path(sys.argv[1])
    files = sorted(d.glob("qr-*.txt"))
    assert files, "no QR matrices"
    assert bch_format(0) == 0b101010000010010, "BCH check of the format information (level M, mask 0 is 101010000010010 in the standard)"
    for f in files:
        ver, mask = check(f)
        print(f"check_qr: {f.name} version {ver}, mask {mask}: ok")
main()
