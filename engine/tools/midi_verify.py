#!/usr/bin/env python3
"""Check whether a MIDI file is the same song as a recording.

  midi_verify.py REC.wav CAND.mid [CAND2.mid ...]      score each MIDI against the recording
  midi_verify.py --matrix REC1.wav REC2.wav :: A.mid B.mid   score every pair
  options: --sf2 F --synth BIN (GM rendering: build/music2grid/midisynth), --no-drum-render (drums are off by default)
           --cache DIR (cache for rendered WAV files and features), --json

Needs numpy and scipy. Without them, the script reruns itself under tools/.venv.
A WAV can be given instead of a MIDI."""
import argparse, json, os, subprocess, sys, hashlib
try:
    import numpy as np
    from scipy.io import wavfile
    from scipy.signal import stft
except ImportError:
    VENV_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), ".venv")
    VENV = os.path.join(VENV_DIR, "bin", "python")
    if os.path.exists(VENV) and os.path.realpath(sys.prefix) != os.path.realpath(VENV_DIR):
        os.execv(VENV, [VENV] + sys.argv)
    sys.exit("midi_verify needs numpy and scipy: python3 -m venv tools/.venv && tools/.venv/bin/pip install numpy scipy")

SR = 22050
HOP = 2205
NFFT = 4096
BAND_W = (1.0, 1.0)
HERE = os.path.dirname(os.path.abspath(__file__))
ENG = os.path.dirname(HERE)
SYNTH_DIR = os.path.join(ENG, "build/music2grid/midisynth")


def load_wav(path):
    sr, x = wavfile.read(path)
    x = x.astype(np.float32)
    if x.ndim > 1:
        x = x.mean(axis=1)
    if x.dtype != np.float32 or np.abs(x).max() > 2:
        x = x / 32768.0
    if sr != SR:
        n = int(len(x) * SR / sr)
        x = np.interp(np.linspace(0, len(x) - 1, n), np.arange(len(x)), x).astype(np.float32)
    return x


def render_midi(mid, cache, synth, sf2, drums=False, secs=600):
    os.makedirs(cache, exist_ok=True)
    key = hashlib.md5((os.path.abspath(mid) + str(os.path.getmtime(mid)) + str(drums)).encode()).hexdigest()[:8]
    out = os.path.join(cache, os.path.splitext(os.path.basename(mid))[0] + "." + key + ".wav")
    if not os.path.exists(out):
        cmd = [synth, sf2, mid, out, "0", str(secs)] + ([] if drums else ["9:0,*:1"])
        subprocess.run(cmd, check=True, capture_output=True)
    return out


def _spec(x):
    _, _, Z = stft(x, SR, nperseg=NFFT, noverlap=NFFT - HOP, boundary=None, padded=False)
    return np.abs(Z)


_FREQS = np.fft.rfftfreq(NFFT, 1 / SR)


def chroma_feat(x):
    S = np.log1p(100.0 * _spec(x) / (NFFT / 4))
    feats = []
    for lo, hi in ((50, 300), (300, 2000)):
        sel = (_FREQS >= lo) & (_FREQS < hi)
        pc = np.round(12 * np.log2(_FREQS[sel] / 440.0) + 69).astype(int) % 12
        C = np.zeros((12, S.shape[1]), np.float32)
        for k in range(12):
            C[k] = S[sel][pc == k].sum(axis=0)
        feats.append(C)
    return feats


def center_norm(F):
    out = []
    for C in F:
        C = C.T.copy()
        e = C.sum(axis=1)
        live = e > 0.15 * np.median(e[e > 0]) if (e > 0).any() else e > 0
        mu = C[live].mean(axis=0) if live.any() else 0
        C = C - mu
        n = np.linalg.norm(C, axis=1, keepdims=True)
        C = np.where(n > 1e-6, C / np.maximum(n, 1e-6), 0)
        C[~live] = 0
        out.append(C)
    return out


