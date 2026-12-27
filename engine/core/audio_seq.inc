/* The music sequencer: an event list timed in audio samples, one synth voice per track. One clock drives all tracks, so they cannot drift apart. */
enum { OP_NOTE, OP_END, OP_OFF, OP_PITCH, OP_VOL, OP_VIB, OP_SLIDE, OP_STOP, OP_REG, OP_WAVE };

typedef struct { uint32_t at; uint16_t hz4, aux; uint8_t op, trk, inst, vol; } sev_t;   /* hz4 is in quarter hertz. aux is the argument of op. */
struct instrument;
struct sample;
typedef struct {
    struct instrument *ins;
    struct sample *sam;
    uint32_t hz4, per_hz4, step, at, frac; /* hz4, per_hz4: pitch. step: file samples per output sample, * 65536. at, frac: position in the sample. */
    uint32_t t;
    uint32_t lfo, lfo_inc;
    int32_t amp, amp_step, before, last, click;
    int vol, level, fade, blk;
    uint16_t vib_pm;
    uint8_t on, cut;
} svoice_t;
typedef struct { voice_t v; int base_vol, gain, mute; uint16_t note_id; uint8_t inst; } strack_t;

/* Music memory comes from the program's memory (arena.h tc_arena_music). A new song or module gives the memory of the old one back. */
#include "arena.h"
static sev_t *sev;
static uint32_t sev_cap;
static uint8_t sinst[TC_MUSIC_INST][TC_SFX_BYTES];
static strack_t strk[TC_MUSIC_TRACKS];
static svoice_t *svs;                      /* One per track. Plays when the slot of the note has samples, otherwise the strk voice plays. */
static uint8_t slot_bank[TC_MUSIC_INST];   /* For a slot with samples: index in sbank + 1. 0: the synth voice of sinst. */
static struct instrument *sbank[TC_MUSIC_SAMPLED];
static uint8_t bank_of[TC_MUSIC_SAMPLED];
static int n_bank;
static void sv_start(svoice_t *v, struct instrument *ins, uint32_t hz4, int vol, int level);
static void sv_pitch(svoice_t *v, uint32_t hz4);
static void sv_release(svoice_t *v);
static void sv_cut(svoice_t *v);
static int32_t sv_sample(svoice_t *v);
static struct {
    int n_ev, n_trk, loop, playing, building, unsorted, wrapped;
    uint32_t tempo0, len, loop_at;
    uint32_t last[TC_MUSIC_TRACKS];        /* build: time of the latest event of each track. An event with a smaller time makes go() sort the events. */
    uint16_t serial[TC_MUSIC_TRACKS];      /* build: id of the latest note on each track. An end event ends only the note with the matching id. */
    uint64_t tq[TC_MUSIC_TRACKS];
    uint64_t pos, rate;
    int cur[TC_MUSIC_TRACKS];
    int master, fade_n, fade_left;
    int hold;
} S;
static char err_text[120];
static int song_serial;
static int err_len;

static int fail_s(const char *a) { err_len = 0; err_text[0] = 0; for (; *a && err_len < (int)sizeof err_text - 1; a++) err_text[err_len++] = *a; err_text[err_len] = 0; return -1; }
static void err_add(const char *a) { for (; *a && err_len < (int)sizeof err_text - 1; a++) err_text[err_len++] = *a; err_text[err_len] = 0; }
static void err_num(int v) {
    char t[12]; int n = 0; unsigned u = v < 0 ? 0u - (unsigned)v : (unsigned)v;
    if (v < 0) err_add("-");
    do { t[n++] = (char)('0' + u % 10); u /= 10; } while (u);
    while (n) { char c[2] = { t[--n], 0 }; err_add(c); }
}
static int fail_at(const char *a, int n, const char *b) { fail_s(a); err_num(n); err_add(b); return -1; }

int tc_music_error(uint8_t *o, int o_len) {
    for (int i = 0; i < o_len; i++) o[i] = i < err_len ? (uint8_t)err_text[i] : 0;
    return 0;
}

static void default_inst(int t) {
    memset(sinst[t], 0, TC_SFX_BYTES);
    sinst[t][0] = TC_WAVE_SQ50; sinst[t][1] = 70; sinst[t][6] = 1; sinst[t][8] = 255; sinst[t][10] = 5;
}

static void seq_silence(void) {
    for (int t = 0; t < TC_MUSIC_TRACKS; t++) { voice_release(&strk[t].v); if (svs) sv_release(&svs[t]); }
}

