#!/usr/bin/env python3
"""Convert a MIDI file or an XM/MOD module to Tiny9 tracker grid text.

  music2grid.py song.mid --list                    parts (tracks x channels) with note counts and ranges
  music2grid.py os:ID --list                       an Online Sequencer sequence (onlinesequencer.net/ID), downloaded and saved
                                                   as build/music2grid/os/ID.mid (give that file to midi_verify.py)
  music2grid.py song.mid -o song.grid              full: up to --max-channels channels (chords split into voices or --chords arp)
  music2grid.py song.mid --dump [--start S --seconds S]   lossless text event list (notes, programs, tempo, meter, drums by GM name)
  music2grid.py song.xm --reduced -o song.txt      reduced: melody + bass + drums, first --seconds (default 40) s, compact cells
  options: --parts 2,5  --melody N --bass N  --start S --seconds S  --transpose N  --rows-per-beat N  --max-channels N
           --voices N (per part, split)  --drum-lanes N  --check (parse and render with the engine: build/music_render)
Only the standard library is needed. The engine parses the output (music(text) / music{grid=text})."""
import argparse, pathlib, re, statistics, subprocess, sys, tempfile
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from m2g.model import Note, estimate_key, note_name, add_drum_insts, DRUMS            # noqa: E402
from m2g import midi, tracker, emit, mix                                              # noqa: E402

ENGINE = pathlib.Path(__file__).resolve().parent.parent
RANGE = {"melody": (60, 84), "bass": (36, 55), "part": (48, 79)}


def load(path, max_s):
    if path.startswith("os:"):
        path = midi.online_sequencer(path[3:], str(ENGINE / "build/music2grid/os" / (path[3:] + ".mid")))
        print(f"; Online Sequencer {path}", file=sys.stderr)
    head = open(path, "rb").read(20)
    if head[:4] == b"MThd":
        return "midi", midi.parse_midi(path), None
    m = tracker.parse_module(path)
    return "module", tracker.to_source(m, max_s), m


def window(notes, t0, t1):
    out = []
    for n in notes:
        if t0 - 1e-6 <= n.t < t1:
            out.append(Note(n.t, min(n.dur, t1 - n.t), n.pitch, n.vol, n.inst, n.drum))
    return out


def place(ch, role, transpose):
    if not ch:
        return ch
    def f(p):
        while p < 24: p += 12
        while p > 108: p -= 12
        return p
    if role is None:
        return {r: (f(p + transpose), e, v, i, a) for r, (p, e, v, i, a) in ch.items()}
    lo, hi = RANGE[role]
    med = statistics.median(v[0] + transpose for v in ch.values())
    sh = transpose
    while med + sh - transpose < lo: sh += 12; med += 0
    while med + (sh - transpose) > hi: sh -= 12
    return {r: (f(p + sh), e, v, i, a) for r, (p, e, v, i, a) in ch.items()}


def skyline_stats(part, t0, t1):
    ns = [n for n in part.notes if t0 <= n.t < t1]
    if not ns:
        return 0, 0.0, 0
    onsets = {}
    for n in ns:
        onsets.setdefault(round(n.t, 2), []).append(n.pitch)
    mono = sum(1 for v in onsets.values() if len(v) == 1) / len(onsets)
    return len(onsets), mono, statistics.median(max(v) for v in onsets.values())


