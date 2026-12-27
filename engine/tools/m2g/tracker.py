import math, struct
from dataclasses import dataclass, field
from .model import Note, Part, Source, DRUMS, drum_inst_key, note_name
from .sample import analyze, inst_text

GRID_FX = {0, 1, 2, 3, 4, 10, 11, 12, 13, 15}


@dataclass
class Smp:
    data: list
    loop_start: int
    loop_len: int
    vol: int
    relnote: int
    finetune: int      # 1/128 semitone


@dataclass
class Ins:
    name: str
    samples: list
    keymap: list = field(default_factory=lambda: [0] * 96)
    env: object = None        # (points [(tick, vol)], sustain index or None, (loop start, loop end) point indices or None) or None
    fadeout: int = 0


@dataclass
class Module:
    kind: str
    title: str
    nch: int
    orders: list
    patterns: list            # rows][ch] -> (note, ins, vol, fx, par). Note values: 0 none, 1..96 pitch, 97 off.
    ins: list
    speed: int
    bpm: int


def _delta8(b):
    out, v = [], 0
    for x in b:
        v = (v + x) & 255; out.append((v - 256 if v > 127 else v) / 128)
    return out


def _delta16(b):
    out, v = [], 0
    for (x,) in struct.iter_unpack("<h", b[:len(b) // 2 * 2]):
        v = (v + x + 32768) % 65536 - 32768; out.append(v / 32768)
    return out


def parse_xm(d: bytes) -> Module:
    if d[:17] != b"Extended Module: ":
        raise ValueError("not an XM file")
    title = d[17:37].decode("latin-1").strip()
    hsz = struct.unpack("<I", d[60:64])[0]
    songlen, restart, nch, npat, nins, flags, speed, bpm = struct.unpack("<8H", d[64:80])
    orders = list(d[80:80 + songlen])
    p = 60 + hsz
    pats = []
    for _ in range(npat):
        phl, _, nrows, psz = struct.unpack("<IBHH", d[p:p + 9])
        q, end = p + phl, p + phl + psz
        rows = []
        for _ in range(nrows if psz else 64):
            row = []
            for _ in range(nch):
                if psz == 0:
                    row.append((0, 0, 0, 0, 0)); continue
                b = d[q]
                if b & 0x80:
                    q += 1; f = []
                    for bit in range(5):
                        if b & (1 << bit):
                            f.append(d[q]); q += 1
                        else:
                            f.append(0)
                else:
                    f = list(d[q:q + 5]); q += 5
                row.append(tuple(f))
            rows.append(row)
        pats.append(rows)
        p = end
    ins = []
    for _ in range(nins):
        isz = struct.unpack("<I", d[p:p + 4])[0]
        name = d[p + 4:p + 26].decode("latin-1").strip()
        ns = struct.unpack("<H", d[p + 27:p + 29])[0]
        it = Ins(name, [])
        q = p + isz
        if ns:
            shsz = struct.unpack("<I", d[p + 29:p + 33])[0]
            it.keymap = list(d[p + 33:p + 129])
            envp = struct.unpack("<24H", d[p + 129:p + 177])
            npts, sus, ls_, le_, eflag = d[p + 225], d[p + 227], d[p + 228], d[p + 229], d[p + 233]
            it.fadeout = struct.unpack("<H", d[p + 239:p + 241])[0]
            if eflag & 1 and npts:
                pts = [(envp[2 * i], envp[2 * i + 1]) for i in range(min(npts, 12))]
                it.env = (pts, sus if eflag & 2 else None, (ls_, le_) if eflag & 4 else None)
            heads = []
            for _ in range(ns):
                ln, ls, ll = struct.unpack("<III", d[q:q + 12])
                vol, ft, typ, _pan, rel = struct.unpack("<BbBBb", d[q + 12:q + 17])
                heads.append((ln, ls, ll, vol, ft, typ, rel)); q += shsz
            for ln, ls, ll, vol, ft, typ, rel in heads:
                raw = d[q:q + ln]; q += ln
                b16 = typ & 16
                data = _delta16(raw) if b16 else _delta8(raw)
                if b16:
                    ls //= 2; ll //= 2
                it.samples.append(Smp(data, ls, ll if typ & 3 else 0, vol, rel, ft))
        ins.append(it)
        p = q
    return Module("XM", title, nch, orders, pats, ins, speed or 6, bpm or 125)


MOD_TAGS = {b"M.K.": 4, b"M!K!": 4, b"FLT4": 4, b"4CHN": 4, b"6CHN": 6, b"8CHN": 8, b"FLT8": 8, b"CD81": 8, b"OKTA": 8}


def parse_mod(d: bytes) -> Module:
    tag = d[1080:1084]
    nch = MOD_TAGS.get(tag) or (int(tag[:2]) if tag[2:] in (b"CH", b"CN") and tag[:2].isdigit() else 0)
    if not nch:
        raise ValueError("not a 31-sample MOD file (unknown tag %r)" % tag)
    title = d[:20].split(b"\0")[0].decode("latin-1").strip()
    heads = []
    for i in range(31):
        h = d[20 + 30 * i:50 + 30 * i]
        ln, ft, vol, ls, ll = struct.unpack(">HBBHH", h[22:30])
        heads.append((h[:22].split(b"\0")[0].decode("latin-1"), ln * 2, (ft & 15) - 16 * (ft & 8 > 0), min(vol, 64), ls * 2, ll * 2))
    songlen = d[950]
    orders = list(d[952:952 + songlen])
    npat = max(d[952:1080]) + 1
    p, pats = 1084, []
    for _ in range(npat):
        rows = []
        for _ in range(64):
            row = []
            for _ in range(nch):
                b0, b1, b2, b3 = d[p:p + 4]; p += 4
                per, smp, fx, par = ((b0 & 15) << 8) | b1, (b0 & 0xF0) | (b2 >> 4), b2 & 15, b3
                note = 49 + round(12 * math.log2(428 / per)) if per else 0
                row.append((max(1, min(96, note)) if per else 0, smp, 0, fx, par))
            rows.append(row)
        pats.append(rows)
    ins = []
    for name, ln, ft, vol, ls, ll in heads:
        data = [(x - 256 if x > 127 else x) / 128 for x in d[p:p + ln]]; p += ln
        ins.append(Ins(name, [Smp(data, ls, ll if ll > 2 else 0, vol, 0, ft * 16)] if ln > 2 else []))
    return Module("MOD", title, nch, orders, pats, ins, 6, 125)


def parse_module(path):
    d = open(path, "rb").read()
    return parse_xm(d) if d[:17] == b"Extended Module: " else parse_mod(d)


def walk(m: Module, max_s=1e9):
    """-> [(order index, pattern, first row, rows played, start s, speed, bpm)] until a repeat, the end or max_s"""
    out, seen, t, speed, bpm, op, row = [], set(), 0.0, m.speed, m.bpm, 0, 0
    while op < len(m.orders) and t < max_s:
        pi = m.orders[op]
        if pi >= len(m.patterns):
            op += 1; continue
        rows, start, first = m.patterns[pi], t, row
        nxt = None
        while row < len(rows):
            if (op, row) in seen:
                return out + [(op, pi, first, row - first, start, speed, bpm)] if row > first else out
            seen.add((op, row))
            jump = brk = None
            for (_, _, _, fx, par) in rows[row]:
                if fx == 15 and par:
                    if par < 32: speed = par
                    else: bpm = par
                elif fx == 11: jump = par
                elif fx == 13: brk = (par >> 4) * 10 + (par & 15)
            t += speed * 2.5 / bpm
            row += 1
            if jump is not None or brk is not None:
                nxt = (jump if jump is not None else op + 1, brk or 0); break
        out.append((op, pi, first, row - first, start, speed, bpm))
        op, row = nxt if nxt else (op + 1, 0)
    return out


class InstMap:
    def __init__(self, m: Module):
        self.m, self.cache, self.insts = m, {}, {}

    def get(self, ins, note):
        if not 1 <= ins <= len(self.m.ins) or not self.m.ins[ins - 1].samples:
            return None
        it = self.m.ins[ins - 1]
        si = it.keymap[note - 1] if 1 <= note <= 96 and it.keymap[note - 1] < len(it.samples) else 0
        k = (ins, si)
        if k not in self.cache:
            s = it.samples[si]
            rate = 8363 * 2 ** ((s.relnote + s.finetune / 128) / 12)
            a = analyze(s.data, s.loop_start, s.loop_len, rate)
            tick_s = 2.5 / self.m.bpm
            if a["kind"] == "pitched":
                off = round(69 + 12 * math.log2(8363 / (a["period"] * 440)) + s.relnote + s.finetune / 128 - 49)
                key = f"s{ins}.{si}"
                self.insts[key] = inst_text(a, it.env, it.fadeout, tick_s)
                self.cache[k] = (key, off, "", s.vol)
            else:
                cls = a["drum"]
                key = drum_inst_key(cls) + f"{ins}.{si}"
                txt = DRUMS[cls][1].split(" decay=")[0] + f" decay={int(max(20, min(600, a['decay_s'] * 1000)))} sustain=0 release=10"
                self.insts[key] = txt
                self.cache[k] = (key, 0, cls, s.vol)
        return self.cache[k]


def fold(p):
    while p < 24: p += 12
    while p > 108: p -= 12
    return p


def to_source(m: Module, max_s=1e9) -> Source:
    im, visits = InstMap(m), walk(m, max_s)
    open_ = [None] * m.nch
    cur_ins = [0] * m.nch
    cur_vol = [64] * m.nch
    notes = {}
    def close(c, t):
        if open_[c]:
            n = open_[c]; n.dur = max(0.02, t - n.t); notes.setdefault((c, bool(n.drum)), []).append(n); open_[c] = None
    t = 0.0
    for op, pi, first, nrows, start, speed, bpm in visits:
        rows = m.patterns[pi]
        t = start
        for r in range(first, first + nrows):
            for c, (note, ins, vol, fx, par) in enumerate(rows[r]):
                if ins:
                    cur_ins[c] = ins
                v = vol - 16 if 0x10 <= vol <= 0x50 else (par if fx == 12 else None)
                if note == 97 or (v == 0):
                    close(c, t)
                elif 1 <= note <= 96 and cur_ins[c]:              # A tone portamento target counts as a new (legato) note.
                    close(c, t)
                    g = im.get(cur_ins[c], note)
                    if g:
                        key, off, cls, svol = g
                        nv = v if v is not None else (svol if ins else cur_vol[c])
                        cur_vol[c] = nv
                        pitch = DRUMS[cls][0] if cls else fold(note + off)
                        if nv > 0:
                            open_[c] = Note(t, 0, pitch, min(64, nv), key, cls)
                elif v is not None:
                    cur_vol[c] = v
                if fx == 14 and par >> 4 == 0xC:
                    close(c, t + (par & 15) * 2.5 / bpm)
            t += speed * 2.5 / bpm
            for (_, _, _, fx, par) in rows[r]:
                if fx == 15 and par:
                    speed, bpm = (par, bpm) if par < 32 else (speed, par)
    for c in range(m.nch):
        close(c, t)
    parts = [Part(f"ch{c + 1}" + (" drums" if dr else ""), "drums" if dr else "pitched", sorted(v, key=lambda n: n.t)) for (c, dr), v in sorted(notes.items())]
    row_s = m.speed * 2.5 / m.bpm
    return Source(parts, im.insts, 60 / (row_s * 4), f"{m.kind} \"{m.title}\", {m.nch} channels, speed {m.speed} bpm {m.bpm}", row_s)


class EvCount:
    """Counts the events the grid player (core/audio_grid.inc) writes for these rows. Rows must come in play order."""
    def __init__(self, nch):
        self.pitch, self.mem3 = [0] * nch, [0] * nch

    def rows(self, m, pi, first, nrows, use, speed):
        ev = 0
        for row in m.patterns[pi][first:first + nrows]:
            for c in use:
                note, ins, vol, fx, par = row[c]
                if fx in (3, 5) and 1 <= note <= 96:
                    if fx == 3 and par: self.mem3[c] = par
                    tgt, step = note * 256, max(1, self.mem3[c] * 16)
                    moved = min(speed - 1, -(-abs(tgt - self.pitch[c]) // step))
                    ev += moved
                    self.pitch[c] = tgt if moved < speed - 1 or abs(tgt - self.pitch[c]) <= step * (speed - 1) else self.pitch[c] + step * (speed - 1) * (1 if tgt > self.pitch[c] else -1)
                    ev += 1 if 0x10 <= vol <= 0x50 else 0
                    continue
                if 1 <= note <= 96:
                    self.pitch[c] = note * 256
                ev += 1 if 1 <= note <= 97 else 0
                ev += 1 if 0x10 <= vol <= 0x50 and not note else 0
                if fx == 3 and not note:
                    if par: self.mem3[c] = par
                elif fx in (1, 2) and par or fx == 10 and par:
                    ev += speed - 1
                elif fx == 0 and par:
                    ev += sum(1 for k in range(1, speed) if k % 3 != (k - 1) % 3)
                elif fx in (4, 6):
                    ev += 1
        return ev


def full_grid(m: Module, max_s=60.0, max_ch=16, chans=None, start=0.0, ev_budget=3900):
    """Full mode export, starting at `start` seconds. Returns (header lines, inst lines, patterns [(name, rows text)], order, report dict)."""
    im, visits = InstMap(m), walk(m, max_s)
    if start > 0:
        cut = []
        for op, pi, first, nrows, st, speed, bpm in visits:
            row_t = speed * 2.5 / bpm
            if st + nrows * row_t <= start + 1e-9:
                continue
            k = max(0, min(nrows - 1, int(round((start - st) / row_t)))) if st < start else 0
            cut.append((op, pi, first + k, nrows - k, st + k * row_t, speed, bpm))
        visits = cut
    use = chans or [c for c in range(m.nch) if any(cell[0] for _, pi, f, n, *_ in visits for row in m.patterns[pi][f:f + n] for cell in [row[c]])]
    dropped_ch, echoes = [], []
    cnt0 = EvCount(m.nch); total_ev = sum(cnt0.rows(m, pi, f, n, use, sp) for _, pi, f, n, _, sp, _ in visits)
    if total_ev > ev_budget and not chans:
        seq = {c: {} for c in use}; row = 0
        for _, pi, f, n, *_ in visits:
            for r in m.patterns[pi][f:f + n]:
                for c in use:
                    if 1 <= r[c][0] <= 96: seq[c][row] = r[c][0]
                row += 1
        for b in use:
            for a_ in use:
                if a_ == b or a_ in echoes or not seq[b]: continue
                if any(sum(1 for t, nt in seq[b].items() if seq[a_].get(t - d) == nt) >= 0.7 * len(seq[b]) for d in range(1, 7)):
                    echoes.append(b); break
        use = [c for c in use if c not in echoes]
    dropped_ch = list(echoes)
    if len(use) > max_ch:
        cnt = {c: sum(1 for _, pi, f, n, *_ in visits for row in m.patterns[pi][f:f + n] if row[c][0]) for c in use}
        keep = sorted(use, key=lambda c: -cnt[c])[:max_ch]
        dropped_ch += [c for c in use if c not in keep]
        use = sorted(keep)
    gid, stats = {}, {"fx_kept": 0, "fx_dropped": {}, "vol_dropped": 0, "notes": 0}
    cur_ins = [0] * m.nch
    carry, cnt = {}, EvCount(m.nch)
    pats, order, seen = [], [], {}
    ncell = nrow = nev = 0
    stats["cut_at_s"] = None
    for op, pi, first, nrows, start, speed, bpm in visits:
        key = (pi, first, nrows)
        new = key not in seen
        ev = cnt.rows(m, pi, first, nrows, use, speed)
        if nrow + nrows > 4096 or len(order) >= 128 or nev + ev > ev_budget or (new and (len(pats) >= 32 or ncell + nrows * len(use) > 6144)):
            stats["cut_at_s"] = round(start, 1)
            stats["cut_by"] = "rows" if nrow + nrows > 4096 else "orders" if len(order) >= 128 else "events %d+%d" % (nev, ev) if nev + ev > ev_budget else "patterns" if len(pats) >= 32 else "cells"
            break
        nrow += nrows; nev += ev
        if not new:
            order.append(seen[key]); continue
        lines = []
        for r in range(first, first + nrows):
            cells = []
            for c in use:
                note, ins, vol, fx, par = m.patterns[pi][r][c]
                if ins: cur_ins[c] = ins
                ns, is_, vs, fs = "...", "..", "...", "..."
                if note == 97:
                    ns = "==="
                elif 1 <= note <= 96 and cur_ins[c]:
                    g = im.get(cur_ins[c], note)
                    if g:
                        k, off, cls, svol = g
                        if k not in gid:
                            gid[k] = len(gid) + 1
                        p = DRUMS[cls][0] if cls else fold(note + off)
                        ns, is_ = note_name(p), f"{gid[k]:02d}"
                        stats["notes"] += 1
                        if not (0x10 <= vol <= 0x50) and ins and svol < 64 and fx != 12:
                            vs = f"v{svol}"
                if 0x10 <= vol <= 0x50:
                    vs = f"v{vol - 16}"
                elif vol:
                    stats["vol_dropped"] += 1
                if fx in (3, 5) and ns not in ("...", "===") and vs != "...":
                    carry[c], vs = vs, "..."              # The grid player ignores the volume of a tone-portamento note, so the volume is set one row later.
                elif carry.get(c) and vs == "..." and ns == "...":
                    vs = carry.pop(c); stats["porta_vol_moved"] = stats.get("porta_vol_moved", 0) + 1
                elif ns != "...":
                    carry.pop(c, None)
                f2, p2 = fx, par
                if (f2, p2) != (0, 0):
                    if f2 == 5: f2, p2 = 3, 0
                    elif f2 == 6: f2, p2 = 4, 0
                    if f2 == 14 and (p2 >> 4) in (0xC, 0xD) or f2 in GRID_FX and f2 not in (11, 13):
                        fs = f"{'0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ'[f2]}{p2:02X}"; stats["fx_kept"] += 1
                    elif f2 not in (11, 13):
                        nm = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ"[f2] + ("%X" % (p2 >> 4) if f2 == 14 else "")
                        stats["fx_dropped"][nm] = stats["fx_dropped"].get(nm, 0) + 1
                cells.append(f"{ns} {is_} {vs} {'...' if fs == '..' else fs}")
            lines.append(" | ".join(cells))
        name = f"p{len(pats)}"
        ncell += nrows * len(use)
        pats.append((name, lines)); seen[key] = name; order.append(name)
    first_speed, first_bpm = (visits[0][5], visits[0][6]) if visits else (m.speed, m.bpm)
    head = [f"tracker tempo {first_bpm} rows 4 speed {first_speed}"]
    names = {v: k for k, v in gid.items()}
    insts = [f"inst {i} {im.insts[names[i]]}   ; {names[i]}" for i in sorted(names)]
    stats.update(channels=[c + 1 for c in use], dropped_channels=[c + 1 for c in dropped_ch], echo_channels=[c + 1 for c in echoes], seconds=sum(v[3] * v[5] * 2.5 / v[6] for v in visits[:len(order)]))
    return head, insts, pats, order, stats