static int oom(const char *what) {
    fail_s("out of memory for "); err_add(what); err_add(": the program holds the rest of its memory (an event takes 12 bytes); shorten the song or use fewer tracks");
    return -1;
}

static size_t music_bytes;
static uint32_t music_peak;
uint32_t tc_music_peak(void) { return music_peak; }
static void *mus_resize(void *p, size_t old, size_t n) {
    void *q = tc_arena_music(p, old, n);
    if (!q && n) return 0;
    music_bytes += n - old;
    if (music_bytes > music_peak) music_peak = (uint32_t)music_bytes;
    return q;
}
static int mus_grow(void **p, uint32_t *cap, uint64_t need) {
    if (need <= *cap) return 0;
    if (need > 0x7fffffffu) return -1;
    uint64_t want[3] = { *cap < 1024 ? 1536 : (uint64_t)*cap + *cap / 2, need + need / 8, need };
    for (int i = 0; i < 3; i++) {
        if (want[i] < need || want[i] > 0x7fffffffu) continue;
        void *q = mus_resize(*p, *cap, (size_t)want[i]);
        if (q) { *p = q; *cap = (uint32_t)want[i]; return 0; }
    }
    return -1;
}
static void str_free(void);
static void grid_free(void);
static void mod_free(void);
static void music_free(void) {
    mus_resize(sev, sev_cap, 0); sev = 0; sev_cap = 0; S.n_ev = 0;
    str_free();
    grid_free();
    if (svs) { mus_resize(svs, TC_MUSIC_TRACKS * sizeof *svs, 0); svs = 0; }
    memset(slot_bank, 0, sizeof slot_bank);
    n_bank = 0;
    mod_free();
}

static int ev_add(uint32_t at, int op, int trk, int inst, int vol, uint32_t hz4, int aux) {
    void *p = sev;
    if (mus_grow(&p, &sev_cap, (uint64_t)(S.n_ev + 1) * sizeof(sev_t))) return oom("music events");
    sev = p;
    sev_t *e = &sev[S.n_ev++];
    e->at = at; e->op = (uint8_t)op; e->trk = (uint8_t)trk; e->inst = (uint8_t)inst; e->vol = (uint8_t)vol;
    e->hz4 = (uint16_t)(hz4 > 65535 ? 65535 : hz4); e->aux = (uint16_t)aux;
    if (op == OP_NOTE) { if (++S.serial[trk] == 0) S.serial[trk] = 1; e->aux = S.serial[trk]; }
    else if (op == OP_END) e->aux = S.serial[trk];          /* Ends the last note added on the track, not the note that plays at that time. */
    if (trk >= S.n_trk) S.n_trk = trk + 1;
    if (at > S.len) S.len = at;
    if (at < S.last[trk]) S.unsorted = 1; else S.last[trk] = at;
    return 0;
}

/* Stable in-place sort by time, without scratch memory (blocks of 16 by insertion, then SymMerge). Every track keeps the written order. */
static void ev_swap(int i, int j) { sev_t t = sev[i]; sev[i] = sev[j]; sev[j] = t; }
static void ev_reverse(int a, int b) { for (b--; a < b; a++, b--) ev_swap(a, b); }
static void ev_rotate(int a, int m, int b) { ev_reverse(a, m); ev_reverse(m, b); ev_reverse(a, b); }
static void ev_symmerge(int a, int m, int b) {
    if (m - a == 1) {
        int i = m, j = b;
        while (i < j) { int h = (i + j) / 2; if (sev[h].at < sev[a].at) i = h + 1; else j = h; }
        for (int k = a; k < i - 1; k++) ev_swap(k, k + 1);
        return;
    }
    if (b - m == 1) {
        int i = a, j = m;
        while (i < j) { int h = (i + j) / 2; if (!(sev[m].at < sev[h].at)) i = h + 1; else j = h; }
        for (int k = m; k > i; k--) ev_swap(k, k - 1);
        return;
    }
    int mid = (a + b) / 2, n = mid + m, start, r;
    if (m > mid) { start = n - b; r = mid; } else { start = a; r = m; }
    int p = n - 1;
    while (start < r) { int c = (start + r) / 2; if (!(sev[p - c].at < sev[c].at)) start = c + 1; else r = c; }
    int end = n - start;
    if (start < m && m < end) ev_rotate(start, m, end);
    if (a < start && start < mid) ev_symmerge(a, start, mid);
    if (mid < end && end < b) ev_symmerge(mid, end, b);
}
static void ev_sort(void) {
    const int B = 16, n = S.n_ev;
    for (int a = 0; a < n; a += B) {
        int e = a + B < n ? a + B : n;
        for (int i = a + 1; i < e; i++) for (int j = i; j > a && sev[j].at < sev[j - 1].at; j--) ev_swap(j, j - 1);
    }
    for (int bs = B; bs < n; bs *= 2) {
        int a = 0;
        for (; a + 2 * bs <= n; a += 2 * bs) ev_symmerge(a, a + bs, a + 2 * bs);
        if (a + bs < n) ev_symmerge(a, a + bs, n);
    }
}

