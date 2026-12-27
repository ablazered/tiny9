#!/usr/bin/env python3
"""Renders every sound of Pole Chudes to OGG/Opus.
usage: python3 render_sounds.py OUTDIR"""
import ctypes, os, struct, sys
import numpy as np

AMP = 7000

def pwm(segs):
    lv = []
    for f, ms in segs:
        pw, pos, amp = (4000 / f if f else 0), 0.0, (1 if f else 0)
        for _ in range(ms * 8):
            if f and pos >= pw:
                pos -= pw
                amp = -amp
            pos += 1
            lv.append(amp)
    m = len(lv) * 22050 // 8000
    return [lv[k * 8000 // 22050] * AMP for k in range(m)]

def seq(*parts):
    out = []
    for p in parts:
        f, ms = p[0], p[1]
        wait = p[2] if len(p) > 2 else ms
        s = pwm([(f, ms)])
        out += s + [0] * (round(wait * 22.05) - len(s)) if wait * 22.05 > len(s) else s
    return out

def speech():
    segs = []
    for i in range(7):
        segs += [(50 + 7 * i, 10 - i), (0, 1)]
    return pwm(segs)

_L = ctypes.CDLL(os.environ.get("OPUS_LIB", "libopus.so.0"))
_CRC = []
for _i in range(256):
    _r = _i << 24
    for _ in range(8):
        _r = ((_r << 1) ^ 0x04C11DB7) if _r & 0x80000000 else (_r << 1)
    _CRC.append(_r & 0xFFFFFFFF)

def ogg_page(serial, seq, granule, packets, flags=0):
    segs = []
    for p in packets:
        segs += [255] * (len(p) // 255) + [len(p) % 255]
    page = bytearray(struct.pack("<4sBBqIIIB", b"OggS", 0, flags, granule, serial, seq, 0, len(segs)) + bytes(segs) + b"".join(packets))
    c = 0
    for x in page:
        c = ((c << 8) & 0xFFFFFFFF) ^ _CRC[((c >> 24) & 0xFF) ^ x]
    struct.pack_into("<I", page, 22, c)
    return bytes(page)

def write_ogg_opus(samples22, path, bitrate=48000):
    pcm = np.interp(np.arange(int(len(samples22) * 48000 / 22050)) * 22050 / 48000, np.arange(len(samples22)), samples22).astype(np.int16)
    err = ctypes.c_int()
    enc = _L.opus_encoder_create(48000, 1, 2049, ctypes.byref(err))
    _L.opus_encoder_ctl(ctypes.c_void_p(enc), 4002, ctypes.c_int32(bitrate))
    la = ctypes.c_int32()
    _L.opus_encoder_ctl(ctypes.c_void_p(enc), 4027, ctypes.byref(la))
    frame = 960
    pcm = np.concatenate([pcm, np.zeros((-len(pcm)) % frame + frame * 3, np.int16)])
    serial = 0x504F4C45
    out = [ogg_page(serial, 0, 0, [b"OpusHead" + struct.pack("<BBHIhB", 1, 1, la.value, 48000, 0, 0)], flags=2)]
    out.append(ogg_page(serial, 1, 0, [b"OpusTags" + struct.pack("<I", 4) + b"pole" + struct.pack("<I", 0)]))
    buf = (ctypes.c_ubyte * 4000)()
    pkts, gran, seq, n_fr = [], 0, 2, len(pcm) // frame
    for i in range(n_fr):
        fr = np.ascontiguousarray(pcm[i * frame:(i + 1) * frame])
        n = _L.opus_encode(ctypes.c_void_p(enc), fr.ctypes.data_as(ctypes.c_void_p), frame, buf, 4000)
        pkts.append(bytes(buf[:n])); gran += frame
        if len(pkts) == 50 or i == n_fr - 1:
            out.append(ogg_page(serial, seq, gran, pkts, flags=4 if i == n_fr - 1 else 0)); seq += 1; pkts = []
    _L.opus_encoder_destroy(ctypes.c_void_p(enc))
    open(path, "wb").write(b"".join(out))

def writer(outdir):
    os.makedirs(outdir, exist_ok=True)
    def w(name, samples):
        write_ogg_opus(np.array(samples, dtype=np.int16), os.path.join(outdir, name + ".ogg"))
        print(name, round(len(samples) / 22.05), "ms")
    return w

def main(outdir):
    w = writer(outdir)
    w("01-speech", speech())
    w("02-money-count-100", sum((pwm([(50 + i % 10, 2)]) for i in range(100)), []))
    w("03-splash-title", sum((seq((100 * i, 10, 250)) for i in range(1, 13)), []))
    w("04-player-caption", sum((seq((i * 10 + 100, 20, 120)) for i in (3, 2, 1, 0)), []) + seq((50, 100)))
    w("05-box-rise", sum((seq((1000 - i * 20, 10, 10 + i)) for i in range(30, -1, -1)), []))
    w("06-box-close-and-shuffle", seq((1000, 10), (100, 10), (500, 10)) + sum((seq((50 + 50, 10, 60)) for _ in range(20)), []))
    spin, j = [], 10
    i = 20
    while i:
        spin += seq((i * 10 + 55, 10, 10 + j))
        j += 3; i -= 1
    w("07-wheel-spin-20-steps", spin + pwm([(1000 - n * 30, n // 5 + n // 3) for n in range(1, 31)]))
    w("08-key-refused", seq((1000, 32)))
    w("09-letter-chosen", seq((100, 32)))
    fade = []
    for k in range(4):
        segs = []
        for jj in range(1, 11):
            segs += [(k * 100 + jj * 10 + 50, 1), (0, jj // 5 + (k << 2))]
        fade += pwm(segs)
    w("10-letter-fade", fade)
    w("11-letter-found-rising", pwm([s for i in range(20, 101) for s in ((i, 1), (0, (100 - i) // 5))]))
    w("12-assistant-steps", sum((seq((1050, 7, 50)) for _ in range(30)), []))
    w("13-assistant-done-falling", pwm([s for i in range(100, 19, -1) for s in ((i, (100 - i) // 10), (0, 1))]))
    w("14-rain-of-banknotes", sum((seq((25, 10)) for _ in range(20)), []))
    w("15-advertisement-slide", sum((seq((120 + 20 * n, 10, 10 + (79 - n) // 2)) for n in range(80)), []))
    w("16-top8-slide", sum((seq((20 + 20 * n, 10, 10 + (79 - n))) for n in range(80)), []))

main(sys.argv[1] if len(sys.argv) > 1 else "verify/sounds")
