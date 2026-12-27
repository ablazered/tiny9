"""Drums are named by the GM percussion map."""
import math
from .model import note_name
from . import midi, tracker

GM = ("Acoustic Grand Piano,Bright Acoustic Piano,Electric Grand Piano,Honky-tonk Piano,Electric Piano 1,Electric Piano 2,Harpsichord,Clavinet,"
      "Celesta,Glockenspiel,Music Box,Vibraphone,Marimba,Xylophone,Tubular Bells,Dulcimer,Drawbar Organ,Percussive Organ,Rock Organ,Church Organ,"
      "Reed Organ,Accordion,Harmonica,Tango Accordion,Nylon Guitar,Steel Guitar,Jazz Guitar,Clean Guitar,Muted Guitar,Overdriven Guitar,"
      "Distortion Guitar,Guitar Harmonics,Acoustic Bass,Finger Bass,Pick Bass,Fretless Bass,Slap Bass 1,Slap Bass 2,Synth Bass 1,Synth Bass 2,"
      "Violin,Viola,Cello,Contrabass,Tremolo Strings,Pizzicato Strings,Orchestral Harp,Timpani,String Ensemble 1,String Ensemble 2,Synth Strings 1,"
      "Synth Strings 2,Choir Aahs,Voice Oohs,Synth Voice,Orchestra Hit,Trumpet,Trombone,Tuba,Muted Trumpet,French Horn,Brass Section,Synth Brass 1,"
      "Synth Brass 2,Soprano Sax,Alto Sax,Tenor Sax,Baritone Sax,Oboe,English Horn,Bassoon,Clarinet,Piccolo,Flute,Recorder,Pan Flute,Blown Bottle,"
      "Shakuhachi,Whistle,Ocarina,Lead 1 (square),Lead 2 (sawtooth),Lead 3 (calliope),Lead 4 (chiff),Lead 5 (charang),Lead 6 (voice),Lead 7 (fifths),"
      "Lead 8 (bass + lead),Pad 1 (new age),Pad 2 (warm),Pad 3 (polysynth),Pad 4 (choir),Pad 5 (bowed),Pad 6 (metallic),Pad 7 (halo),Pad 8 (sweep),"
      "FX 1 (rain),FX 2 (soundtrack),FX 3 (crystal),FX 4 (atmosphere),FX 5 (brightness),FX 6 (goblins),FX 7 (echoes),FX 8 (sci-fi),Sitar,Banjo,"
      "Shamisen,Koto,Kalimba,Bagpipe,Fiddle,Shanai,Tinkle Bell,Agogo,Steel Drums,Woodblock,Taiko Drum,Melodic Tom,Synth Drum,Reverse Cymbal,"
      "Guitar Fret Noise,Breath Noise,Seashore,Bird Tweet,Telephone Ring,Helicopter,Applause,Gunshot").split(",")
GM_DRUMS = {35: "Acoustic Bass Drum", 36: "Bass Drum", 37: "Side Stick", 38: "Snare", 39: "Hand Clap", 40: "Electric Snare", 41: "Low Floor Tom",
            42: "Closed Hi-Hat", 43: "High Floor Tom", 44: "Pedal Hi-Hat", 45: "Low Tom", 46: "Open Hi-Hat", 47: "Low-Mid Tom", 48: "Hi-Mid Tom",
            49: "Crash 1", 50: "High Tom", 51: "Ride 1", 52: "Chinese Cymbal", 53: "Ride Bell", 54: "Tambourine", 55: "Splash", 56: "Cowbell",
            57: "Crash 2", 58: "Vibraslap", 59: "Ride 2", 60: "Hi Bongo", 61: "Low Bongo", 62: "Mute Hi Conga", 63: "Open Hi Conga", 64: "Low Conga",
            65: "High Timbale", 66: "Low Timbale", 67: "High Agogo", 68: "Low Agogo", 69: "Cabasa", 70: "Maracas", 71: "Short Whistle",
            72: "Long Whistle", 73: "Short Guiro", 74: "Long Guiro", 75: "Claves", 76: "Hi Wood Block", 77: "Low Wood Block", 78: "Mute Cuica",
            79: "Open Cuica", 80: "Mute Triangle", 81: "Open Triangle"}
KEYS = ["Cb", "Gb", "Db", "Ab", "Eb", "Bb", "F", "C", "G", "D", "A", "E", "B", "F#", "C#"]


