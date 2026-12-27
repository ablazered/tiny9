/* The tracker grid text format. The header line "ModPlug Tracker XM" and the compact cells (C-501v40A0F) of OpenMPT are accepted too. */
enum { TC_GRID_PATS = 255, TC_GRID_ORDER = 1024 };    /* A pattern index is a byte in the order list (0..254). */
enum { N_NONE = 0, N_OFF = 254, N_CUT = 255, V_NONE = 255, FX_NONE = 255 };
enum { SAMPLED_VOL = 128 };
typedef struct { uint8_t note, inst, vol, fx, fp; } gcell_t;
typedef struct { uint32_t first, rows; char name[12]; } gpat_t;

static struct {
    int tempo, rpb, speed, loop, nch, npat, norder, ncell, line, in_pat;
    uint8_t inst_set[TC_MUSIC_INST];
    int any_inst;
    uint8_t sampled[TC_MUSIC_INST];
    uint8_t used[TC_MUSIC_INST];
    gpat_t pat[TC_GRID_PATS];
    uint8_t order[TC_GRID_ORDER];
} G;
static gcell_t *gcells;
static uint32_t gcells_cap;
static uint32_t *gseen;                           /* Time of the first visit of each (order, row), in samples + 1. */
static uint32_t gseen_cap;
static void grid_free(void) {
    mus_resize(gcells, gcells_cap, 0); gcells = 0; gcells_cap = 0;
    mus_resize(gseen, gseen_cap, 0); gseen = 0; gseen_cap = 0;
}
static gcell_t *gcell(uint32_t i) { return &gcells[i]; }

static int gfail(const char *msg) { fail_at("tracker line ", G.line, ": "); err_add(msg); return -1; }
static int gfail_oom(const char *what) { oom(what); return -1; }
static int gfail_tok(int ch, const char *tok, int n, const char *why) {
    fail_at("tracker line ", G.line, ", channel "); err_num(ch); err_add(": cannot read \"");
    for (int i = 0; i < n && i < 12; i++) { char c[2] = { tok[i], 0 }; err_add(c); }
    err_add("\" - "); err_add(why);
    err_add(". A cell is: note instrument volume effect, e.g. C-4 01 v40 A0F (\"...\" for an empty field)");
    return -1;
}