static void seq_apply(const sev_t *e) {
    strack_t *t = &strk[e->trk];
    voice_t *v = &t->v;
    svoice_t *s = svs ? &svs[e->trk] : 0;
    if (e->op == OP_NOTE || e->op == OP_REG) {
        const int bank = slot_bank[e->inst];
        if (bank && !t->mute) {
            if (e->op == OP_NOTE || !s->ins || !s->on || t->inst != e->inst) { sv_start(s, sbank[bank - 1], e->hz4, e->vol, sinst[e->inst][1]); t->note_id = e->aux; t->inst = e->inst; v->phase = PH_OFF; }
            else { sv_pitch(s, e->hz4); s->vol = e->vol; }
        }
        if (bank) return;
        if (s) sv_cut(s);
    } else if (slot_bank[t->inst]) {
        switch (e->op) {
        case OP_END: if (e->aux == t->note_id) sv_release(s); break;
        case OP_OFF: sv_release(s); break;
        case OP_PITCH: sv_pitch(s, e->hz4); break;
        case OP_VOL: s->vol = e->vol; break;
        case OP_VIB: s->vib_pm = e->aux; s->lfo_inc = (uint32_t)((uint64_t)e->hz4 * 4294967296ull / 4 / TC_SAMPLE_RATE); break;
        case OP_STOP: sv_cut(s); break;
        default: break;
        }
        return;
    }
    switch (e->op) {
    case OP_NOTE:
        if (t->mute) break;
        t->note_id = e->aux; t->inst = e->inst;
        voice_load(v, sinst[e->inst], 1);
        t->base_vol = v->vol;
        v->vol = (uint8_t)(t->base_vol * e->vol / 255);
        voice_pitch(v, e->hz4);
        break;
    case OP_END: if (e->aux == t->note_id) voice_release(v); break;
    case OP_OFF: voice_release(v); break;
    case OP_REG:
        if (t->mute) break;
        if (v->phase == PH_OFF || v->phase == PH_RELEASE || t->inst != e->inst) { t->inst = e->inst; voice_load(v, sinst[e->inst], 1); t->base_vol = v->vol; }
        v->vol = (uint8_t)(t->base_vol * e->vol / 255);
        voice_pitch(v, e->hz4);
        break;
    case OP_WAVE: if (e->aux <= TC_WAVE_TAB0 + TC_WAVE_TABLES - 1) v->wave = (uint8_t)e->aux; break;
    case OP_PITCH: voice_pitch(v, e->hz4); break;
    case OP_VOL: v->vol = (uint8_t)(t->base_vol * e->vol / 255); break;
    case OP_VIB:
        v->vib_pm = e->aux;
        v->lfo_inc = (uint32_t)((uint64_t)e->hz4 * 4294967296ull / 4 / TC_SAMPLE_RATE);
        break;
    case OP_SLIDE: v->slide_blk = (int32_t)((int64_t)(int16_t)e->aux * 65536 * BLOCK / TC_SAMPLE_RATE); break;
    default: v->phase = PH_OFF; break;
    }
}

/* 8-byte LE record: u16 sample delta, u8 track|op<<4, vol, inst (0: own), aux (wave), u16 quarter Hz. op: 0 on, 1 off, 2 reg, 3 wave, 7 rest */
enum { REC = 8 };
static struct { uint8_t *p; int n, cur; uint32_t at; } ST;
static void str_free(void) { mus_resize(ST.p, (size_t)ST.n * REC, 0); memset(&ST, 0, sizeof ST); }