def choose_roles(src, pitched, t0, t1, a):
    stats = [(skyline_stats(p, t0, t1), i) for i, p in enumerate(pitched)]
    if a.melody:
        mel = src.parts[a.melody - 1]
    else:
        def sc(s):
            (cnt, mono_, top), i = s
            ns = [n for n in pitched[i].notes if t0 <= n.t < t1]
            if not ns:
                return 0
            d = cnt / max(5.0, ns[-1].t - ns[0].t)
            g = d if d <= 6 else 6 * (6 / d) ** 1.5
            loud = sum(n.vol / 64 * float(re.search(r"vol=([\d.]+)", src.insts[n.inst]).group(1)) for n in ns) / len(ns)
            return g * loud * (0.5 + 0.5 * mono_) * (1.0 if top >= 60 else 0.5 if top >= 55 else 0.1) * min(1.0, len({n.pitch for n in ns}) / 8)
        mel = pitched[max(stats, key=sc)[1]] if stats else None
    if a.bass:
        bass = src.parts[a.bass - 1]
    else:
        others = [(s[2], pitched[i]) for s, i in stats if pitched[i] is not mel and s[0] >= 0.1 * max(1, skyline_stats(mel, t0, t1)[0])]
        low = min(others, key=lambda x: x[0]) if others else None
        bass = low[1] if low and low[0] < skyline_stats(mel, t0, t1)[2] - 5 else None
        if bass is None and mel and skyline_stats(mel, t0, t1)[1] < 0.8:
            by = {}
            for n in window(mel.notes, t0, t1):
                by.setdefault(round(n.t, 2), []).append(n)
            low_notes = [min(g, key=lambda n: n.pitch) for g in by.values() if max(n.pitch for n in g) - min(n.pitch for n in g) >= 8]
            if len(low_notes) >= 8:
                bass = type(mel)(mel.name + " lowest line", "pitched", sorted(low_notes, key=lambda n: n.t))
    return mel, bass


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("input"); ap.add_argument("-o", "--out")
    ap.add_argument("--list", action="store_true"); ap.add_argument("--reduced", action="store_true")
    ap.add_argument("--parts"); ap.add_argument("--melody", type=int); ap.add_argument("--bass", type=int)
    ap.add_argument("--start", type=float); ap.add_argument("--seconds", type=float)
    ap.add_argument("--transpose", type=int, default=0); ap.add_argument("--rows-per-beat", type=int)
    ap.add_argument("--max-channels", type=int, default=8); ap.add_argument("--voices", type=int, default=3)
    ap.add_argument("--chords", choices=["auto", "split", "arp", "top"], default="auto"); ap.add_argument("--drum-lanes", type=int)
    ap.add_argument("--no-drums", action="store_true"); ap.add_argument("--check", action="store_true")
    ap.add_argument("--title")
    ap.add_argument("--flat-mix", action="store_true", help="MIDI full mode: keep the file's levels (no lead boost, no accompaniment cut)")
    ap.add_argument("--dump", action="store_true", help="lossless text event list (MIDI: notes, programs, tempo, meter; module: cells) instead of a grid")
    a = ap.parse_args()
    if a.dump:
        from m2g import dump
        ismidi = open(a.input, "rb").read(4) == b"MThd"
        text = (dump.dump_midi if ismidi else dump.dump_module)(a.input, a.start or 0.0, a.seconds)
        pathlib.Path(a.out).write_text(text) if a.out else sys.stdout.write(text)
        return 0
    seconds = a.seconds or (40.0 if a.reduced else 60.0)
    kind, src, mod = load(a.input, 1e9 if a.list or a.start is None else a.start + seconds + 5)
    title = a.title or pathlib.Path(a.input).stem
    if a.list:
        print(src.info)
        for i, p in enumerate(src.parts, 1):
            ps = [n.pitch for n in p.notes]
            cnt, mono, top = skyline_stats(p, 0, 1e9)
            print(f"{i:3} {p.name:34} {p.kind:7} notes {len(p.notes):5}  {note_name(min(ps))}..{note_name(max(ps))}  "
                  f"first {p.notes[0].t:6.1f}s  mono {mono:4.0%}")
        return 0
    first = min(n.t for p in src.parts for n in p.notes)
    t0 = a.start if a.start is not None else first
    t1 = t0 + seconds
    chosen = [src.parts[int(x) - 1] for x in a.parts.split(",")] if a.parts else src.parts
    if a.no_drums:
        chosen = [p for p in chosen if p.kind != "drums"]
    plan, comments = [], []

    if kind == "module" and not a.reduced:
        chans = [int(p.name[2:].split()[0]) - 1 for p in chosen] if a.parts else None
        def grid(budget):
            head, insts, pats, order, st = tracker.full_grid(mod, max_s=t1, max_ch=a.max_channels, chans=sorted(set(chans)) if chans else None, start=t0, ev_budget=budget)
            return "\n".join(head + [f"; {title}: {src.info}", f"; source channels {st['channels']}" + (f", dropped {st['dropped_channels']}" if st['dropped_channels'] else "")]
                              + insts + [ln for n, rows in pats for ln in [f"pattern {n}"] + rows] + ["order " + " ".join(order)]) + "\n", st
        # The event count is an estimate. With a built engine, use the largest budget whose grid the engine accepts.
        text, rep = grid(3900)
        if (ENGINE / "build/music_render").exists():
            for budget in (12000, 9000, 7000, 5500, 4500):
                t2, r2 = grid(budget)
                if r2["seconds"] > rep["seconds"] and engine_error(t2) is None:
                    text, rep = t2, dict(r2, ev_budget=budget); break
    else:
        pitched = [p for p in chosen if p.kind == "pitched"]
        drums = [n for p in chosen if p.kind == "drums" for n in window(p.notes, t0, t1)]
        all_on = [n.t - t0 for p in pitched for n in window(p.notes, t0, t1)]
        mel = bass = None
        if pitched:
            mel, bass = choose_roles(src, pitched, t0, t1, a)
        if a.reduced:
            if mel and a.start is None:
                beat = 60 / src.tempo
                t0 = max(0.0, (mel.notes[0].t // (4 * beat)) * 4 * beat)
                t1 = t0 + seconds
                drums = [n for p in chosen if p.kind == "drums" for n in window(p.notes, t0, t1)]
            mel_on = [n.t - t0 for n in window(mel.notes, t0, t1)] if mel else all_on
            row_s, rpb = emit.pick_row(src, mel_on, 0.06) if not a.rows_per_beat else (60 / src.tempo / a.rows_per_beat, a.rows_per_beat)
            for role, part in (("melody", mel), ("bass", bass)):
                if part:
                    ns = window(part.notes, t0, t1)
                    if not ns:
                        continue
                    main = statistics.mode(n.inst for n in ns)
                    src.insts["role:" + role] = src.insts[main]
                    ns = [Note(n.t, n.dur, n.pitch, n.vol, "role:" + role) for n in ns]
                    plan.append((f"{role} ({part.name})", place(emit.mono(ns, row_s, t0, "top" if role == "melody" else "bottom"), role, a.transpose)))
            if drums:
                drums = [Note(n.t, n.dur, DRUMS[n.drum][0], n.vol, "drum:" + n.drum, n.drum) for n in drums]
                add_drum_insts(src.insts, [n.drum for n in drums])
                plan += [("drums", c) for c in emit.drum_lanes(drums, row_s, t0, a.drum_lanes or 1)]
            comments = [f"source: {src.info}; window {t0:.1f}..{t1:.1f} s; estimated key {estimate_key(window(mel.notes, t0, t1) if mel else [])}",
                        "a row is one step; a cell is: note instrument (C-4 = middle C); ... = nothing new, the note goes on; === = the note ends",
                        "drums are noise instruments: the note only sets the color (C-2 kick, E-4 snare, C-7 hat)"]
        else:
            row_s, rpb = emit.pick_row(src, all_on, 0.03) if not a.rows_per_beat else (60 / src.tempo / a.rows_per_beat, a.rows_per_beat)
            lanes = a.drum_lanes or 3
            if kind == "midi" and not a.flat_mix and not a.melody:
                pitched, mel, mixrep = mix.apply(src, pitched, drums, t0, t1)
                comments.append(f"mix: lead {mixrep['lead_segments']} of {mixrep['segments']} two-bar segments; accompaniment -9 dB, drums -4 dB")
            regrid = []
            mixnote = list(comments)
            while True:                                    # the coarsest grid that fits the window into the 6144 cells
                plan, comments = [], mixnote + regrid
                budget = a.max_channels - (min(lanes, len({DRUMS[n.drum][2] for n in drums})) if drums else 0)
                order_ = sorted(pitched, key=lambda p: (p is not mel, not p.name.endswith(" [lead]"), p is not bass, -len(window(p.notes, t0, t1))))
                for p in order_:
                    if budget <= 0:
                        comments.append(f"dropped part {p.name} (--max-channels)"); continue
                    ns = window(p.notes, t0, t1)
                    if not ns:
                        continue
                    how = a.chords
                    if how == "auto":       # Auto mode never selects arpeggio, because arpeggios cost many events and shorten the window.
                        how = "split"
                    if p.name.endswith(" [lead]"):
                        how = "top"
                    if how == "split":
                        vs, dropped = emit.split(ns, row_s, t0, min(max(a.voices, 6) if p is mel else min(a.voices, 2), budget))
                        if dropped: comments.append(f"{p.name}: {dropped} chord notes dropped (more than {min(a.voices, budget)} at once)")
                    else:
                        vs = [emit.mono(ns, row_s, t0, how)]
                    for j, v in enumerate(vs):
                        plan.append((p.name + (f" v{j + 1}" if len(vs) > 1 else ""), place(v, None, a.transpose)))
                    budget -= len(vs)
                if drums:
                    chans = emit.drum_lanes(drums, row_s, t0, lanes)
                    plan += [(f"drums {i + 1}", c) for i, c in enumerate(chans) if c]
                if a.rows_per_beat or rpb <= 1 or round((t1 - t0) / row_s) * len(plan) <= emit.LIMIT_CELLS:
                    break
                regrid.append(f"rows per beat {rpb} -> {rpb // 2} to fit {round(t1 - t0)} s into the grid's cells")
                row_s, rpb = row_s * 2, rpb // 2
        rows_total = int(round((t1 - t0) / row_s))
        rows_total -= rows_total % max(1, rpb)
        while True:
            text, rep = emit.build(src, plan, rows_total, row_s, rpb, f"{title} ({'reduced' if a.reduced else 'full'}, music2grid)",
                                   volumes=not a.reduced, comments=comments, t0=t0)
            if rep["events_est"] <= emit.LIMIT_EVENTS or rows_total < 16:
                break
            rows_total = int(rows_total * emit.LIMIT_EVENTS / rep["events_est"] * 0.95)
    if a.out:
        pathlib.Path(a.out).write_text(text)
    else:
        sys.stdout.write(text)
    print("music2grid: " + ", ".join(f"{k}={v}" for k, v in rep.items()), file=sys.stderr)
    if a.check:
        return check(text)
    return 0


def engine_error(text):
    with tempfile.TemporaryDirectory() as d:
        f = pathlib.Path(d) / "g.txt"; f.write_text(text)
        p = subprocess.run([str(ENGINE / "build/music_render"), str(f), str(pathlib.Path(d) / "g.wav"), "1"], capture_output=True, text=True)
    return None if p.returncode == 0 else p.stderr.strip()


def check(text):
    r = ENGINE / "build/music_render"
    if not r.exists():
        print("music2grid --check: build/music_render is missing (sh tests/music/xm_compare.sh builds it)", file=sys.stderr); return 2
    with tempfile.TemporaryDirectory() as d:
        f = pathlib.Path(d) / "g.txt"; f.write_text(text)
        p = subprocess.run([str(r), str(f), str(pathlib.Path(d) / "g.wav"), "1"], capture_output=True, text=True)
    print("music2grid --check: " + ("parsed by the engine" if p.returncode == 0 else "ENGINE ERROR " + p.stderr.strip()), file=sys.stderr)
    return p.returncode


if __name__ == "__main__":
    sys.exit(main())
