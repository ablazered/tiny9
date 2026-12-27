enum { T_TITLE, T_RACE, T_MENU = 5, NSONG, TUNE_BYTES = 20000, LET_GO = 254, NOTHING = 255 };
static const char *const TUNE_NAME[NSONG] = {"NIGHT SHIFT", "HEADLIGHT FEVER", "TOLLGATE HEART", "OVERREV", "SODIUM", "PARKED UP"};
/* Tune format: header, instrument text, per-voice instrument and line start tables, bar lines. A line is 16 notes, then 16x(instr<<6 | vol-1). Note+128 is a slide. */
static u8 tune_[TUNE_BYTES]; static int tune_voices, tune_bars; static const u8 *tune_own, *tune_map, *tune_line;
static int tune_read(int n) {
    if (city_part(D_WAY + LEN(WAYS) * D_PER_WAY + n, tune_, sizeof tune_) < 100) return 0; tune_voices = tune_[1]; tune_bars = tune_[2]; tune_own = tune_ + 8 + (tune_[4] | tune_[5] << 8); tune_map = tune_own + tune_voices * 5; tune_line = tune_map + tune_voices * tune_bars; return 1;
}
static char song[50000]; static int song_n; static void sput(const char *s) { while (*s && song_n < (int)sizeof song - 1) song[song_n++] = *s++; song[song_n] = 0; }
static void snum(int v) { if (v > 9) snum(v / 10); const char c[2] = {(char)('0' + v % 10), 0}; sput(c); }
static u8 inst_is[16];
static void cell(int bar, int v, int step) {
    static const char N[12][3] = {"C-", "C#", "D-", "D#", "E-", "F-", "F#", "G-", "G#", "A-", "A#", "B-"}; const int l = tune_map[v * tune_bars + bar], swing = tune_[3]; const u8 *own = tune_own + v * 5, *q = tune_line + (own[4] + l) * 32 + step; const int note = l == NOTHING ? NOTHING : q[0];
    if (note == LET_GO) sput("==="); else if (note != NOTHING) { sput(N[(note & 127) % 12]); snum((note & 127) / 12); if (own[q[16] >> 6] != inst_is[v]) { sput(" "); snum(inst_is[v] = own[q[16] >> 6]); } if ((q[16] & 63) < 63) { sput(" v"); snum((q[16] & 63) + 1); } if (note & 128) sput(" 308"); } else if (!v || v == tune_voices - 1) sput("...");
    if (!v && swing >> 4 != (swing & 15)) { sput(" F0"); snum(step & 1 ? swing & 15 : swing >> 4); }
}
static int first_like(int bar) { int i = 0; for (;; i++) { int v = 0; while (v < tune_voices && tune_map[v * tune_bars + i] == tune_map[v * tune_bars + bar]) v++; if (v == tune_voices) return i; } }
static void song_bar(int bar) {
    if (bar < 0) { song_n = 0; sput("tracker\ntempo "); snum(tune_[0]); sput(" rows 4\n"); sput((const char *)tune_ + 8); return; }
    if (bar == tune_bars) { sput("order"); for (int i = 0; i < tune_bars; i++) { sput(" p"); snum(first_like(i)); } sput("\n"); return; }
    if (first_like(bar) != bar) return; sput("pattern p"); snum(bar); sput("\n"); memset(inst_is, 0, sizeof inst_is); for (int r = 0; r < 16; r++) for (int v = 0; v < tune_voices; v++) { cell(bar, v, r); sput(v < tune_voices - 1 ? "|" : "\n"); }
}
static int music_was = -1, last_on;
/* The old tune plays while the new tune is written over several calls. Returns 1 on the call that starts the new tune. */
static int song_is = -1, song_want, song_at = -1;
static int song_step(void) {
    static int at; if (song_want == song_is) return 0; if (song_at != song_want) { song_at = song_want; at = -1; if (!tune_read(song_want)) { song_is = song_want; return 1; } } for (int k = 0; k < 6 && at <= tune_bars; k++) song_bar(at++); if (at <= tune_bars) return 0;
    song_is = song_want; song_at = -1; if (music_play(song, song_n, 1) != 0) { static char e[160]; music_error(e, 159); printh(e); } music_mute(tune_voices - 1, 1); last_on = 0; music_was = -1; return 1;
}