static int is_sp(char c) { return c == ' ' || c == '\t' || c == '\r'; }
static int ichar(char c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int word_is(const char *s, int n, const char *w) { int i = 0; for (; w[i]; i++) if (i >= n || ichar(s[i]) != w[i]) return 0; return i == n; }

static const char *tok_next(const char **p, const char *end, int *len) {
    while (*p < end && is_sp(**p)) (*p)++;
    const char *s = *p;
    while (*p < end && !is_sp(**p)) (*p)++;
    *len = (int)(*p - s);
    return s;
}

static int parse_int(const char *s, int n, int *out) {
    int i = 0, neg = 0, v = 0;
    if (n > 0 && s[0] == '-') { neg = 1; i = 1; }
    if (i >= n) return 0;
    for (; i < n; i++) { if (s[i] < '0' || s[i] > '9') return 0; if (v < 100000000) v = v * 10 + (s[i] - '0'); }
    *out = neg ? -v : v;
    return 1;
}
static int parse_milli(const char *s, int n, int *out) {
    int dot = -1;
    for (int i = 0; i < n; i++) if (s[i] == '.') dot = i;
    int ip = 0, fp = 0, fd = 0;
    if (!parse_int(s, dot < 0 ? n : dot, &ip) && !(dot == 0)) return 0;
    for (int i = dot + 1; dot >= 0 && i < n && fd < 3; i++, fd++) { if (s[i] < '0' || s[i] > '9') return 0; fp = fp * 10 + s[i] - '0'; }
    while (fd++ < 3 && dot >= 0) fp *= 10;
    *out = clampi(ip, -8000, 8000) * 1000 + fp;
    return 1;
}
static int hexv(char c) { return c >= '0' && c <= '9' ? c - '0' : ichar(c) >= 'a' && ichar(c) <= 'f' ? ichar(c) - 'a' + 10 : -1; }

static int parse_wave(const char *s, int n) {
    static const char *const names[] = { "sq12", "sq25", "sq50", "sq75", "tri", "saw", "noise", "tab0", "tab1", "tab2", "tab3", "square", "pulse", "triangle" };
    static const uint8_t codes[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 2, 2, 4 };
    for (int i = 0; i < 14; i++) if (word_is(s, n, names[i])) return codes[i];
    return -1;
}

static int parse_inst(const char *p, const char *end) {
    int len, num;
    const char *t = tok_next(&p, end, &len);
    if (!parse_int(t, len, &num) || num < 1 || num > TC_MUSIC_INST) return gfail("inst needs a number 1..255, e.g. inst 1 wave=sq50 vol=0.7");
    uint8_t *b = sinst[num - 1];
    memset(b, 0, TC_SFX_BYTES);
    b[0] = TC_WAVE_SQ50; b[1] = 70; b[6] = 1; b[8] = 255; b[10] = 5;
    int vib = 0, rate = 6, set_dec = 0, set_sus = 0, set_vol = 0, own = -1;
    G.sampled[num - 1] = 0;
    while ((t = tok_next(&p, end, &len)), len) {
        int eq = 0, v = 0;
        while (eq < len && t[eq] != '=') eq++;
        const int bare = t[0] == '@', named = bare || (eq + 1 < len && t[eq + 1] == '@' && word_is(t, eq, "wave"));
        if (named) {
            const char *name = bare ? t + 1 : t + eq + 2;
            const int n = (int)(t + len - name), k = instrument_find(name, n);
            if (k < 0) { fail_at("tracker line ", G.line, ": "); instrument_unknown(name, n); return -1; }
            G.sampled[num - 1] = (uint8_t)(k + 1);
            continue;
        }
        if (eq == len || eq + 1 >= len) return gfail("an inst field is key=value, e.g. wave=sq50 vol=0.7 attack=2 decay=40 sustain=0.6 release=80");
        const char *val = t + eq + 1; int vn = len - eq - 1;
        if (word_is(t, eq, "wave")) { v = parse_wave(val, vn); if (v < 0) return gfail("wave is sq12 sq25 sq50 sq75 tri saw noise tab0..tab3"); b[0] = (uint8_t)v; continue; }
        if (!parse_milli(val, vn, &v)) return gfail("this inst value is not a number");
        if (word_is(t, eq, "vol")) { b[1] = (uint8_t)clampi(v * 255 / 1000, 0, 255); set_vol = 1; continue; }
        own = G.line;
        if (word_is(t, eq, "attack")) b[6] = (uint8_t)clampi(v / 2000, 0, 255);
        else if (word_is(t, eq, "decay")) { b[7] = (uint8_t)clampi(v / 4000, 0, 255); set_dec = 1; }
        else if (word_is(t, eq, "sustain")) { b[8] = (uint8_t)clampi(v * 255 / 1000, 0, 255); set_sus = 1; }
        else if (word_is(t, eq, "release")) b[10] = (uint8_t)clampi(v / 4000, 0, 255);
        else if (word_is(t, eq, "vibrato")) vib = clampi(v / 1000, 0, 15);
        else if (word_is(t, eq, "vibrato_rate")) rate = clampi(v / 2000, 0, 15);
        else return gfail("inst fields: wave vol attack decay sustain release vibrato vibrato_rate");
    }
    G.inst_set[num - 1] = 1; G.any_inst = 1;
    if (G.sampled[num - 1]) {
        slot_like(num - 1, G.sampled[num - 1] - 1, set_vol ? b[1] : SAMPLED_VOL);
        if (own > 0 && !err_len) { fail_at("warning: tracker line ", own, ": a shared instrument has its own envelope; of the fields only vol is used"); }
        return 0;
    }
    b[11] = (uint8_t)(vib << 4 | rate);
    if (b[0] == TC_WAVE_NOISE && !set_sus) {
        b[8] = 0;
        if (!set_dec) b[7] = 15;
    }
    return 0;
}

static int is_note_tok(const char *s, int n) {
    return n == 3 && ((s[0] >= 'A' && s[0] <= 'G') || (s[0] >= 'a' && s[0] <= 'g')) && (s[1] == '-' || s[1] == '#' || s[1] == 'b') && s[2] >= '0' && s[2] <= '9';
}
static int dots(const char *s, int n) { for (int i = 0; i < n; i++) if (s[i] != '.' && s[i] != '-') return 0; return n > 0; }

static int cell_note(const char *s, int n, uint8_t *out) {
    static const int semi[7] = { 9, 11, 0, 2, 4, 5, 7 };
    if (dots(s, n)) { *out = N_NONE; return 1; }
    if (n == 3 && s[0] == '=' && s[1] == '=' && s[2] == '=') { *out = N_OFF; return 1; }
    if (n == 3 && s[0] == '^' && s[1] == '^' && s[2] == '^') { *out = N_CUT; return 1; }
    if (!is_note_tok(s, n)) return 0;
    int m = semi[ichar(s[0]) - 'a'] + (s[1] == '#') - (s[1] == 'b');
    *out = (uint8_t)(12 * (s[2] - '0' + 1) + m + 1);
    return 1;
}
static int cell_inst(const char *s, int n, uint8_t *out) {
    int v;
    if (n == 2 && s[0] == '.' && s[1] == '.') { *out = 0; return 1; }
    if (n < 1 || n > 3 || !parse_int(s, n, &v) || v < 1 || v > TC_MUSIC_INST) return 0;
    *out = (uint8_t)v;
    return 1;
}
static int cell_vol(const char *s, int n, uint8_t *out) {
    int v;
    if (dots(s, n)) { *out = V_NONE; return 1; }
    if (n < 2 || n > 3 || ichar(s[0]) != 'v' || !parse_int(s + 1, n - 1, &v) || v < 0 || v > 64) return 0;
    *out = (uint8_t)v;
    return 1;
}
static int cell_fx(const char *s, int n, uint8_t *c, uint8_t *p) {
    if (dots(s, n) || (n == 3 && s[0] == '.' && s[1] == '0' && s[2] == '0')) { *c = FX_NONE; *p = 0; return 1; }
    if (n != 3 || hexv(s[1]) < 0 || hexv(s[2]) < 0) return 0;
    int ch = ichar(s[0]);
    *c = (uint8_t)(ch >= '0' && ch <= '9' ? ch - '0' : ch >= 'a' && ch <= 'z' ? ch - 'a' + 10 : 99);
    *p = (uint8_t)(hexv(s[1]) * 16 + hexv(s[2]));
    return *c < 36;
}

static int parse_cell(int ch, const char *p, const char *end, gcell_t *c) {
    const char *tk[5]; int tn[5], cnt = 0, len;
    const char *q = p;
    for (const char *t; (t = tok_next(&q, end, &len)), len; ) { if (cnt == 4) return gfail_tok(ch, t, len, "more than 4 fields"); tk[cnt] = t; tn[cnt++] = len; }
    c->note = N_NONE; c->inst = 0; c->vol = V_NONE; c->fx = FX_NONE; c->fp = 0;
    if (cnt == 1 && tn[0] == 11) { static const int at[4] = { 0, 3, 5, 8 }, ln[4] = { 3, 2, 3, 3 }; const char *base = tk[0]; cnt = 4; for (int i = 0; i < 4; i++) { tk[i] = base + at[i]; tn[i] = ln[i]; } }
    if (cnt == 4) {
        if (!cell_note(tk[0], tn[0], &c->note)) return gfail_tok(ch, tk[0], tn[0], "the note is like C-4, C#4, Eb3, === (release), ^^^ (cut) or ...");
        if (!cell_inst(tk[1], tn[1], &c->inst)) return gfail_tok(ch, tk[1], tn[1], "the instrument is 1..255 or ..");
        if (!cell_vol(tk[2], tn[2], &c->vol)) return gfail_tok(ch, tk[2], tn[2], "the volume is v0..v64 or ...");
        if (!cell_fx(tk[3], tn[3], &c->fx, &c->fp)) return gfail_tok(ch, tk[3], tn[3], "the effect is a command and two hex digits like A0F, or ...");
        return 0;
    }
    for (int i = 0; i < cnt; i++) {
        uint8_t dummy;
        if (dots(tk[i], tn[i])) continue;
        if (is_note_tok(tk[i], tn[i]) || (tn[i] == 3 && (tk[i][0] == '=' || tk[i][0] == '^'))) { if (!cell_note(tk[i], tn[i], &c->note)) return gfail_tok(ch, tk[i], tn[i], "not a note"); }
        else if (tn[i] <= 2 && cell_inst(tk[i], tn[i], &dummy)) c->inst = dummy;     /* A 3-digit token is read as an effect. Instruments above 99 need the full four-field cell. */
        else if (ichar(tk[i][0]) == 'v' && cell_vol(tk[i], tn[i], &c->vol)) continue;
        else if (!cell_fx(tk[i], tn[i], &c->fx, &c->fp)) return gfail_tok(ch, tk[i], tn[i], "not a note, instrument, volume or effect");
    }
    return 0;
}

static int pat_open(const char *name, int n) {
    if (G.npat >= TC_GRID_PATS) return gfail("more than 255 patterns (the order list names a pattern by a byte)");
    gpat_t *pt = &G.pat[G.npat++];
    pt->first = (uint16_t)G.ncell; pt->rows = 0;
    for (int i = 0; i < n && i < 11; i++) pt->name[i] = (char)ichar(name[i]);
    G.in_pat = 1;
    return 0;
}

static int add_row(const char *s, const char *end) {
    const char *bar = s;
    while (bar < end && *bar != '|') bar++;
    const char *p = s;
    if (bar < end) {
        const char *a = s;
        while (a < bar && (is_sp(*a) || *a == ':' || hexv(*a) >= 0)) a++;
        if (a == bar) p = bar;
    }
    if (p < end && *p == '|') p++;
    const char *e = end;
    while (e > p && is_sp(e[-1])) e--;
    if (e > p && e[-1] == '|') e--;
    if (!G.in_pat && pat_open("0", 1)) return -1;
    int ch = 0;
    for (const char *a = p;; ch++) {
        const char *b = a;
        while (b < e && *b != '|') b++;
        if (ch >= TC_MUSIC_TRACKS) return gfail("more than 16 channels in a row");
        void *g = gcells;
        if (mus_grow(&g, &gcells_cap, (uint64_t)(G.ncell + 1) * sizeof(gcell_t))) return gfail_oom("the tracker grid (rows x channels)");
        gcells = g;
        if (parse_cell(ch + 1, a, b, gcell((uint32_t)G.ncell))) return -1;
        if (gcell((uint32_t)G.ncell)->inst) G.used[gcell((uint32_t)G.ncell)->inst - 1] = 1;
        G.ncell++;
        if (b >= e) break;
        a = b + 1;
    }
    ch++;
    if (!G.nch) G.nch = ch;
    else if (ch != G.nch) { fail_at("tracker line ", G.line, ": this row has "); err_num(ch); err_add(" channels but the first row had "); err_num(G.nch); err_add(" (separate channels with |, use ... for an empty one)"); return -1; }
    G.pat[G.npat - 1].rows++;
    return 0;
}

static int set_num(const char *v, int n, int lo, int hi, int *out, const char *what) {
    int x;
    if (!parse_int(v, n, &x) || x < lo || x > hi) { fail_at("tracker line ", G.line, ": "); err_add(what); err_add(" is a number "); err_num(lo); err_add(".."); err_num(hi); return -1; }
    *out = x;
    return 0;
}

static int do_line(const char *p, const char *end) {
    int len;
    const char *q = p, *w = tok_next(&q, end, &len);
    if (!len) return 0;
    if (word_is(w, len, "modplug")) return 0;                                  /* OpenMPT's "ModPlug Tracker XM" first line. */
    if (word_is(w, len, "tracker") || word_is(w, len, "tempo") || word_is(w, len, "rows") || word_is(w, len, "speed") || word_is(w, len, "loop")) {
        q = p;
        for (const char *t; (t = tok_next(&q, end, &len)), len; ) {
            int eq = 0;
            while (eq < len && t[eq] != '=') eq++;
            const char *val = t + eq + 1; int vn = len - eq - 1;
            if (word_is(t, len, "tracker") || word_is(t, len, "loop")) { G.loop |= !word_is(t, len, "tracker"); continue; }
            if (!word_is(t, eq, "tempo") && !word_is(t, eq, "rows") && !word_is(t, eq, "speed")) return gfail("this line takes tempo N, rows N, speed N and loop");
            if (eq == len) val = tok_next(&q, end, &vn);
            int c = ichar(t[0]);
            if (set_num(val, vn, c == 't' ? 32 : 1, c == 't' ? 480 : c == 'r' ? 32 : 31, c == 't' ? &G.tempo : c == 'r' ? &G.rpb : &G.speed,
                        c == 't' ? "tempo" : c == 'r' ? "rows" : "speed")) return -1;
        }
        return 0;
    }
    if (word_is(w, len, "inst")) return parse_inst(q, end);
    if (word_is(w, len, "pattern")) {
        const char *a = tok_next(&q, end, &len);
        return pat_open(a, len);
    }
    if (word_is(w, len, "order")) {
        for (const char *t; (t = tok_next(&q, end, &len)), len; ) {
            int k = -1;
            for (int i = 0; i < G.npat; i++) if (word_is(t, len, G.pat[i].name)) k = i;
            if (k < 0 && !parse_int(t, len, &k)) k = -1;
            if (k < 0 || k >= G.npat) { fail_at("tracker line ", G.line, ": order names a pattern that is not defined above it: \""); for (int i = 0; i < len && i < 12; i++) { char c[2] = { t[i], 0 }; err_add(c); } err_add("\""); return -1; }
            if (G.norder >= TC_GRID_ORDER) return gfail("order is longer than 1024 entries");
            G.order[G.norder++] = (uint8_t)k;
        }
        return 0;
    }
    return add_row(p, end);
}

static int grid_is(const char *s, int n) {
    const char *end = s + n;
    while (s < end) {
        const char *e = s;
        while (e < end && *e != '\n') e++;
        const char *q = s; int len;
        const char *w = tok_next(&q, e, &len);
        if (len && *w != '#' && *w != ';' && !(len >= 2 && w[0] == '/' && w[1] == '/')) return word_is(w, len, "tracker") || word_is(w, len, "modplug");
        s = e + 1;
    }
    return 0;
}



static int grid_play(void);

static int grid_compile(const char *s, int n) {
    memset(&G, 0, sizeof G);
    grid_free();
    G.tempo = 120; G.rpb = 4; G.speed = 6; G.loop = S.loop;
    G.used[0] = 1;                                         /* A note without an instrument number plays instrument 1. */
    const char *end = s + n;
    while (s < end) {
        const char *e = s;
        while (e < end && *e != '\n') e++;
        G.line++;
        const char *a = s, *z = e;
        for (const char *c = a; c < z; c++) if (*c == ';' || (c + 1 < z && c[0] == '/' && c[1] == '/')) { z = c; break; }
        const char *f = a;
        while (f < z && is_sp(*f)) f++;
        if (f < z && *f == '#') z = f;
        { const char *t = a; int len; const char *w = tok_next(&t, z, &len); if (len == 3 && word_is(w, 3, "end")) break; }
        if (do_line(a, z)) return -1;
        s = e + 1;
    }
    if (!G.npat || !G.nch) return fail_s("tracker: no rows found. Write a header line \"tracker\" and then rows like  C-4 01 v40 ... | E-4 02 ... ...");
    if (!G.norder) for (int i = 0; i < G.npat; i++) G.order[G.norder++] = (uint8_t)i;
    int rc = grid_play();
    grid_free();
    for (int i = 0; !rc && i < TC_MUSIC_INST; i++) if (G.sampled[i] && G.used[i]) slot_load(i, G.sampled[i] - 1);      /* Do not read the text after this point: slot_load can unpack an instrument into the data() blob that holds the text. */
    return rc;
}

/* A tick is 10 / (tempo * rows) s. Effects use MOD/XM numbering. */
typedef struct {
    int inst, vol, pitch, target, active, cut_at, delay_at, arp_x, arp_y, pmode, pamt, mem1, mem2, mem3, slide, vib_on, vx, vy, last_hz4;
    gcell_t pend;
} gch_t;
static gch_t gc[TC_MUSIC_TRACKS];
static uint64_t gT, gtick;                        /* Clock and tick length, in samples * 65536. */
static int g_pat, g_row_no;

static uint32_t g_now(void) { return (uint32_t)(gT >> 16); }
static uint32_t q8_hz4(int q8) {
    int m = q8 >> 8, f = q8 & 255;
    uint32_t a = midi_hz4(m), b = midi_hz4(m + 1);
    return a + (uint32_t)(((int64_t)b - a) * f >> 8);
}
static void g_tick_len(int tempo, int rpb) { gtick = (uint64_t)TC_SAMPLE_RATE * 10 * 65536 / ((uint64_t)tempo * (uint64_t)rpb); }
static int gsim_fail(const char *msg, int n) {
    fail_s("tracker pattern \""); err_add(G.pat[g_pat].name); err_add("\" row "); err_num(g_row_no); err_add(": "); err_add(msg);
    if (n >= 0) err_num(n);
    return -1;
}

static int g_start(int c, int midi, int vol) {
    gch_t *h = &gc[c];
    h->pitch = h->target = midi * 256; h->vol = vol; h->active = 1;
    h->last_hz4 = (int)q8_hz4(h->pitch);
    return ev_add(g_now(), OP_NOTE, c, h->inst - 1, vol * 255 / 64, q8_hz4(h->pitch), 0);
}
static int g_pitch(int c, int q8) {
    gch_t *h = &gc[c];
    uint32_t hz4 = q8_hz4(q8);
    if (!h->active || (int)hz4 == h->last_hz4) return 0;
    h->last_hz4 = (int)hz4;
    return ev_add(g_now(), OP_PITCH, c, 0, 0, hz4, 0);
}
static int g_vol(int c, int v) {
    gch_t *h = &gc[c];
    h->vol = v < 0 ? 0 : v > 64 ? 64 : v;
    return h->active ? ev_add(g_now(), OP_VOL, c, 0, h->vol * 255 / 64, 0, 0) : 0;
}
static int mem(int *m, int fp) { if (fp) *m = fp; return *m; }

typedef struct { int jump, brk, tempo, speed; } grow_t;

static int g_row(int c, const gcell_t *x, grow_t *r) {
    gch_t *h = &gc[c];
    h->cut_at = h->delay_at = -1; h->arp_x = h->arp_y = h->pmode = h->slide = 0;
    int fx = x->fx, fp = x->fp, vib = 0;
    if (x->inst) {
        if (G.any_inst && !G.inst_set[x->inst - 1]) {
            gsim_fail("instrument ", x->inst); err_add(" is not defined; add a line  inst "); err_num(x->inst); err_add(" wave=sq50 vol=0.7");
            return -1;
        }
        h->inst = x->inst;
    }
    switch (fx) {
    case 0: if (fp) { h->arp_x = fp >> 4; h->arp_y = fp & 15; } break;
    case 1: h->pmode = 1; h->pamt = mem(&h->mem1, fp); break;
    case 2: h->pmode = 2; h->pamt = mem(&h->mem2, fp); break;
    case 3: h->pmode = 3; h->pamt = mem(&h->mem3, fp); break;
    case 4: vib = 1; if (fp >> 4) h->vx = fp >> 4; if (fp & 15) h->vy = fp & 15; break;
    case 10: h->slide = (fp >> 4) ? (fp >> 4) : -(fp & 15); break;
    case 11: r->jump = fp; break;
    case 13: r->brk = (fp >> 4) * 10 + (fp & 15); break;
    case 15: if (fp < 32) { if (fp) r->speed = fp; } else r->tempo = fp; break;
    case 14: if ((fp >> 4) == 0xC) h->cut_at = fp & 15; else if ((fp >> 4) == 0xD) h->delay_at = fp & 15; break;
    case 12: case FX_NONE: break;
    default: gsim_fail("effect not supported, command number ", fx); err_add(" (use 0 1 2 3 4 A B C D F EC ED)"); return -1;
    }
    int vol = x->vol != V_NONE ? x->vol : fx == 12 ? (fp > 64 ? 64 : fp) : 64;
    if (x->note == N_OFF) { h->active = 0; return ev_add(g_now(), OP_OFF, c, 0, 0, 0, 0); }
    if (x->note == N_CUT) { h->active = 0; return ev_add(g_now(), OP_STOP, c, 0, 0, 0, 0); }
    if (x->note) {
        if (!h->inst) h->inst = 1;
        if (h->pmode == 3 && h->active) {                    /* Tone portamento starts no new note. As in FastTracker 2, the volume column applies and an instrument number resets the volume to full. */
            h->target = (x->note - 1) * 256;
            if ((x->vol != V_NONE || x->inst) && g_vol(c, vol)) return -1;
        } else if (h->delay_at > 0) { h->pend = *x; h->pend.vol = (uint8_t)vol; }
        else if (g_start(c, x->note - 1, vol)) return -1;
    } else if (x->vol != V_NONE || fx == 12) { if (g_vol(c, vol)) return -1; }
    if (vib && h->vy && h->active) {
        uint32_t rate = (uint32_t)((uint64_t)h->vx * TC_SAMPLE_RATE * 65536 / 16 / gtick);
        if (ev_add(g_now(), OP_VIB, c, 0, 0, rate, h->vy * 7)) return -1;
        h->vib_on = 1;
    } else if (h->vib_on) { h->vib_on = 0; if (ev_add(g_now(), OP_VIB, c, 0, 0, 0, 0)) return -1; }
    return g_pitch(c, h->pitch);
}

static int g_tick(int c, int tick) {
    gch_t *h = &gc[c];
    if (h->delay_at == tick && h->pend.note) { int r = g_start(c, h->pend.note - 1, h->pend.vol); h->pend.note = 0; return r; }
    if (!h->active) return 0;
    if (h->cut_at == tick) { h->active = 0; return ev_add(g_now(), OP_STOP, c, 0, 0, 0, 0); }
    if (h->slide && g_vol(c, h->vol + h->slide)) return -1;
    int step = h->pamt * 16;
    if (h->pmode == 1) h->pitch += step;
    else if (h->pmode == 2) h->pitch -= step;
    else if (h->pmode == 3) h->pitch = h->target > h->pitch ? (h->target - h->pitch < step ? h->target : h->pitch + step)
                                                            : (h->pitch - h->target < step ? h->target : h->pitch - step);
    h->pitch = clampi(h->pitch, 0, 140 * 256);
    int arp = h->arp_x || h->arp_y ? (tick % 3 == 0 ? 0 : tick % 3 == 1 ? h->arp_x : h->arp_y) * 256 : 0;
    return g_pitch(c, h->pitch + arp);
}

static int grid_play(void) {
    int base[TC_GRID_ORDER + 1];
    uint64_t total = 0;
    for (int i = 0; i < G.norder; i++) { base[i] = (int)total; total += G.pat[G.order[i]].rows; if (total > 0x7fffffffu) return oom("the tracker row table"); }
    uint32_t seen_bytes = (uint32_t)total * 4u;
    if (!(gseen = mus_resize(0, 0, seen_bytes + 4u))) return oom("the tracker row table");
    gseen_cap = seen_bytes + 4u;
    memset(gc, 0, sizeof gc);
    memset(gseen, 0, seen_bytes);
    S.tempo0 = (uint32_t)G.tempo;
    if (S.n_trk < G.nch) S.n_trk = G.nch;
    int tempo = G.tempo, speed = G.speed, op = 0, row = 0;
    g_tick_len(tempo, G.rpb);
    gT = 0;
    for (;;) {
        if (op >= G.norder) { S.loop = G.loop; S.loop_at = 0; break; }
        const gpat_t *pt = &G.pat[G.order[op]];
        if ((uint32_t)row >= pt->rows) { op++; row = 0; continue; }
        if (gseen[base[op] + row]) { S.loop = 1; S.loop_at = gseen[base[op] + row] - 1; break; }
        gseen[base[op] + row] = g_now() + 1;
        g_pat = G.order[op]; g_row_no = row;
        grow_t r = { -1, -1, 0, 0 };
        for (int c = 0; c < G.nch; c++) if (g_row(c, gcell(pt->first + (uint32_t)row * (uint32_t)G.nch + (uint32_t)c), &r)) return -1;
        if (r.tempo) { tempo = r.tempo; g_tick_len(tempo, G.rpb); }
        if (r.speed) speed = r.speed;
        for (int tick = 0; tick < speed; tick++) {
            if (tick) for (int c = 0; c < G.nch; c++) if (g_tick(c, tick)) return -1;
            gT += gtick;
        }
        if (r.jump >= 0) { op = r.jump; row = r.brk >= 0 ? r.brk : 0; }
        else if (r.brk >= 0) { op++; row = r.brk; }
        else row++;
    }
    if (g_now() > S.len) S.len = g_now();
    return 0;
}
