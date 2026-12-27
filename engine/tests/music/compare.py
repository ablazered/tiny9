"""Usage: compare.py ENGINE.wav REF.wav
Compare the engine's module render with the libopenmpt render of the same file. Needs numpy."""
import sys, wave
import numpy as np

def load(p):
    with wave.open(p) as w:
        assert w.getsampwidth() == 2 and w.getnchannels() == 1
        return np.frombuffer(w.readframes(w.getnframes()), dtype="<i2").astype(np.float64), w.getframerate()

def frames(x, n):
    k = len(x) // n
    return x[: k * n].reshape(k, n)

def bands(x, rate, n):
    f = frames(x, n) * np.hanning(n)
    spec = np.abs(np.fft.rfft(f, axis=1)) ** 2
    edges = 100 * 2 ** (np.arange(0, 22) / 3)
    freqs = np.fft.rfftfreq(n, 1 / rate)
    return np.stack([spec[:, (freqs >= a) & (freqs < b)].sum(axis=1) for a, b in zip(edges[:-1], edges[1:]) if b < rate / 2], axis=1)

def onsets(x, rate):
    n = rate // 100
    e = np.sqrt((frames(x, n) ** 2).mean(axis=1))
    le = np.log10(e + 30)
    d = np.diff(le, prepend=le[0])
    thr = 0.18
    out, last = [], -10
    for i in np.where(d > thr)[0]:
        if i - last > 3:
            out.append(i * 10)                                    # ms
        last = i
    return np.array(out)

def main():
    check = "--check" in sys.argv
    args = [x for x in sys.argv[1:] if not x.startswith("--")]
    met = {}
    a, ra = load(args[0])
    b, rb = load(args[1])
    assert ra == rb
    n = min(len(a), len(b))
    a, b = a[:n], b[:n]
    print(f"length {n / ra:.1f} s")
    met["rms"] = np.sqrt((a**2).mean()) / max(1, np.sqrt((b**2).mean()))
    print(f"RMS ours {np.sqrt((a**2).mean()):.0f}  ref {np.sqrt((b**2).mean()):.0f}  ratio {np.sqrt((a**2).mean()) / max(1, np.sqrt((b**2).mean())):.2f}   peak ours {np.abs(a).max():.0f} ref {np.abs(b).max():.0f}")
    h = ra // 100
    ea, eb = np.sqrt((frames(a, h) ** 2).mean(axis=1)), np.sqrt((frames(b, h) ** 2).mean(axis=1))
    c = np.correlate(ea - ea.mean(), eb - eb.mean(), "full")
    lag = (np.argmax(c) - (len(ea) - 1)) * 10
    wl = 1000                                                     # Best lag per 10 s window. A tempo error appears as drift.
    lags = []
    for st in range(0, len(ea) - wl + 1, wl * 3):
        x, y = ea[st:st + wl] - ea[st:st + wl].mean(), eb[st:st + wl] - eb[st:st + wl].mean()
        if x.std() > 1 and y.std() > 1:
            cc = np.correlate(x, y, "full")
            lags.append(f"{st // 100}s:{(np.argmax(cc) - (wl - 1)) * 10:+d}ms")
    met["lag"] = max([abs(int(x.split(":")[1][:-2])) for x in lags] or [0])
    print("loudness lag by 10 s window (ms): " + " ".join(lags))
    met["corr"] = np.corrcoef(ea, eb)[0, 1]
    print(f"loudness-curve correlation {np.corrcoef(ea, eb)[0, 1]:.3f}; best lag {lag} ms (0 = in time)")
    bn = ra // 20
    ba, bb = bands(a, ra, bn), bands(b, ra, bn)
    la, lb = np.log10(ba + 1e3), np.log10(bb + 1e3)
    cos = (la * lb).sum(axis=1) / (np.linalg.norm(la, axis=1) * np.linalg.norm(lb, axis=1))
    met["cos"] = np.median(cos)
    print(f"band-spectrum cosine per 50 ms frame: median {np.median(cos):.4f}, 5th percentile {np.percentile(cos, 5):.4f}, worst {cos.min():.4f}")
    sa, sb = np.sqrt(ba), np.sqrt(bb)
    lin = (sa * sb).sum(axis=1) / (np.linalg.norm(sa, axis=1) * np.linalg.norm(sb, axis=1) + 1e-9)
    print(f"band-amplitude cosine per 50 ms frame (linear, loud frames only): median {np.median(lin[ea[::5][:len(lin)] > 300]):.4f}, 5th percentile {np.percentile(lin[ea[::5][:len(lin)] > 300], 5):.4f}")
    print(f"waveform correlation (sample by sample): {np.corrcoef(a, b)[0, 1]:.3f}")
    pn = 4096
    fa, fb = frames(a, pn) * np.hanning(pn), frames(b, pn) * np.hanning(pn)
    A, B = np.abs(np.fft.rfft(fa, axis=1)), np.abs(np.fft.rfft(fb, axis=1))
    def peak(M):
        i = M[:, 3:600].argmax(axis=1) + 3
        y0, y1, y2 = (np.log(M[np.arange(len(M)), i + d] + 1e-9) for d in (-1, 0, 1))
        return (i + 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2 + 1e-12)) * ra / pn
    pa, pb = peak(A), peak(B)
    m = (A[:, 3:600].max(axis=1) > 1e5) & (B[:, 3:600].max(axis=1) > 1e5) & (np.abs(np.log2(pa / pb)) < 0.5)
    cents = 1200 * np.log2(pa[m] / pb[m])
    met["cents"] = abs(np.median(cents))
    print(f"dominant pitch, {m.sum()} frames: median difference {np.median(cents):+.1f} cents, 90 % within {np.percentile(np.abs(cents), 90):.1f} cents")
    oa, ob = onsets(a, ra), onsets(b, ra)
    ok = sum(1 for t in ob if len(oa) and np.abs(oa - t).min() <= 30)
    print(f"onsets: reference {len(ob)}, ours {len(oa)}, reference onsets with one of ours within 30 ms: {ok} ({100 * ok / max(1, len(ob)):.0f} %)")
    print(f"mean absolute sample difference after gain match: {np.abs(a * (np.sqrt((b**2).mean()) / max(1, np.sqrt((a**2).mean()))) - b).mean():.0f} (ref mean |x| {np.abs(b).mean():.0f})")

    if check:
        bad = [f"{k} {m[k]:.3f}" for k, ok in (("rms", 0.8 <= met["rms"] <= 1.25), ("corr", met["corr"] >= 0.9), ("lag", met["lag"] <= 20), ("cos", met["cos"] >= 0.99), ("cents", met["cents"] <= 10)) if not ok]
        print("CHECK FAILED: " + ", ".join(bad) if bad else "CHECK OK (rms 0.8..1.25, loudness correlation >= 0.9, lag <= 20 ms, band cosine >= 0.99, pitch within 10 cents)")
        sys.exit(1 if bad else 0)

main()