def dump_midi(path, start=0.0, seconds=None):
    fmt, div, tracks = midi.read_tracks(path)
    tempos = sorted({(t, a) for tr in tracks for t, k, a, _, _ in tr if k == "tempo"})
    if not tempos or tempos[0][0] > 0:
        tempos.insert(0, (0, 500000))

    def sec(tick):
        s, last, us = 0.0, 0, tempos[0][1]
        for tt, u in tempos[1:]:
            if tt >= tick: break
            s += (tt - last) * us / div / 1e6; last, us = tt, u
        return s + (tick - last) * us / div / 1e6
    end = start + seconds if seconds else 1e12
    inside = lambda tick: start - 1e-9 <= sec(tick) < end
    out = [f"# music2grid dump of {path.split('/')[-1]}: MIDI format {fmt}, {len(tracks)} tracks, {div} ticks per beat",
           "# beat = quarter notes from the start of the file; sec = seconds through the tempo map; len in beats; vel 1..127",
           "# notes with the same beat sound together (a chord); C-4 is middle C (MIDI 60)" + (f"; window {start:g}..{end:g} s" if seconds or start else "")]
    glob = sorted({(t, k, a, b) for tr in tracks for t, k, a, b, _ in tr if k in ("tempo", "meter", "key")})
    for t, k, a, b in glob:
        if not inside(t) and t > 0: continue
        if k == "tempo": out.append(f"tempo  beat {t / div:9.3f}  sec {sec(t):8.3f}  bpm {60e6 / a:.2f}")
        elif k == "meter": out.append(f"meter  beat {t / div:9.3f}  {a}/{b}")
        else: out.append(f"key    beat {t / div:9.3f}  {KEYS[a + 7] if -7 <= a <= 7 else a} {'minor' if b else 'major'}")
    for ti, tr in enumerate(tracks):
        name = next((a for _, k, a, _, _ in tr if k == "name"), "")
        by_ch = {}
        for e in sorted(tr, key=lambda e: (e[0], e[1] != "off")):
            if e[1] in ("on", "off", "prog", "cc", "bend"): by_ch.setdefault(e[2], []).append(e)
        for ch, evs in sorted(by_ch.items()):
            notes, open_, other, prog = [], {}, [], None
            for tick, k, a, b, c in evs:
                if k == "on":
                    if (a, b) in open_: notes.append((*open_.pop((a, b)), tick))
                    open_[(a, b)] = (tick, b, c)
                elif k == "off" and (a, b) in open_:
                    notes.append((*open_.pop((a, b)), tick))
                elif k == "prog":
                    other.append((tick, f"program {b} {GM[b] if ch != 9 else 'drum kit'}"))
                    prog = b if prog is None else prog
                elif k == "cc" and inside(tick):
                    other.append((tick, {7: "volume", 10: "pan", 11: "expression", 64: "sustain pedal"}[b] + f" {c}"))
                elif k == "bend" and inside(tick):
                    other.append((tick, f"pitch bend {b:+d} (of 8192)"))
            for tick, p, v in open_.values(): notes.append((tick, p, v, tick + div))
            seen = set(); other = [o for o in other if not (o in seen or seen.add(o))]
            notes = [n for n in notes if inside(n[0])]
            if not notes: continue
            kind = "drums (GM percussion)" if ch == 9 else f"program {prog or 0} {GM[prog or 0]}"
            out.append(f"\ntrack {ti + 1} \"{name}\" channel {ch + 1}: {kind}, {len(notes)} notes")
            rows = [(t, f"{t / div:g} {sec(t):.3f} {(GM_DRUMS.get(p, 'drum').replace(' ', '') + f'({p})') if ch == 9 else note_name(p)} {v} {round((e - t) / div, 3):g}")
                    for t, p, v, e in sorted(notes)] + [(t, f"{t / div:g} {sec(t):.3f} * {txt}") for t, txt in other if inside(t) or t == 0]
            out.append("# beat sec note vel len")
            out += [r for _, r in sorted(rows, key=lambda x: x[0])]
    return "\n".join(out) + "\n"


FX = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ"


def dump_module(path, start=0.0, seconds=None):
    m = tracker.parse_module(path)
    end = start + seconds if seconds else 1e12
    visits = tracker.walk(m, end)
    im = tracker.InstMap(m)
    out = [f"# music2grid dump of {path.split('/')[-1]}: {m.kind} \"{m.title}\", {m.nch} channels, speed {m.speed}, bpm {m.bpm}",
           "# a row lasts speed*2.5/bpm s; beat = rows/4 from the start; every cell that does something, per channel",
           "# note: C-4 = middle C as written in the module (the sample's own pitch is in the instrument list); vol: volume column (v0..v64);",
           "#   fx: effect and parameter in hex (MOD/XM numbering); === = note off" + (f"; window {start:g}..{end:g} s" if seconds or start else ""),
           "", "instruments (number, name, samples; analysis: pitched wave and sounding offset in semitones, or drum class):"]
    for i, it in enumerate(m.ins, 1):
        if not it.samples: continue
        g = im.get(i, 49)
        desc = "silent" if not g else (f"drum {g[2]}" if g[2] else f"pitched, sounds {g[1] - 11:+d} semitones from the written note, synth: {im.insts[g[0]]}")
        name = "".join(ch for ch in it.name if " " <= ch <= "~").strip()
        out.append(f"  {i:2d} \"{name}\" {len(it.samples)} sample(s): {desc}")
    row_t, chans = [], {c: [] for c in range(m.nch)}
    t, speed, bpm = 0.0, m.speed, m.bpm
    rowno = 0
    for op, pi, first, nrows, st, speed, bpm in visits:
        t = st
        for r in range(first, first + nrows):
            for c, (note, ins, vol, fx, par) in enumerate(m.patterns[pi][r]):
                if (note or ins or vol or fx or par) and start <= t < end:
                    nm = "===" if note == 97 else note_name(note + 11) if note else "..."
                    vs = f"v{vol - 16}" if 0x10 <= vol <= 0x50 else (f"vc{vol:02X}" if vol else "...")
                    fs = f"{FX[fx]}{par:02X}" if (fx, par) != (0, 0) else "..."
                    chans[c].append(f"{rowno / 4:g} {t:.3f} {op}:{r} {nm} {f'{ins:02d}' if ins else '..'} {vs} {fs}")
            for (_, _, _, fx, par) in m.patterns[pi][r]:
                if fx == 15 and par:
                    if par < 32: speed = par
                    else: bpm = par
            t += speed * 2.5 / bpm; rowno += 1
    for c, lines in chans.items():
        if lines:
            out += [f"\nchannel {c + 1}: {len(lines)} cells", "# beat sec order:row note inst vol fx"] + lines
    return "\n".join(out) + "\n"
