#!/usr/bin/env python3
"""sound_compare.py REF.wav TEST.wav [--label NAME] [--png PREFIX]
Compares two mono 22050 Hz recordings of the same game time. REF runs at 59.7275 frames/s, TEST at 60 updates/s. Needs only numpy.
--png writes both spectrograms (0..8 kHz) as images."""
import json
import struct
import sys
import zlib
import wave
import numpy as np

SR = 22050
FRAME_HZ = 59.7275
HOP = int(SR / FRAME_HZ)


def load(path):
    with wave.open(path) as w:
        return np.frombuffer(w.readframes(w.getnframes()), dtype="<i2").astype(np.float64) / 32768.0


def stretch(x, factor):
    n = int(len(x) * factor)
    return np.interp(np.arange(n) / factor, np.arange(len(x)), x)


def frames(x):
    n = len(x) // HOP
    return x[:n * HOP].reshape(n, HOP)


def f0(frame_pair):
    x = frame_pair - frame_pair.mean()
    if np.abs(x).max() < 1e-4:
        return 0.0
    n = len(x)
    spec = np.fft.rfft(x, 2 * n)
    ac = np.fft.irfft(spec * np.conj(spec))[:n]
    lo, hi = int(SR / 3000), int(SR / 60)
    seg = ac[lo:hi]
    k = int(np.argmax(seg)) + lo
    return SR / k if ac[k] > 0.3 * ac[0] else 0.0


def track(x, thr):
    fr = frames(x)
    rms = np.sqrt((fr ** 2).mean(axis=1))
    on = rms > thr
    pitch = np.zeros(len(fr))
    for i in range(len(fr)):
        if on[i]:
            pitch[i] = f0(np.concatenate([fr[i], fr[min(i + 1, len(fr) - 1)]]))
    return rms, on, pitch


def starts(on, pitch):
    out = []
    for i in range(len(on)):
        if on[i] and (i == 0 or not on[i - 1]):
            out.append(i)
        elif on[i] and pitch[i] > 0 and pitch[i - 1] > 0 and abs(1200 * np.log2(pitch[i] / pitch[i - 1])) > 150:
            out.append(i)
    return out


def match(a, b, tol):
    used, diffs = set(), []
    for t in a:
        best = min((abs(t - u), j) for j, u in enumerate(b) if j not in used) if len(used) < len(b) else None
        if best and best[0] <= tol:
            used.add(best[1]); diffs.append(best[0])
    return len(diffs), diffs


def aligned(rp, ro, rr, op, oo, win=600, span=420, jitter=2):
    """Returns (share of frames agreeing in pitch at the best shift per window, share at shift 0, median shift in frames)."""
    n = len(rp)
    opv = np.where(oo & (op > 0), op, np.nan)
    tot = ok = ok0 = 0
    shifts = []
    for s in range(0, n - win, win):
        idx = np.array([i for i in range(s, s + win) if ro[i] and rp[i] > 0 and rr[i] > 0.015])
        if len(idx) == 0:
            continue
        ref = rp[idx]
        def score(sh):
            hit = np.zeros(len(idx), bool)
            for d in range(-jitter, jitter + 1):
                j = idx + sh + d
                good = (j >= 0) & (j < n)
                v = np.full(len(idx), np.nan)
                v[good] = opv[j[good]]
                with np.errstate(invalid="ignore", divide="ignore"):
                    hit |= np.abs(1200 * np.log2(v / ref)) <= 50
            return int(hit.sum())
        best = max(range(-span, span + 1), key=lambda sh: (score(sh), -abs(sh)))
        tot += len(idx); ok += score(best); ok0 += score(0); shifts.append(best)
    return (ok / tot if tot else float("nan"), ok0 / tot if tot else float("nan"), float(np.median(shifts)) if shifts else 0.0)


def bands_spec(x):
    win = 1024
    hop = 512
    w = np.hanning(win)
    n = (len(x) - win) // hop
    idx = np.arange(win)[None, :] + hop * np.arange(n)[:, None]
    mag = np.abs(np.fft.rfft(x[idx] * w, axis=1))
    freqs = np.fft.rfftfreq(win, 1 / SR)
    edges = [40 * 2 ** (i / 3) for i in range(0, 25) if 40 * 2 ** (i / 3) < SR / 2]
    cols = []
    for a, b in zip(edges[:-1], edges[1:]):
        m = (freqs >= a) & (freqs < b)
        cols.append(mag[:, m].sum(axis=1))
    return np.array(cols).T, mag