def trim(F):
    e = np.abs(np.hstack(F)).sum(axis=1)
    idx = np.nonzero(e > 0)[0]
    if len(idx) == 0:
        return F
    return [C[idx[0]:idx[-1] + 1] for C in F]


def tempo_bpm(x):
    h = 512
    _, _, Z = stft(x, SR, nperseg=2048, noverlap=2048 - h, boundary=None, padded=False)
    S = np.log1p(100.0 * np.abs(Z)[:200])
    flux = np.maximum(S[:, 1:] - S[:, :-1], 0).sum(axis=0)
    flux = flux - np.convolve(flux, np.ones(43) / 43, "same")
    ac = np.correlate(flux, flux, "full")[len(flux) - 1:]
    lags = np.arange(len(ac))
    bpm = 60.0 / (np.maximum(lags, 1) * h / SR)
    prior = np.exp(-0.5 * (np.log2(bpm / 120.0) / 0.7) ** 2)
    sc = np.where((bpm >= 60) & (bpm <= 200), ac * prior, -1e18)
    k = int(np.argmax(sc))
    if 1 <= k < len(ac) - 1:
        a, b, c = ac[k - 1], ac[k], ac[k + 1]
        d = a - 2 * b + c
        if d != 0:
            k = k + 0.5 * (a - c) / d
    return float(60.0 / (k * h / SR))


def fold(r):
    while r > 1.41:
        r /= 2
    while r < 0.71:
        r *= 2
    return r


def stretch(Q, r):
    n = max(2, int(round(len(Q) * r)))
    pos = np.linspace(0, len(Q) - 1, n)
    i0 = np.floor(pos).astype(int)
    i1 = np.minimum(i0 + 1, len(Q) - 1)
    w = (pos - i0)[:, None]
    return Q[i0] * (1 - w) + Q[i1] * w


def sdtw(Cost):
    n, m = Cost.shape
    INF = 1e9
    D = np.full((n, m), INF, np.float32)
    L = np.ones((n, m), np.float32)
    S = np.zeros((n, m), np.int32)
    D[0] = Cost[0]
    S[0] = np.arange(m)
    for i in range(1, n):
        cand = []
        for di, dj in ((1, 1), (1, 2), (2, 1)):
            if i - di < 0:
                continue
            Dp = np.full(m, INF, np.float32); Lp = np.ones(m, np.float32); Sp = np.zeros(m, np.int32)
            Dp[dj:] = D[i - di, :m - dj]; Lp[dj:] = L[i - di, :m - dj]; Sp[dj:] = S[i - di, :m - dj]
            cand.append((Dp, Lp, Sp))
        Dp = np.stack([c[0] + Cost[i] for c in cand]); Lp = np.stack([c[1] + 1 for c in cand])
        k = np.argmin(Dp / Lp, axis=0)
        ar = np.arange(m)
        D[i] = Dp[k, ar]; L[i] = Lp[k, ar]; S[i] = np.stack([c[2] for c in cand])[k, ar]
    avg = D[-1] / L[-1]
    j = int(np.argmin(avg))
    return float(avg[j]), int(S[-1, j]), j


def best_score(Q, R, ratios):
    best = None
    for r in ratios:
        Qs = [stretch(q, r) for q in Q]
        if len(Qs[0]) < 20 or len(Qs[0]) > len(R[0]) * 1.2:
            continue
        sim = sum(BAND_W[b] * (Qs[b] @ R[b].T) for b in range(2)) / sum(BAND_W)
        c, j0, j1 = sdtw(1 - sim)
        s = 1 - c
        if best is None or s > best["score"]:
            best = dict(score=s, ratio=r, start=j0 * HOP / SR, end=j1 * HOP / SR)
    return best


def roll(Q, k):
    return [np.roll(q, k, axis=1) for q in Q]


