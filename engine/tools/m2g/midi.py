import struct
from .model import Note, Part, Source, PRESETS, gm_preset, GM_DRUM, DRUMS, TOM_NOTE, add_drum_insts, drum_inst_key


def _vlq(d, p):
    v = 0
    while True:
        b = d[p]; p += 1
        v = (v << 7) | (b & 0x7F)
        if not b & 0x80:
            return v, p


def _track(d, p, end):
    ev, tick, run = [], 0, 0
    while p < end:
        dt, p = _vlq(d, p); tick += dt
        b = d[p]
        if b == 0xFF:
            typ = d[p + 1]; ln, p = _vlq(d, p + 2)
            body = d[p:p + ln]; p += ln
            if typ == 0x51 and ln == 3:
                ev.append((tick, "tempo", int.from_bytes(body, "big"), 0, 0))
            elif typ == 0x58 and ln >= 2:
                ev.append((tick, "meter", body[0], 1 << body[1], 0))
            elif typ == 0x59 and ln == 2:
                ev.append((tick, "key", body[0] - 256 if body[0] > 127 else body[0], body[1], 0))
            elif typ in (0x03, 0x04):
                ev.append((tick, "name", "".join(c for c in body.decode("latin-1") if " " <= c <= "~").strip() or "track", 0, 0))
            continue
        if b in (0xF0, 0xF7):
            ln, p = _vlq(d, p + 1); p += ln; continue
        if b & 0x80:
            run = b; p += 1
        kind, ch = run >> 4, run & 15
        if kind in (8, 9, 10, 11, 14):
            a, c = d[p], d[p + 1]; p += 2
            if kind == 9 and c > 0:
                ev.append((tick, "on", ch, a, c))
            elif kind in (8, 9):
                ev.append((tick, "off", ch, a, 0))
            elif kind == 11 and a in (7, 10, 11, 64):
                ev.append((tick, "cc", ch, a, c))
            elif kind == 14:
                ev.append((tick, "bend", ch, ((c << 7) | a) - 8192, 0))
        elif kind in (12, 13):
            if kind == 12:
                ev.append((tick, "prog", ch, d[p], 0))
            p += 1
        else:
            raise ValueError(f"bad MIDI status byte {run:#x}")
    return ev


def read_tracks(path):
    d = open(path, "rb").read()
    if d[:4] != b"MThd":
        raise ValueError("not a MIDI file")
    fmt, ntr, div = struct.unpack(">HHH", d[8:14])
    if div & 0x8000:
        raise ValueError("SMPTE time division is not supported")
    p, tracks = 14, []
    while p + 8 <= len(d) and len(tracks) < ntr:
        tag, ln = d[p:p + 4], struct.unpack(">I", d[p + 4:p + 8])[0]
        if tag == b"MTrk":
            tracks.append(_track(d, p + 8, min(len(d), p + 8 + ln)))
        p += 8 + ln
    return fmt, div, tracks


def parse_midi(path: str) -> Source:
    fmt, div, tracks = read_tracks(path)
    tempos = sorted({(t, a) for tr in tracks for t, k, a, _, _ in tr if k == "tempo"})
    if not tempos or tempos[0][0] > 0:
        tempos.insert(0, (0, 500000))

    # Note positions are in beats, written as seconds at tempo T0 (the tempo in effect the longest). Other tempos become Fxx effects.
    end_tick = max((e[0] for tr in tracks for e in tr), default=0)
    spans = {}
    for (tt, u), nxt in zip(tempos, tempos[1:] + [(max(end_tick, tempos[-1][0]), 0)]):
        spans[u] = spans.get(u, 0) + nxt[0] - tt
    t0_us = max(spans, key=spans.get)
    sec_per_tick = t0_us / div / 1e6

    def secs(tick):
        return tick * sec_per_tick

    insts, parts = {}, []
    for ti, tr in enumerate(tracks):
        name = next((a for _, k, a, _, _ in tr if k == "name"), f"track{ti}")
        prog, open_, notes = {}, {}, {}
        for tick, k, a, b, c in sorted(tr, key=lambda e: (e[0], e[1] != "off")):
            if k == "prog":
                prog[a] = b
            elif k == "on":
                if (a, b) in open_:
                    notes.setdefault(a, []).append(_close(open_.pop((a, b)), tick))
                open_[(a, b)] = (tick, a, b, c, prog.get(a, 0))
            elif k == "off" and (a, b) in open_:
                notes.setdefault(a, []).append(_close(open_.pop((a, b)), tick))
        for o in open_.values():
            notes.setdefault(o[1], []).append(_close(o, max(o[0] + 1, tr[-1][0] if tr else 0)))
        for ch, lst in sorted(notes.items()):
            vmax = max(v for _, _, _, v, _ in lst) or 127
            if ch == 9:
                nn = [Note(secs(s), max(0.02, secs(e) - secs(s)), TOM_NOTE.get(p, DRUMS[GM_DRUM.get(p, "hat")][0]) if GM_DRUM.get(p) == "tom" else DRUMS[GM_DRUM.get(p, "hat")][0],
                           max(1, round(v / vmax * 64)), drum_inst_key(GM_DRUM.get(p, "hat")), GM_DRUM.get(p, "hat")) for s, e, p, v, _ in lst]
                add_drum_insts(insts, [n.drum for n in nn])
                parts.append(Part(f"{name} (drums)", "drums", nn))
                continue
            nn = []
            for s, e, p, v, pg in lst:
                key = gm_preset(pg)
                insts[key] = PRESETS[key]
                nn.append(Note(secs(s), max(0.02, secs(e) - secs(s)), p, max(1, round(v / vmax * 64)), key))
            pgs = [pg for _, _, _, _, pg in lst]
            parts.append(Part(f"{name} ch{ch + 1} {nn and nn[0].inst}", "pitched", nn, max(set(pgs), key=pgs.count)))
    tmap = [(secs(tt), 60e6 / u) for tt, u in tempos]
    return Source([p for p in parts if p.notes], insts, 60e6 / t0_us, f"MIDI format {fmt}, {len(tracks)} tracks, {len(tempos)} tempos (main {60e6 / t0_us:.1f} bpm)",
                  tempo_map=tmap)