def cosine(a, b):
    n = min(len(a), len(b))
    a, b = a[:n], b[:n]
    num = (a * b).sum(axis=1)
    den = np.linalg.norm(a, axis=1) * np.linalg.norm(b, axis=1)
    ok = den > 1e-3
    return float((num[ok] / den[ok]).mean()) if ok.any() else float("nan"), float(ok.mean())


def png(path, mag, top=8000, scale_t=2):
    nb = int(mag.shape[1] * top / (SR / 2))
    img = np.log10(mag[:, :nb] + 1e-3)
    img = np.clip((img - img.min()) / (np.percentile(img, 99.5) - img.min()), 0, 1)
    img = (255 - 255 * img[:, ::-1].T).astype(np.uint8)
    img = np.repeat(img, scale_t, axis=1) if scale_t > 1 else img
    h, w = img.shape
    raw = b"".join(b"\0" + bytes(img[y]) for y in range(h))
    def chunk(t, d):
        c = struct.pack(">I", len(d)) + t + d
        return c + struct.pack(">I", zlib.crc32(t + d))
    open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 0, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def compare(ref_path, our_path, label, png_prefix=None):
    ref = load(ref_path)
    ours = stretch(load(our_path), 60.0 / FRAME_HZ)
    n = min(len(ref), len(ours))
    ref, ours = ref[:n], ours[:n]
    thr = 0.004
    rr, ro, rp = track(ref, thr)
    orr, oo, op = track(ours, thr)
    m = min(len(ro), len(oo))
    both = ro[:m] & oo[:m]
    agree = float((ro[:m] == oo[:m]).mean())
    cents = [1200 * np.log2(op[i] / rp[i]) for i in range(m) if both[i] and rp[i] > 0 and op[i] > 0]
    cents = np.abs(np.array(cents)) if cents else np.array([np.nan])
    rs, os_ = starts(ro[:m], rp[:m]), starts(oo[:m], op[:m])
    k, diffs = match(rs, os_, 3)
    pitched_ok, pitched_ok0, shift = aligned(rp[:m], ro[:m], rr[:m], op[:m], oo[:m])
    ref_rms, our_rms = float(np.sqrt((ref ** 2).mean())), float(np.sqrt((ours ** 2).mean()))
    br, magr = bands_spec(ref)
    bo, mago = bands_spec(ours)
    cos, share = cosine(np.log1p(br * 50), np.log1p(bo * 50))
    if png_prefix:
        png(f"{png_prefix}-{label}-ref.png", magr)
        png(f"{png_prefix}-{label}-ours.png", mago)
    d = np.array(diffs) * 1000 / FRAME_HZ if diffs else np.array([np.nan])
    return {"label": label, "rms_ref": round(ref_rms, 4), "rms_ours": round(our_rms, 4), "rms_ratio": round(our_rms / max(ref_rms, 1e-9), 3),
            "frames": m, "sounding_ref": round(float(ro[:m].mean()), 3), "sounding_ours": round(float(oo[:m].mean()), 3), "activity_agree": round(agree, 3),
            "both_sounding": int(both.sum()), "pitch_within_25c": round(float((cents <= 25).mean()), 3), "pitch_within_100c": round(float((cents <= 100).mean()), 3),
            "pitch_median_c": round(float(np.nanmedian(cents)), 1), "pitch_agree_aligned": round(pitched_ok, 3), "pitch_agree_unaligned": round(pitched_ok0, 3), "median_shift_frames": shift, "starts_ref": len(rs), "starts_ours": len(os_), "starts_matched_50ms": k,
            "start_err_median_ms": round(float(np.nanmedian(d)), 1), "start_err_p90_ms": round(float(np.nanpercentile(d, 90)), 1), "spectrogram_cosine": round(cos, 3)}


if __name__ == "__main__":
    args = sys.argv[1:]
    label = args[args.index("--label") + 1] if "--label" in args else "x"
    pre = args[args.index("--png") + 1] if "--png" in args else None
    print(json.dumps(compare(args[0], args[1], label, pre)))