def verify(rec_feat, rec_bpm, rec_dur, cand_wav, quick=False):
    x = load_wav(cand_wav)
    Q = trim(center_norm(chroma_feat(x)))
    bpm = tempo_bpm(x)
    tr = fold(rec_bpm / bpm)
    ratios = sorted({1.0, 0.8, 0.9, 1.1, 1.25, tr, tr / 2, tr * 2} if not quick else {1.0, tr})
    ratios = [r for r in ratios if 0.4 <= r <= 2.5]
    b0 = best_score(Q, rec_feat, ratios)
    if b0 is None:
        return dict(score=-1, note="candidate too short or longer than the recording")
    rr = [b0["ratio"]]
    shifts = {}
    for k in range(12):
        shifts[k] = b0["score"] if k == 0 else best_score(roll(Q, k), rec_feat, rr)["score"]
    kbest = max(shifts, key=shifts.get)
    others = [shifts[k] for k in range(1, 12)]
    rev = best_score([q[::-1].copy() for q in Q], rec_feat, rr)["score"]   # The reversed query gives a baseline: the same chroma statistics in the wrong order.
    cover = (b0["end"] - b0["start"]) / rec_dur
    return dict(score=round(b0["score"], 4), transpose=(12 - kbest) % 12 if kbest else 0,
                best_shift_score=round(shifts[kbest], 4), margin=round(b0["score"] - float(np.mean(others)), 4),
                reversed_score=round(rev, 4), confidence=round(b0["score"] - max(float(np.mean(others)), rev), 4),
                stretch=round(b0["ratio"], 3), midi_bpm=round(bpm, 1), rec_bpm=round(rec_bpm, 1),
                tempo_ratio=round(tr, 3), coverage=round(cover, 2),
                match_from_s=round(b0["start"], 1), match_to_s=round(b0["end"], 1),
                midi_len_s=round(len(Q[0]) * HOP / SR, 1))


def verdict(v):
    c = v.get("confidence", 0)
    return "MATCH" if c >= 0.10 else "weak match (sparse part?)" if c >= 0.04 else "NO MATCH"


def prep_rec(path):
    x = load_wav(path)
    return center_norm(chroma_feat(x)), tempo_bpm(x), len(x) / SR


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("files", nargs="+")
    ap.add_argument("--matrix", action="store_true", help="REC... :: CAND...: every pair")
    ap.add_argument("--sf2", default=os.path.join(SYNTH_DIR, "gm.sf2"))
    ap.add_argument("--synth", default=os.path.join(SYNTH_DIR, "midi2wav"))
    ap.add_argument("--cache", default=os.path.join(ENG, "build/midi_verify_cache"))
    ap.add_argument("--drums", action="store_true", help="render drums too (default: muted, they carry no pitch)")
    ap.add_argument("--json", action="store_true")
    a = ap.parse_args()
    if a.matrix:
        i = a.files.index("::")
        recs, cands = a.files[:i], a.files[i + 1:]
    else:
        recs, cands = a.files[:1], a.files[1:]
    res = {}
    for r in recs:
        rf, rb, rd = prep_rec(r)
        for c in cands:
            w = c if c.lower().endswith(".wav") else render_midi(c, a.cache, a.synth, a.sf2, a.drums)
            v = verify(rf, rb, rd, w)
            v["verdict"] = verdict(v) if v["score"] >= 0 else "NO MATCH"
            res[(os.path.basename(r), os.path.basename(c))] = v
            if not a.json:
                print("%-14s %-30s score %.3f  conf %.3f  margin %.3f  transpose %d  stretch %.2f  bpm %s/%s  cover %.2f  [%s..%s s] len %ss  => %s" % (
                    os.path.basename(r), os.path.basename(c), v["score"], v.get("confidence", 0), v.get("margin", 0), v.get("transpose", 0),
                    v.get("stretch", 0), v.get("midi_bpm"), v.get("rec_bpm"), v.get("coverage", 0),
                    v.get("match_from_s"), v.get("match_to_s"), v.get("midi_len_s"), v["verdict"]), flush=True)
    if a.json:
        print(json.dumps({"%s|%s" % k: v for k, v in res.items()}, indent=1))


if __name__ == "__main__":
    main()