static int str_event(int i, uint32_t at, sev_t *e) {
    static const uint8_t ops[] = { OP_NOTE, OP_OFF, OP_REG, OP_WAVE };
    const uint8_t *r = ST.p + (size_t)i * REC;
    if (r[2] >> 4 == 7) return 0;
    e->at = at; e->op = ops[r[2] >> 4]; e->trk = r[2] & 15; e->vol = r[3];
    e->inst = r[4] ? (uint8_t)(r[4] - 1) : e->trk; e->aux = r[5]; e->hz4 = (uint16_t)(r[6] | r[7] << 8);
    return 1;
}
static void str_step(void) {
    if (++ST.cur < ST.n) ST.at += ST.p[(size_t)ST.cur * REC] | ST.p[(size_t)ST.cur * REC + 1] << 8;
}
static void str_seek(uint32_t from) {
    ST.cur = 0; ST.at = ST.n ? (uint32_t)(ST.p[0] | ST.p[1] << 8) : 0;
    while (ST.cur < ST.n && ST.at < from) str_step();
}
static int str_due(void) { return ST.cur < ST.n && ((uint64_t)ST.at << 16) <= S.pos; }

int tc_music_stream(const uint8_t *b, int len) {
    if (!S.building) return fail_s("music: no song is being described (call music_begin first)");
    if (ST.n) return fail_s("music: this song already has a stream");
    if (len < 0 || len % REC) return fail_at("music_stream: the data is ", len, " bytes; a record is 8 bytes");
    uint64_t t = 0; int trk = 0;
    for (int i = 0; i < len / REC; i++) {
        const uint8_t *r = b + (size_t)i * REC;
        t += (uint64_t)(r[0] | r[1] << 8);
        int op = r[2] >> 4;
        if (op > 3 && op != 7) { fail_at("music_stream: record ", i + 1, " has op "); err_num(op); err_add(" (0 note, 1 release, 2 reg, 3 wave, 7 rest)"); return -1; }
        if (r[4] > TC_MUSIC_INST) return fail_at("music_stream: record ", i + 1, " names an instrument above the table size");
        if (op == 3 && r[5] > TC_WAVE_TAB0 + TC_WAVE_TABLES - 1) return fail_at("music_stream: record ", i + 1, " has a wave above 10");
        if ((r[2] & 15) >= trk) trk = (r[2] & 15) + 1;
    }
    if (t > 0x7fffffffu) return fail_s("music_stream: the stream is longer than 27 hours");
    if (!len) return 0;
    uint8_t *own = mus_resize(0, 0, (size_t)len);
    if (!own) return fail_at("out of memory for the music stream: it takes ", len, " bytes of the program's memory");
    memcpy(own, b, (size_t)len);
    ST.p = own; ST.n = len / REC;
    if (trk > S.n_trk) S.n_trk = trk;
    if ((uint32_t)t > S.len) S.len = (uint32_t)t;
    return 0;
}

static void seq_cursors(uint32_t from) {
    str_seek(from);
    for (int t = 0; t < S.n_trk; t++) {
        int i = 0;
        while (i < S.n_ev && (sev[i].trk != t || sev[i].at < from)) i++;
        S.cur[t] = i;
    }
}
static void cur_advance(int t) {
    int i = S.cur[t] + 1;
    while (i < S.n_ev && sev[i].trk != t) i++;
    S.cur[t] = i;
}

static int seq_span(int n) {
    if (!S.playing || S.hold) return n;
    for (int t = 0; t < S.n_trk; t++)
        while (S.cur[t] < S.n_ev && ((uint64_t)sev[S.cur[t]].at << 16) <= S.pos) { seq_apply(&sev[S.cur[t]]); cur_advance(t); }
    while (str_due()) { sev_t e; if (str_event(ST.cur, ST.at, &e)) seq_apply(&e); str_step(); }
    uint64_t next = (uint64_t)S.len << 16;
    if (ST.cur < ST.n && ((uint64_t)ST.at << 16) < next) next = (uint64_t)ST.at << 16;
    for (int t = 0; t < S.n_trk; t++)
        if (S.cur[t] < S.n_ev && ((uint64_t)sev[S.cur[t]].at << 16) < next) next = (uint64_t)sev[S.cur[t]].at << 16;
    uint64_t c = (next - S.pos + S.rate - 1) / S.rate;
    return c < 1 ? 1 : c > (uint64_t)n ? n : (int)c;
}

static void seq_advance(int c) {
    if (S.hold) return;
    if (S.fade_n) {
        S.fade_left -= c;
        if (S.fade_left <= 0) { S.fade_n = 0; tc_music_stop(0); return; }
    }
    if (!S.playing) return;
    S.pos += (uint64_t)c * S.rate;
    if (S.pos < ((uint64_t)S.len << 16)) return;
    if (!S.loop || S.len <= S.loop_at) { S.playing = 0; seq_silence(); return; }
    S.pos -= (uint64_t)(S.len - S.loop_at) << 16;
    S.wrapped = 1;
    seq_cursors((uint32_t)(S.pos >> 16));
}

