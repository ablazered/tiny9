import math


def _acorr_period(x):
    n = len(x)
    if n < 64:
        return 0.0, 0.0
    w = n // 2
    best, rs = 0.0, {}
    for lag in range(4, min(w, 700)):
        a = x[:w]; b = x[lag:lag + w]
        num = sum(p * q for p, q in zip(a, b))
        den = math.sqrt(sum(p * p for p in a) * sum(q * q for q in b)) or 1.0
        rs[lag] = num / den
        best = max(best, rs[lag])
    if best < 0.3:
        return 0.0, best
    for lag in range(5, min(w, 700) - 1):
        r = rs[lag]
        if r >= 0.9 * best and r >= rs[lag - 1] and r >= rs[lag + 1]:
            a, c = rs[lag - 1], rs[lag + 1]
            d = a - 2 * r + c
            return lag + (0.5 * (a - c) / d if d else 0.0), r
    return 0.0, best


_TEMPLATES = {
    "sq50": [1, 0, .333, 0, .2, 0, .143, 0], "sq25": [1, .707, .333, 0, .2, .236, .143, 0],
    "sq12": [1, .924, .805, .653, .483, .308, .143, 0], "tri": [1, 0, .111, 0, .04, 0, .02, 0],
    "saw": [1, .5, .333, .25, .2, .167, .143, .125],
}


def _wave_of(cycle):
    m = len(cycle)
    h = []
    for k in range(1, 9):
        re = sum(v * math.cos(2 * math.pi * k * i / m) for i, v in enumerate(cycle))
        im = sum(v * math.sin(2 * math.pi * k * i / m) for i, v in enumerate(cycle))
        h.append(math.hypot(re, im))
    if h[0] <= 1e-9:
        return "sq50"
    h = [v / h[0] for v in h]
    return min(_TEMPLATES, key=lambda k: sum((a - b) ** 2 for a, b in zip(h, _TEMPLATES[k])))


def analyze(data, loop_start, loop_len, base_rate):
    looped = loop_len > 8 and loop_start + loop_len <= len(data)
    if looped:
        loop = data[loop_start:loop_start + loop_len]
        seg = (loop * (2048 // len(loop) + 2))[:2048] if len(loop) < 1024 else loop[:2048]
    else:
        skip = min(len(data) // 8, 256)
        seg = data[skip:skip + 2048]
    period, conf = _acorr_period(seg)
    if looped and period == 0 and loop_len <= 700:
        period, conf = float(loop_len), 0.6
    peak = max((abs(v) for v in data), default=0) or 1.0
    rms = math.sqrt(sum(v * v for v in data[:8192]) / max(1, min(len(data), 8192))) / peak
    env = [math.sqrt(sum(v * v for v in data[i:i + 128]) / 128) for i in range(0, max(1, len(data) - 127), 128)]
    top = max(env) if env else 0
    k = next((i for i in range(env.index(top) if env else 0, len(env)) if env[i] < 0.1 * top), len(env))
    decay_s = k * 128 / base_rate
    res = {"looped": looped, "rms": rms, "decay_s": decay_s, "period": period, "conf": conf}
    if period >= 4 and conf >= 0.55:
        p = int(round(period))
        start = loop_start if looped else min(len(data) // 8, 256)
        cyc = data[start:start + p] if start + p <= len(data) else seg[:p]
        res.update(kind="pitched", wave=_wave_of(cyc))
    else:
        zc = sum(1 for a, b in zip(seg, seg[1:]) if (a < 0) != (b < 0)) / max(1, len(seg) - 1)
        res.update(kind="drum", drum="hat" if zc > 0.3 else "snare" if zc > 0.08 else "kick", zcr=zc)
    return res


def env_curve(env, fadeout, off_tick, n):
    """XM volume envelope as the players run it (ibxm envelope_next_tick / calculate_ampl, FT2 fadeout): amplitude 0..1 per tick for n ticks, key released at off_tick (None = held)."""
    pts, si, loop = env
    ticks = [x for x, _ in pts]
    def ampl(t):
        if t >= ticks[-1]: return pts[-1][1] / 64
        i = max(k for k in range(len(pts)) if ticks[k] <= t)
        (x0, y0), (x1, y1) = pts[i], pts[i + 1]
        return (y0 + (y1 - y0) * (t - x0) / max(1, x1 - x0)) / 64
    out, t, fade = [], 0, 1.0
    for k in range(n):
        on = off_tick is None or k < off_tick
        if not on: fade = max(0.0, fade - fadeout / 32768) if fadeout else 0.0
        out.append(ampl(t) * fade)
        t += 1
        if loop and loop[1] < len(pts) and t >= ticks[loop[1]]: t = ticks[loop[0]]
        if si is not None and si < len(pts) and on and t >= ticks[si]: t = ticks[si]
    return out


def inst_text(a, env, fadeout, tick_s):
    """env: (points [(tick, 0..64)], sustain index or None, loop or None) or None. Release is the time from key-off to 12 dB below the held level."""
    vol = round(min(0.7, max(0.15, 1.4 * a["rms"])), 2)
    att, dec, sus, rel = 0, 0, 1.0, None
    if env and env[0]:
        held = env_curve(env, fadeout, None, 400)
        top = max(held) or 1.0
        ip = held.index(top)
        if held[0] < 0.8 * top:
            att = ip * tick_s * 1000
        end = held[-1]
        k = next(i for i in range(ip, len(held)) if all(abs(v - end) <= 0.05 * top for v in held[i:]))
        sus, dec = end / top, (k - ip) * tick_s * 1000
        if sus < 0.1: sus = 0.0
        if sus > 0:
            off = 64
            rc = env_curve(env, fadeout, off, off + 2000)[off:]
            lvl = held[off]
            r = next((i for i, v in enumerate(rc) if v <= 0.25 * lvl), len(rc))
            rel = r * tick_s * 1000
    elif not a["looped"]:
        sus, dec = 0.0, a["decay_s"] * 1000
    if rel is None:                                    # Without an envelope, key-off cuts the note (FastTracker 2 behavior).
        rel = 12
    clamp = lambda v, hi: int(max(0, min(hi, round(v))))
    s = f"wave={a['wave']} vol={vol}"
    if att >= 2:
        s += f" attack={clamp(att, 500)}"
    if sus < 0.99:
        s += f" decay={max(8, clamp(dec, 1000))} sustain={round(max(0.0, sus), 2)}"
    else:
        s += " sustain=1"
    return s + f" release={max(8, clamp(rel, 1000))}"
