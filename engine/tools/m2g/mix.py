"""Boost the lead line in each 2-bar segment and lower the accompaniment."""
from .model import Note, Part

ACC_GAIN = 0.35
DRUM_GAIN = 0.6
LEAD_INSTS = {
    "synth": "wave=saw vol=0.6 sustain=0.85 release=60 vibrato=2 vibrato_rate=6",
    "wind": "wave=sq25 vol=0.6 attack=10 sustain=0.85 release=60 vibrato=2 vibrato_rate=5",
    "keys": "wave=sq25 vol=0.55 decay=500 sustain=0.45 release=120",
}


def program_weight(pg):
    if pg < 0: return 1.0
    if 80 <= pg <= 87: return 1.5                       # synth leads
    if pg in (40, 41, 110) or 56 <= pg <= 71: return 1.4  # violin, viola, fiddle, brass, reeds
    if 72 <= pg <= 79 or 52 <= pg <= 54: return 1.3     # pipes, voices
    if pg in (29, 30): return 1.0                       # distortion guitars: riffs
    if pg <= 7: return 1.0                              # piano
    if 8 <= pg <= 15 or pg == 46: return 0.9            # mallets, harp
    if 24 <= pg <= 31: return 0.9                       # other guitars
    if 16 <= pg <= 23: return 0.7                       # organs
    if 32 <= pg <= 39: return 0.05                      # basses
    return 0.45                                         # string ensembles, pads, fx


def lead_family(pg):
    if 80 <= pg <= 87 or pg in (29, 30): return "synth"
    if pg <= 15 or 24 <= pg <= 31 or pg == 46: return "keys"
    return "wind"


def skyline(notes):
    by = {}
    for n in notes:
        by.setdefault(round(n.t, 3), []).append(n)
    top, rest = [], []
    for _, g in sorted(by.items()):
        g.sort(key=lambda n: -n.pitch)
        top.append(g[0]); rest += g[1:]
    return top, rest


def seg_score(ns, pg):
    if len(ns) < 3:
        return 0.0
    span = max(1.0, ns[-1].t - ns[0].t)
    d = len(ns) / span
    g = min(d, 4.0)
    pcs = [n.pitch for n in ns]
    share = max(pcs.count(p) for p in set(pcs)) / len(pcs)             # A riff or an ostinato often repeats one note. A melody changes pitch more.
    variety = min(1.0, len(set(pcs)) / 7) * max(0.1, 1.2 - 1.5 * share)
    top = sorted(n.pitch for n in ns)[len(ns) // 2]
    reg = 1.0 if top >= 60 else 0.5 if top >= 55 else 0.15
    loud = sum(n.vol for n in ns) / len(ns) / 64
    return g * variety * reg * loud * program_weight(pg)


def apply(src, pitched, drums, t0, t1):
    """Return (parts for the grid, lead part or None, report). Lead notes get inst 'lead:<family>'. Other notes are quieter and at most 2 beats long."""
    beat = 60 / src.tempo; seg = 8 * beat
    lines = []
    for p in pitched:
        ns = [n for n in p.notes if t0 - 1e-6 <= n.t < t1]
        if not ns: continue
        top, rest = skyline(ns)
        lines.append((p, top, rest))
    nseg = int((t1 - t0) / seg) + 1
    win = []
    for s in range(nseg):
        a, b = t0 + s * seg, t0 + (s + 1) * seg
        best = max(((seg_score([n for n in top if a <= n.t < b], p.program), i) for i, (p, top, _) in enumerate(lines)), default=(0, None))
        win.append(best[1] if best[0] > 0 else None)
    for n in drums:
        n.vol = max(1, round(n.vol * DRUM_GAIN))
    out, lead_parts = [], []
    for i, (p, top, rest) in enumerate(lines):
        won = {s for s, w in enumerate(win) if w == i}
        if len(won) < max(2, 0.2 * nseg):                # A part that leads only briefly (a fill, a break) remains accompaniment.
            won = set()
        if not won:
            out.append(Part(p.name, p.kind, [acc(src, n, beat) for n in top + rest], p.program)); continue
        fam = lead_family(p.program); key = "lead:" + fam
        src.insts[key] = LEAD_INSTS[fam]
        lead, other = [], list(rest)
        for n in top:
            (lead if int((n.t - t0) / seg) in won else other).append(n)
        lp = Part(p.name + " [lead]", p.kind, [Note(n.t, n.dur, n.pitch, n.vol, key) for n in lead], p.program)
        out.append(lp); lead_parts.append((len(won), lp))
        if other:
            out.append(Part(p.name + " [acc]", p.kind, sorted((acc(src, n, beat) for n in other), key=lambda n: n.t), p.program))
    lead = max(lead_parts, key=lambda x: x[0])[1] if lead_parts else None
    rep = {"lead_segments": {f"{j + 1}:{lp.name}": k for j, (k, lp) in enumerate(lead_parts)}, "segments": nseg}
    return out, lead, rep


def acc(src, n, beat):
    return Note(n.t, min(n.dur, 2 * beat), n.pitch, max(1, round(n.vol * ACC_GAIN)), n.inst)