static int32_t music_gain(int track_gain) {
    int g = track_gain * S.master >> 8;
    if (S.fade_n) g = g * S.fade_left / S.fade_n;
    return g;
}

static int32_t seq_sample(void) {
    int32_t mix = 0;
    if (S.hold) return 0;
    for (int t = 0; t < S.n_trk; t++) {
        voice_t *v = &strk[t].v;
        svoice_t *sv = svs && svs[t].ins ? &svs[t] : 0;
        if (v->phase == PH_OFF && !sv) continue;
        int32_t s = (v->phase != PH_OFF ? voice_sample(v) : 0) + (sv ? sv_sample(sv) : 0);
        int g = music_gain(strk[t].gain);
        mix += g == 256 ? s : s * g >> 8;
    }
    return mix;
}

static int seq_active_tracks(void) {
    int n = 0;
    if (S.hold) return 0;
    for (int t = 0; t < S.n_trk; t++) n += (strk[t].v.phase != PH_OFF) + (svs && svs[t].ins ? 2 : 0);      /* A voice with samples costs as much as a channel of a module. */
    return n;
}

int tc_music_begin(int tempo, int loop) {
    tc_music_stop(0);
    jingle_stop();
    music_free();
    memset(&S, 0, sizeof S); memset(&ST, 0, sizeof ST);
    S.master = 256; S.rate = 65536; S.building = 1;
    S.tempo0 = (uint32_t)(tempo < 32 ? 120 : tempo > 480 ? 480 : tempo);
    S.loop = loop != 0;
    for (int t = 0; t < TC_MUSIC_INST; t++) default_inst(t);
    for (int t = 0; t < TC_MUSIC_TRACKS; t++) { strk[t].gain = 256; strk[t].mute = 0; }
    err_len = 0; err_text[0] = 0;
    return 0;
}

static int track_ok(int t) { return S.building && t >= 0 && t < TC_MUSIC_TRACKS ? 0 : fail_s("music: no song is being described (call music_begin first) or the track number is not 1..16"); }

int tc_music_inst(int slot, const uint8_t b[TC_SFX_BYTES]) {
    if (!S.building) return fail_s("music: no song is being described (call music_begin first)");
    if (slot < 0 || slot >= TC_MUSIC_INST) return fail_at("music: the instrument slot is 1..", TC_MUSIC_INST, "");
    memcpy(sinst[slot], b, TC_SFX_BYTES);
    slot_bank[slot] = 0;
    return 0;
}

static int slot_of(int t, int inst) {
    if (inst < 0 || inst > TC_MUSIC_INST) return fail_at("music: the instrument is 0 (the track's own) or a slot 1..", TC_MUSIC_INST, "");
    return inst ? inst - 1 : t;
}

int tc_music_note(int t, int at, int hz, int dur, int vol, int inst) {
    if (track_ok(t)) return -1;
    if (at < 0 || dur < 0) return fail_s("music: note time and length must not be negative");
    int slot = slot_of(t, inst);
    if (slot < 0) return -1;
    uint32_t hz4 = (uint32_t)(hz < FREQ_MIN ? FREQ_MIN : hz > FREQ_MAX ? FREQ_MAX : hz) * 4;
    if (ev_add((uint32_t)at, OP_NOTE, t, slot, vol < 0 ? 0 : vol > 255 ? 255 : vol, hz4, 0)) return -1;
    return ev_add((uint32_t)at + (uint32_t)dur, OP_END, t, slot, 0, 0, 0);
}

int tc_music_reg(int t, int at, int hz, int vol, int inst) {
    if (track_ok(t)) return -1;
    int slot = slot_of(t, inst);
    if (slot < 0) return -1;
    if (at < 0) return fail_s("music: register time must not be negative");
    if (hz <= 0) return ev_add((uint32_t)at, OP_OFF, t, slot, 0, 0, 0);
    uint32_t hz4 = (uint32_t)(hz > FREQ_MAX ? FREQ_MAX : hz) * 4;
    int v = vol < 0 ? 0 : vol > 255 ? 255 : vol;
    return ev_add((uint32_t)at, OP_REG, t, slot, v, hz4, 0);
}

