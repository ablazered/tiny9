from .model import DRUMS, DRUM_PRIORITY, best_tempo, note_name

LIMIT_CELLS, LIMIT_PATS, LIMIT_ORDER, LIMIT_EVENTS = 6144, 32, 128, 3900


def pick_row(src, onsets, coarse_ok):
    if src.row_s:
        cands = [(src.row_s * k, max(1, 4 // k)) for k in (4, 2, 1)]
    else:
        beat = 60 / src.tempo
        cands = [(beat / r, r) for r in (1, 2, 4, 3, 6, 8, 12)]
    best = None
    for row_s, rpb in cands:
        off = sum(1 for t in onsets if abs(t / row_s - round(t / row_s)) > 0.25) / max(1, len(onsets))
        if off <= coarse_ok:
            return row_s, rpb
        if best is None or off < best[0]:
            best = (off, row_s, rpb)
    return best[1], best[2]


def mono(notes, row_s, t0, how):
    """Returns {row: (pitch, end_row, vol, inst, arp)} for one channel. how: top | bottom | arp | first"""
    by = {}
    for n in notes:
        r = round((n.t - t0) / row_s)
        by.setdefault(r, []).append(n)
    out = {}
    for r in sorted(by):
        g = by[r]
        e = r + max(1, round(max(n.dur for n in g) / row_s))
        if how == "arp" and len(g) > 1:
            ps = sorted({n.pitch for n in g})
            root, iv = ps[0], [p - ps[0] for p in ps[1:] if 0 < p - ps[0] <= 15][:2]
            arp = (iv[0], iv[1] if len(iv) > 1 else 0) if iv else None
            out[r] = (root, e, max(n.vol for n in g), g[0].inst, arp)
            continue
        n = max(g, key=lambda n: n.pitch) if how in ("top", "arp") else min(g, key=lambda n: n.pitch) if how == "bottom" else g[0]
        out[r] = (n.pitch, r + max(1, round(n.dur / row_s)), n.vol, n.inst, None)
    return out


def split(notes, row_s, t0, max_voices):
    voices, busy, dropped = [], [], 0
    for n in sorted(notes, key=lambda n: (n.t, -n.pitch)):
        r = round((n.t - t0) / row_s); e = r + max(1, round(n.dur / row_s))
        free = [i for i, v in enumerate(voices) if busy[i][0] <= r and r not in v]
        if not free and len(voices) < max_voices:
            voices.append({}); busy.append((0, n.pitch)); free = [len(voices) - 1]
        if not free:
            dropped += 1; continue
        i = min(free, key=lambda i: abs(busy[i][1] - n.pitch))
        voices[i][r] = (n.pitch, e, n.vol, n.inst, None); busy[i] = (e, n.pitch)
    return voices, dropped


def drum_lanes(notes, row_s, t0, lanes):
    chans = [{} for _ in range(lanes)]
    for n in sorted(notes, key=lambda n: DRUM_PRIORITY.index(n.drum)):
        r = round((n.t - t0) / row_s)
        lane = 0 if lanes == 1 else min(lanes - 1, DRUMS[n.drum][2])
        if r not in chans[lane]:
            chans[lane][r] = (n.pitch, 1 << 30, n.vol, n.inst, None)      # 1 << 30 as end row: noise decays by itself, so no === is needed.
    return chans


def build(src, plan, rows_total, row_s, rpb, title, volumes=True, pat_rows=None, comments=(), t0=0.0):
    tempo, speed = best_tempo(row_s, rpb)
    used = []
    for _, ch in plan:
        for v in ch.values():
            if v[3] not in used:
                used.append(v[3])
    if len(used) > 32:
        raise SystemExit(f"music2grid: {len(used)} instruments; the grid takes 32 (choose fewer parts with --parts)")
    num = {k: i + 1 for i, k in enumerate(used)}
    nch = len(plan)
    pat_rows = pat_rows or max(8, min(64, 8 * rpb))
    while pat_rows * nch > LIMIT_CELLS // 4 and pat_rows > 8:
        pat_rows //= 2
    grid, events = [], 0
    for r in range(rows_total):
        grid.append([])
    for c, (_, ch) in enumerate(plan):
        starts = sorted(ch)
        col = [None] * rows_total
        for i, r in enumerate(starts):
            if r >= rows_total:
                break
            p, e, vol, inst, arp = ch[r]
            nxt = starts[i + 1] if i + 1 < len(starts) else rows_total
            col[r] = ("N", p, vol, inst, arp)
            events += 2 + (speed * (min(e, nxt) - r) if arp else 0)
            if e < nxt and e < rows_total:
                col[e] = ("OFF",)
        for r in range(rows_total):
            grid[r].append(col[r])
    # Tempo changes become Fxx on channel 1. A tempo outside 32..255 also changes the speed on channel 2.
    fxo, cur_speed = {}, speed
    changes = [(0, b) for t, b in src.tempo_map if t <= t0 + 1e-9][-1:] + [(round((t - t0) / row_s), b) for t, b in src.tempo_map if t > t0 + 1e-9]
    for r, bpm in changes:
        if not 0 <= r < rows_total or (r == 0 and abs(bpm - src.tempo) < 0.5 and cur_speed == speed):
            continue
        sp = next((k for k in (speed, 2 * speed, 3 * speed, 4 * speed, speed // 2, speed // 3) if k and k <= 31 and 32 <= k * bpm / 6 <= 255), speed)
        if sp != cur_speed and nch < 2:
            sp = speed
        fxo[(r, 0)] = max(32, min(255, round(sp * bpm / 6)))
        if sp != cur_speed:
            fxo[(r, 1)] = sp; cur_speed = sp
    def cell(x, last_inst, c, r=-1):
        f = fxo.get((r, c))
        if f is not None and (x is None or x[0] == "OFF" or not x[4]):
            base = "..." if x is None else "===" if x[0] == "OFF" else f"{note_name(x[1])} {num[x[3]]:02d}"
            if x is not None and x[0] == "N" and volumes and x[2] < 60:
                return f"{base} v{x[2]} F{f:02X}"
            return f"{base} {'.. ' if x is None or x[0] == 'OFF' else ''}... F{f:02X}" if volumes else f"{base} F{f:02X}"
        if x is None:
            return "... .. ... ..." if volumes else "..."
        if x[0] == "OFF":
            return "=== .. ... ..." if volumes else "==="
        _, p, vol, inst, arp = x
        v = f"v{vol}" if volumes and vol < 60 else "..."
        fx = f"0{arp[0]:X}{arp[1]:X}" if arp else "..."
        s = f"{note_name(p)} {num[inst]:02d}"
        return f"{s} {v} {fx}" if volumes or arp else s
    pats, order, seen, cells = [], [], {}, 0
    cut = None
    for b in range(0, rows_total, pat_rows):
        lines = [" | ".join(cell(x, None, c, r) for c, x in enumerate(grid[r])) for r in range(b, min(rows_total, b + pat_rows))]
        key = "\n".join(lines)
        if key not in seen:
            if len(pats) >= LIMIT_PATS or cells + len(lines) * nch > LIMIT_CELLS or len(order) >= LIMIT_ORDER:
                cut = b; break
            seen[key] = f"p{len(pats)}"; pats.append((seen[key], lines)); cells += len(lines) * nch
        order.append(seen[key])
    rows_out = cut if cut is not None else rows_total
    out = [f"tracker tempo {tempo} rows {rpb}" + (f" speed {speed}" if speed != 6 else "")]
    out += [f"; {title}"] + [f"; {c}" for c in comments]
    out.append("; channels: " + " | ".join(l for l, _ in plan))
    for k in used:
        out.append(f"inst {num[k]} {src.insts[k]}")
    for name, lines in pats:
        out.append(f"pattern {name}")
        out += lines
    out.append("order " + " ".join(order))
    rep = {"tempo": tempo, "speed": speed, "rpb": rpb, "row_ms": round(row_s * 1000, 2), "rows": rows_out, "seconds": round(rows_out * speed * 10 / (tempo * rpb), 1),
           "channels": nch, "patterns": len(pats), "order": len(order), "cells": cells, "events_est": events, "cut_rows": cut}
    return "\n".join(out) + "\n", rep
