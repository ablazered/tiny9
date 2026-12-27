#!/usr/bin/env python3
"""Measures how far the picture of the music player lags behind the sound. The exit status is 1 when the worst lag is a frame or more.
Usage: music_sync.py RUNNER MUSIC.WASM WORKDIR"""
import os, struct, subprocess, sys, wave

FPS, RATE, THRESH = 30, 22050, 1500
ROW_SAMPLES = 6 * (RATE * 5 // (125 * 2))       # speed 6 at 125 bpm: 6 ticks of 441 samples


def make_mod(path):
    hit = bytes((100 if (i // 10) % 2 == 0 else 156) for i in range(600))
    out = bytearray(b"sync test".ljust(20, b"\0"))
    for i in range(31):
        out += (b"hit".ljust(22, b"\0") + struct.pack(">HBBHH", len(hit) // 2, 0, 64, 0, 1)) if i == 0 else bytes(22) + struct.pack(">HBBHH", 0, 0, 0, 0, 1)
    out += bytes([1, 127]) + bytes(128) + b"M.K."
    pat = bytearray(64 * 16)
    def cell(row, ch, period=0, ins=0, fx=0, param=0):
        o = row * 16 + ch * 4
        pat[o:o + 4] = bytes([ins & 0xF0 | period >> 8, period & 0xFF, (ins & 15) << 4 | fx, param])
    cell(0, 1, fx=0xF, param=6)
    cell(0, 2, fx=0xF, param=125)
    for r in (0, 16, 32, 48):
        cell(r, 0, period=428, ins=1)
    out += pat + hit
    open(path, "wb").write(out)


def frames(path):
    d = open(path, "rb").read()
    out, i = [], 0
    while i < len(d):
        j = d.index(b"\n", d.index(b"\n", i) + 1)
        w, h = map(int, d[i + 3:j].split())
        n = (w + 7) // 8 * h
        out.append((w, h, d[j + 1:j + 1 + n]))
        i = j + 1 + n
    return out


def row_changes(fr, y0, y1):
    w, h, _ = fr[0]
    s = (w + 7) // 8
    band = [f[2][y0 * s:y1 * s] for f in fr]
    return [k for k in range(1, len(fr)) if band[k] != band[k - 1]]


def onsets(wav, times):
    w = wave.open(wav)
    d = struct.unpack("<%dh" % w.getnframes(), w.readframes(w.getnframes()))
    out = []
    for t in times:
        a = max(0, int(t * RATE) - RATE // 20)
        k = next((i for i in range(a, min(len(d), a + RATE // 4)) if abs(d[i]) > THRESH), None)
        out.append(None if k is None else k / RATE)
    return out


def measure(runner, wasm, cart, work, extra=()):
    pbm, wav = os.path.join(work, "sync.pbm"), os.path.join(work, "sync.wav")
    r = subprocess.run([runner, wasm, cart, "--frames", "240", "--pbm", pbm, "--wav", wav, *extra], capture_output=True, text=True)
    if r.returncode: sys.exit(r.stdout + r.stderr)
    fr = frames(pbm)
    ch = row_changes(fr, 19, 29)
    res = []
    for n, row in enumerate((16, 32, 48), 1):
        want = row * ROW_SAMPLES / RATE
        on = onsets(wav, [want])[0]
        f = ch[row - 1] if row - 1 < len(ch) else None   # The header band change number `row` marks the start of row `row`, because frame 0 shows row 0.
        res.append((row, want, on, f))
    return res


if __name__ == "__main__":
    runner, wasm, work = sys.argv[1:4]
    os.makedirs(work, exist_ok=True)
    cart = os.path.join(work, "sync.mod")
    make_mod(cart)
    res = measure(runner, wasm, cart, work, ["--file", "0"])
    lags = []
    for row, want, on, f in res:
        lag = f / FPS - on
        lags.append(lag)
        print("row %2d: heard at %.1f ms, shown at frame %d = %.1f ms, picture late by %+.1f ms" % (row, on * 1000, f, f / FPS * 1000, lag * 1000))
    worst = max(abs(x) for x in lags)
    print("worst |lag| %.1f ms (frame %.1f ms)" % (worst * 1000, 1000 / FPS))
    sys.exit(0 if worst < 1 / FPS else 1)