int tc_music_wave(int t, int at, int wave) {
    if (track_ok(t)) return -1;
    if (at < 0 || wave < 0 || wave > TC_WAVE_TAB0 + TC_WAVE_TABLES - 1) return fail_s("music: the wave is 0..10 and the time must not be negative");
    return ev_add((uint32_t)at, OP_WAVE, t, t, 0, 0, wave);
}

int tc_music_loop_at(int at) {
    if (!S.building) return fail_s("music: no song is being described (call music_begin first)");
    if (at < 0) return fail_s("music: the loop point must not be negative");
    S.loop_at = (uint32_t)at;
    return 0;
}

int tc_music_go(void) {
    if (!S.building) return fail_s("music: no song is being described");
    S.building = 0;
    for (int t = 0; t < S.n_trk; t++) if ((S.tq[t] >> 16) > S.len) S.len = (uint32_t)(S.tq[t] >> 16);
    mod_stop();
    if (sev_cap > S.n_ev * sizeof(sev_t)) { void *p = mus_resize(sev, sev_cap, S.n_ev * sizeof(sev_t)); if (p || !S.n_ev) { sev = p; sev_cap = S.n_ev * (uint32_t)sizeof(sev_t); } }
    if (!S.n_ev && !ST.n) return 0;
    if (S.unsorted) ev_sort();
    seq_cursors(0);
    S.playing = 1;
    song_serial++;
    return 0;
}

int tc_music_song(void) { return song_serial; }
int tc_music_tracks(void) { return S.n_trk; }
int tc_music_length_ms(void) { return (int)((uint64_t)S.len * 1000 / TC_SAMPLE_RATE); }
int tc_music_track_range(int track, int *lo_hz, int *hi_hz) {
    int n = 0;
    *lo_hz = *hi_hz = 0;
    for (int i = 0; i < S.n_ev + ST.n; i++) {
        sev_t e;
        if (i < S.n_ev) e = sev[i];
        else if (!str_event(i - S.n_ev, 0, &e)) continue;
        if (e.trk != track || (e.op != OP_NOTE && e.op != OP_REG) || !e.hz4) continue;
        int hz = (e.hz4 + 2) / 4;
        if (!n || hz < *lo_hz) *lo_hz = hz;
        if (!n || hz > *hi_hz) *hi_hz = hz;
        n++;
    }
    return n;
}

void tc_music_stop(int fade_ms) {
    if (fade_ms > 0 && (S.playing || mod_playing())) {
        S.fade_n = S.fade_left = (int)((int64_t)fade_ms * TC_SAMPLE_RATE / 1000);
        return;
    }
    S.fade_n = 0; S.playing = 0; S.building = 0; S.hold = 0;
    seq_silence();
    mod_stop();
}

void tc_music_mute(int track, int on) {
    if (mod_playing()) { mod_mute(track, on); return; }
    if (track < 0 || track >= TC_MUSIC_TRACKS) return;
    strk[track].mute = on != 0;
    if (on) { strk[track].v.phase = PH_OFF; if (svs) sv_cut(&svs[track]); }
}

void tc_music_vol(int track, int vol) {
    vol = vol < 0 ? 0 : vol > 256 ? 256 : vol;
    if (track < 0) S.master = vol; else if (track < TC_MUSIC_TRACKS) strk[track].gain = vol;
}

void tc_music_tempo(int bpm) {
    if (mod_playing()) { mod_tempo(bpm); return; }
    if (bpm < 8) bpm = 8;
    if (bpm > 1000) bpm = 1000;
    if (S.tempo0) S.rate = ((uint64_t)bpm << 16) / S.tempo0;
}

/* Heard position: rendered position minus output latency. Just after a loop, this can be in the previous pass, counted back from the song end. */
int tc_music_pos(void) {
    int lat = tc_host_audio_latency_ms();
    if (lat < 0) lat = 0;
    if (mod_playing()) return mod_pos_ms(lat);
    if (!S.playing) return 0;
    uint64_t back = (uint64_t)((uint64_t)lat * TC_SAMPLE_RATE / 1000) * S.rate;
    int64_t heard = (int64_t)S.pos - (int64_t)back;
    if (S.wrapped && heard < ((int64_t)S.loop_at << 16)) heard += (int64_t)(S.len - S.loop_at) << 16;
    if (heard < 0) heard = 0;
    return (int)((uint64_t)(heard >> 16) * 1000 / TC_SAMPLE_RATE);
}

int tc_music_playing(void) { return S.playing || mod_playing() || jingle_playing(); }

int tc_music_pause(int on) {
    if (!S.playing && !mod_playing()) return 0;
    S.hold = on != 0;
    return S.hold;
}
