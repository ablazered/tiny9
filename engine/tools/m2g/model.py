import math
from dataclasses import dataclass, field

NOTE_NAMES = ["C-", "C#", "D-", "D#", "E-", "F-", "F#", "G-", "G#", "A-", "A#", "B-"]
GRID_LO, GRID_HI = 12, 119


def note_name(midi: int) -> str:
    return f"{NOTE_NAMES[midi % 12]}{midi // 12 - 1}"


@dataclass
class Note:
    t: float            # start, seconds
    dur: float
    pitch: int          # grid pitch (C-4 = 60), for drums the note of the drum class
    vol: int            # 1..64
    inst: str           # key into Source.insts
    drum: str = ""


@dataclass
class Part:
    name: str
    kind: str           # "pitched" | "drums"
    notes: list = field(default_factory=list)
    program: int = -1   # MIDI: the part's most used General MIDI program, else -1


@dataclass
class Source:
    parts: list
    insts: dict          # key -> inst parameter text ("wave=sq50 vol=0.5 ...")
    tempo: float         # source tempo in BPM (MIDI: first tempo)
    info: str = ""
    row_s: float = 0.0   # a module's dominant row time in seconds, else 0
    tempo_map: list = field(default_factory=list)   # MIDI tempo changes as [(t, bpm)], with t in the same time base as the notes


# decay/attack/release are in ms
PRESETS = {
    "piano": "wave=tri vol=0.6 decay=700 sustain=0.25 release=150",
    "mallet": "wave=tri vol=0.55 decay=250 sustain=0.1 release=100",
    "organ": "wave=sq50 vol=0.3 sustain=1 release=40",
    "guitar": "wave=tri vol=0.55 decay=400 sustain=0.3 release=80",
    "dist": "wave=saw vol=0.3 sustain=0.85 release=40",
    "bass": "wave=tri vol=0.8 sustain=0.85 release=40",
    "strings": "wave=saw vol=0.2 attack=40 sustain=0.8 release=120",
    "brass": "wave=saw vol=0.28 attack=16 sustain=0.8 release=60",
    "reed": "wave=sq25 vol=0.32 attack=10 sustain=0.8 release=50",
    "pipe": "wave=tri vol=0.55 attack=10 sustain=0.9 release=60",
    "lead": "wave=sq50 vol=0.35 sustain=0.9 release=40",
    "pad": "wave=tri vol=0.4 attack=80 sustain=0.8 release=200",
    "fx": "wave=sq50 vol=0.3 sustain=0.7 release=60",
}
GM_FAMILY = ["piano", "mallet", "organ", "guitar", "bass", "strings", "strings", "brass", "reed", "pipe", "lead", "pad", "pad", "fx", "guitar", "fx"]


def gm_preset(program: int) -> str:
    fam = program // 8
    if program in (46, 47):                  # harp, timpani
        return "mallet"
    if program in (29, 30, 84):              # overdriven guitar, distortion guitar, charang: buzzing sounds
        return "dist"
    return GM_FAMILY[fam]


# drum classes: grid note (noise clock rate), instrument text, lane (channel group)
DRUMS = {
    "kick": (36, "wave=tri vol=0.95 decay=140 sustain=0 release=10", 0),     # triangle wave, because the noise wave has no energy below 150 Hz
    "tom": (43, "wave=tri vol=0.8 decay=160 sustain=0 release=10", 0),
    "snare": (64, "wave=noise vol=0.6 decay=90 sustain=0 release=10", 1),
    "clap": (72, "wave=noise vol=0.5 decay=70 sustain=0 release=10", 1),
    "hat": (96, "wave=noise vol=0.3 decay=28 sustain=0 release=5", 2),
    "ohat": (92, "wave=noise vol=0.3 decay=140 sustain=0 release=10", 2),
    "crash": (86, "wave=noise vol=0.4 decay=380 sustain=0 release=20", 2),
}
DRUM_PRIORITY = ["kick", "snare", "crash", "ohat", "clap", "tom", "hat"]     # drum priority in one-channel (reduced) mode, highest first
GM_DRUM = {35: "kick", 36: "kick", 37: "clap", 38: "snare", 39: "clap", 40: "snare", 41: "tom", 42: "hat", 43: "tom", 44: "hat", 45: "tom", 46: "ohat",
           47: "tom", 48: "tom", 49: "crash", 50: "tom", 51: "ohat", 52: "crash", 53: "ohat", 54: "hat", 55: "crash", 56: "hat", 57: "crash", 59: "ohat"}
TOM_NOTE = {41: 38, 43: 41, 45: 44, 47: 47, 48: 50, 50: 53}


def drum_inst_key(cls: str) -> str:
    return "drum:" + cls


def add_drum_insts(insts: dict, classes) -> None:
    for c in set(classes):
        insts[drum_inst_key(c)] = DRUMS[c][1]


def best_tempo(row_s: float, rpb: int):
    """Return (tempo, speed, rpb) whose row, speed*10/(tempo*rpb) seconds, is closest to row_s."""
    best = None
    for speed in (6, 3, 4, 5, 7, 8, 9, 10, 12, 2, 1, 11):
        tempo = max(32, min(480, round(speed * 10 / (row_s * rpb))))
        err = abs(speed * 10 / (tempo * rpb) - row_s) / row_s
        if best is None or err < best[0] - 1e-4:
            best = (err, tempo, speed)
        if err < 1e-3:
            break
    return best[1], best[2]


KRUM_MAJ = [6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88]
KRUM_MIN = [6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17]


def estimate_key(notes) -> str:
    h = [0.0] * 12
    for n in notes:
        if not n.drum:
            h[n.pitch % 12] += n.dur
    if sum(h) == 0:
        return "unknown"
    best = None
    for tonic in range(12):
        for name, prof in (("major", KRUM_MAJ), ("minor", KRUM_MIN)):
            r = [h[(tonic + i) % 12] for i in range(12)]
            ma, mb = sum(r) / 12, sum(prof) / 12
            num = sum((a - ma) * (b - mb) for a, b in zip(r, prof))
            den = math.sqrt(sum((a - ma) ** 2 for a in r) * sum((b - mb) ** 2 for b in prof)) or 1
            if best is None or num / den > best[0]:
                best = (num / den, f"{NOTE_NAMES[tonic].rstrip('-')} {name}")
    return best[1]