def _close(o, end_tick):
    s, ch, p, v, pg = o
    return (s, end_tick, p, v, pg)


def real_seconds(src, t):
    """Converts a parse_midi note time (seconds at the main tempo) to real seconds through the tempo map."""
    r, last, bpm = 0.0, 0.0, src.tempo_map[0][1] if src.tempo_map else src.tempo
    for tt, b in src.tempo_map[1:]:
        if tt >= t:
            break
        r += (tt - last) * src.tempo / bpm; last, bpm = tt, b
    return r + (t - last) * src.tempo / bpm


def online_sequencer(seq_id: str, out: str) -> str:
    """Protobuf format of an Online Sequencer sequence, which the site serves at app/api/get_proto.php?v=2&id=ID."""
    import pathlib, urllib.request
    url = f"https://onlinesequencer.net/app/api/get_proto.php?v=2&id={seq_id}"
    data = urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0"}), timeout=30).read()

    def varint(b, i):
        r = s = 0
        while True:
            c = b[i]; i += 1; r |= (c & 127) << s; s += 7
            if c < 128:
                return r, i

    def fields(b):
        i = 0
        while i < len(b):
            k, i = varint(b, i)
            f, t = k >> 3, k & 7
            if t == 0:
                v, i = varint(b, i)
            elif t == 5:
                v = struct.unpack("<f", b[i:i + 4])[0]; i += 4
            elif t == 1:
                v = struct.unpack("<d", b[i:i + 8])[0]; i += 8
            elif t == 2:
                n, i = varint(b, i); v = b[i:i + n]; i += n
            else:
                raise ValueError(f"Online Sequencer {seq_id}: unknown protobuf wire type {t}")
            yield f, v

    bpm, notes = 110, []
    for f, v in fields(data):
        if f == 1:
            bpm = dict(fields(v)).get(1, bpm)
        elif f == 2:
            n = {1: 0, 2: 0.0, 3: 1.0, 4: 0, 5: 1.0}
            n.update(fields(v))
            notes.append(n)
    if not notes:
        raise ValueError(f"Online Sequencer {seq_id}: no notes (wrong id?)")
    tpq = 96

    def vlq(x):
        o = [x & 127]; x >>= 7
        while x:
            o.insert(0, (x & 127) | 128); x >>= 7
        return bytes(o)

    tracks = []
    for k, inst in enumerate(sorted({n[4] for n in notes})):
        ch, ev = k % 9, []                       # MIDI channel 10 (drums) is not used, so the notes of every instrument are pitched.
        for n in (n for n in notes if n[4] == inst):
            p, s, e = min(127, max(0, n[1] + 12)), int(n[2] * tpq / 4), int((n[2] + n[3]) * tpq / 4)
            ev += [(s, 1, bytes([0x90 | ch, p, int(min(1, n[5]) * 100) + 1])), (e, 0, bytes([0x80 | ch, p, 0]))]
        ev.sort(key=lambda x: (x[0], x[1]))
        name = f"os instrument {inst}".encode()
        body = b"\x00\xff\x03" + vlq(len(name)) + name
        if k == 0:
            body += b"\x00\xff\x51\x03" + struct.pack(">I", int(60e6 / bpm))[1:]
        last = 0
        for t, _, m in ev:
            body += vlq(t - last) + m; last = t
        tracks.append(b"MTrk" + struct.pack(">I", len(body) + 4) + body + b"\x00\xff\x2f\x00")
    pathlib.Path(out).parent.mkdir(parents=True, exist_ok=True)
    pathlib.Path(out).write_bytes(b"MThd" + struct.pack(">IHHH", 6, 1, len(tracks), tpq) + b"".join(tracks))
    return out
