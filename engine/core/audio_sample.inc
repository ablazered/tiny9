/* Shared instruments of songs (`inst 1 @NAME`, wave="@NAME"). Samples are in music memory. Envelope lengths are in ticks at 115 BPM. */
enum { LIKE_LEAD, LIKE_PLUCK, LIKE_PAD, LIKE_BASS, LIKE_DRUM, LIKE_ALIAS };
static const struct { const char *name; uint8_t like; } INSTRUMENTS[] = {      /* For another name of an instrument, like is LIKE_ALIAS + the index of that instrument. */
#include "instrument_names.inc"
};
enum { N_INSTRUMENTS = sizeof INSTRUMENTS / sizeof *INSTRUMENTS };

static int instrument_find(const char *s, int n) {
    for (int i = 0; i < N_INSTRUMENTS; i++) {
        const char *w = INSTRUMENTS[i].name;
        int k = 0;
        while (k < n && w[k] && (s[k] == '-' ? '_' : ichar(s[k])) == w[k]) k++;
        if (k == n && !w[k]) return INSTRUMENTS[i].like < LIKE_ALIAS ? i : INSTRUMENTS[i].like - LIKE_ALIAS;
    }
    return -1;
}
static int name_distance(const char *s, int n, const char *w) {
    uint8_t row[TC_INSTRUMENT_NAME + 1];
    int m = 0;
    while (w[m]) m++;
    for (int a = 0; n >= 3 && a + n <= m; a++) { int k = 0; while (k < n && ichar(s[k]) == w[a + k]) k++; if (k == n) return 1; }
    for (int a = 0; m >= 3 && a + m <= n; a++) { int k = 0; while (k < m && ichar(s[a + k]) == w[k]) k++; if (k == m) return 1; }
    for (int j = 0; j <= m; j++) row[j] = (uint8_t)j;
    for (int i = 1; i <= n; i++) {
        int diag = row[0];
        row[0] = (uint8_t)i;
        for (int j = 1; j <= m; j++) {
            int v = diag + (ichar(s[i - 1]) != w[j - 1]);
            diag = row[j];
            if (row[j] + 1 < v) v = row[j] + 1;
            if (row[j - 1] + 1 < v) v = row[j - 1] + 1;
            row[j] = (uint8_t)v;
        }
    }
    return row[m];
}
static void instrument_unknown(const char *s, int n) {
    if (n > TC_INSTRUMENT_NAME) n = TC_INSTRUMENT_NAME;
    err_add("no instrument \"@");
    for (int i = 0; i < n; i++) { char c[2] = { s[i], 0 }; err_add(c); }
    err_add("\", near: ");
    int shown = 0;
    for (int d = 1; d <= 2 && shown < 3; d++)
        for (int i = 0; i < N_INSTRUMENTS && shown < 3; i++) if (n > d && name_distance(s, n, INSTRUMENTS[i].name) == d) { err_add(shown++ ? " @" : "@"); err_add(INSTRUMENTS[i].name); }
    if (!shown) err_add("@guitar @flute @organ @strings @bass @kick @snare");
}

/* Synth stand-in for an instrument that cannot be read: 12 bytes as in tc_music_inst, without the volume */
static const uint8_t LIKE_BLOCK[][TC_SFX_BYTES] = {
    [LIKE_LEAD]  = { TC_WAVE_SQ25, 0, 0, 0, 0, 0, 2, 20, 200, 0, 15, 0 },
    [LIKE_PLUCK] = { TC_WAVE_TRI, 0, 0, 0, 0, 0, 1, 125, 0, 0, 15, 0 },
    [LIKE_PAD]   = { TC_WAVE_TRI, 0, 0, 0, 0, 0, 40, 0, 255, 0, 50, 0 },
    [LIKE_BASS]  = { TC_WAVE_TRI, 0, 0, 0, 0, 0, 1, 50, 150, 0, 10, 0 },
    [LIKE_DRUM]  = { TC_WAVE_NOISE, 0, 0, 0, 0, 0, 1, 15, 0, 0, 5, 0 },
};

#if TC_MUS_HEAP
enum { TICK_N = TC_SAMPLE_RATE * 5 / (2 * 115), LEVEL_ONE = 3 };      /* TICK_N: samples per envelope tick. LEVEL_ONE: level of sample volume 64 relative to a synth voice of the same vol. */

/* Returns the index of instrument i in sbank + 1, or 0 if the instrument cannot be read. No lock is needed: the song's memory is not playing. */
static int sample_bank(int i) {
    for (int k = 0; k < n_bank; k++) if (bank_of[k] == i) return k + 1;
    if (n_bank == TC_MUSIC_SAMPLED) return 0;
    uint8_t xm[336 + 9 + 5 + 29];                               /* An XM module with one pattern of one note and the instrument "@NAME" without samples. */
    memset(xm, 0, sizeof xm);
    memcpy(xm, "Extended Module: ", 17);
    xm[58] = 4; xm[59] = 1; xm[60] = 276 & 255; xm[61] = 276 >> 8; xm[64] = 1; xm[68] = 1; xm[70] = 1; xm[72] = 1; xm[74] = 1; xm[76] = 6; xm[78] = 125;
    uint8_t *p = xm + 336;
    p[0] = 9; p[5] = 1; p[7] = 5; p[9] = 49; p[10] = 1;
    p += 14; p[0] = 29; p[4] = '@';
    for (int k = 0; INSTRUMENTS[i].name[k]; k++) p[5 + k] = (uint8_t)INSTRUMENTS[i].name[k];
    struct data d = { (char *)xm, sizeof xm };
    char msg[64] = "";
    struct module *m = module_load(&d, msg);                    /* The module's memory is on the module player's list. music_free frees that memory. */
    if (!m || !m->instruments[1].samples[0].data) return 0;
    bank_of[n_bank] = (uint8_t)i;
    sbank[n_bank++] = &m->instruments[1];
    return n_bank;
}

static void sv_pitch(svoice_t *v, uint32_t hz4) { v->hz4 = hz4; v->blk = 0; }
static void sv_release(svoice_t *v) { v->on = 0; }
static void sv_cut(svoice_t *v) { v->on = 0; v->cut = 1; }

static void sv_start(svoice_t *v, struct instrument *ins, uint32_t hz4, int vol, int level) {
    const int32_t last = v->last;
    memset(v, 0, sizeof *v);
    int key = 0;
    while (key < 96 && midi_hz4(key + 11) * 1029 / 1000 < hz4) key++;
    v->sam = &ins->samples[ins->key_to_sample[key < 1 ? 1 : key]];
    if (!v->sam->data) return;
    v->ins = ins; v->on = 1; v->fade = 32768 << 8; v->vol = vol; v->level = level; v->click = last; v->amp = -1;
    /* per_hz4: file samples per output sample per quarter hertz of pitch, times 2^29. Relative note 0 plays 8363 Hz at C-4 (261.626 Hz). */
    const uint32_t tune = (uint32_t)exp_2((v->sam->rel_note * 128 + v->sam->fine_tune) * (FP_ONE / 128) / 12);
    v->per_hz4 = (uint32_t)((uint64_t)tune * 8363 * 16384 * 1000 / (261626ull * 4 * TC_SAMPLE_RATE));
    sv_pitch(v, hz4);
}

static void sv_block(svoice_t *v) {
    const struct instrument *ins = v->ins;
    const int tick = (int)(v->t / TICK_N), frac = (int)(v->t % TICK_N) * 256 / TICK_N;
    int64_t hz4 = v->hz4;
    if (v->vib_pm) {
        const int k = (int)(v->lfo >> 24), tri = (k < 128 ? k : 255 - k) * 2 - 127;
        hz4 += hz4 * tri * v->vib_pm / (127 * 1000);
        v->lfo += v->lfo_inc * BLOCK;
    }
    if (ins->vib_depth) {                                       /* The unit of vib_depth is 1/64 semitone. The instrument's own vibrato follows ibxm channel_auto_vibrato. */
        int depth = ins->vib_depth, sine = sine_table[(((tick * 256 + frac) * ins->vib_rate) >> 10) & 31];
        if ((((tick * 256 + frac) * ins->vib_rate) >> 10) & 32) sine = -sine;
        if (tick < ins->vib_sweep) depth = depth * tick / ins->vib_sweep;
        hz4 += hz4 * sine * depth / (255 * 1108);               /* 2^(1/768) - 1 = 1 / 1108 */
    }
    v->step = (uint32_t)(((uint64_t)hz4 * v->per_hz4) >> 13);
    const struct envelope *e = &ins->vol_env;
    const int env = envelope_calculate_ampl((struct envelope *)(uintptr_t)e, tick), next = envelope_calculate_ampl((struct envelope *)(uintptr_t)e, tick + 1);
    if (!v->on) v->fade -= v->cut ? (32768 << 8) / 4 : (int)((int64_t)ins->vol_fadeout * 256 * BLOCK / TICK_N);
    if (v->fade < 0) v->fade = 0;
    int64_t to = (int64_t)(env * 256 + (next - env) * frac) * (v->fade >> 8) * v->vol * v->level * v->sam->volume;      /* Scales of the factors: 2^14, 2^15, 255, 255, 2^6 */
    to = to * LEVEL_ONE / (255 * 255) >> 20;                    /* 2^15 = the level of a synth voice */
    if (v->amp < 0 || (to - v->amp < BLOCK && v->amp - to < BLOCK)) v->amp = (int32_t)to;
    if (!to && !v->amp && (tick >= e->points_tick[e->num_points - 1] || !v->fade)) { v->ins = 0; return; }
    v->amp_step = ((int32_t)to - v->amp) / BLOCK;
    v->t += BLOCK;
    v->blk = BLOCK;
}

static int32_t sv_read(svoice_t *v) {
    const struct sample *s = v->sam;
    const uint32_t end = (uint32_t)(s->loop_start + s->loop_length), sum = v->frac + (v->step >> 1);
    v->at += sum >> 16;
    v->frac = sum & 0xFFFF;
    if (v->at >= end) {
        if (s->loop_length > 1) v->at = (uint32_t)s->loop_start + (v->at - (uint32_t)s->loop_start) % (uint32_t)s->loop_length;
        else { v->at = end; v->ins = 0; return 0; }
    }
    const int32_t a = s->data[v->at], b = s->data[v->at + 1];
    return a + ((b - a) * (int32_t)(v->frac >> 1) >> 15);
}

static int32_t sv_sample(svoice_t *v) {
    if (v->blk <= 0) { sv_block(v); if (!v->ins) { v->last = 0; return 0; } }
    v->blk--;
    const int32_t a = sv_read(v), b = v->ins ? sv_read(v) : 0;
    int32_t s = (int32_t)((int64_t)((v->before + 2 * a + b) >> 2) * v->amp >> 17);
    v->before = b;
    v->amp += v->amp_step;
    s += v->click;
    v->click -= v->click / 16;
    if (v->click > -16 && v->click < 16) v->click = 0;
    v->last = v->ins ? s : 0;
    return s;
}
#else
static int sample_bank(int i) { (void)i; return 0; }
static void sv_pitch(svoice_t *v, uint32_t hz4) { (void)v; (void)hz4; }
static void sv_release(svoice_t *v) { (void)v; }
static void sv_cut(svoice_t *v) { (void)v; }
static void sv_start(svoice_t *v, struct instrument *ins, uint32_t hz4, int vol, int level) { (void)v; (void)ins; (void)hz4; (void)vol; (void)level; }
static int32_t sv_sample(svoice_t *v) { (void)v; return 0; }
#endif

static void slot_like(int slot, int i, int vol) {
    memcpy(sinst[slot], LIKE_BLOCK[INSTRUMENTS[i].like], TC_SFX_BYTES);
    sinst[slot][1] = (uint8_t)vol;
}
static void slot_load(int slot, int i) {
    if (!svs) {
        svoice_t *p = mus_resize(0, 0, TC_MUSIC_TRACKS * sizeof *p);
        if (p) memset(p, 0, TC_MUSIC_TRACKS * sizeof *p);
        __atomic_store_n(&svs, p, __ATOMIC_RELEASE);            /* The output task can render the voices after this store, so the voices are zeroed first. */
    }
    slot_bank[slot] = svs ? (uint8_t)sample_bank(i) : 0;
    if (!slot_bank[slot]) { fail_s("warning: a synth voice plays for @"); err_add(INSTRUMENTS[i].name); err_add(": the instruments of the engine or the memory for them are missing"); }
}

int tc_music_sample(int slot, const char *name, int len, int vol) {
    if (!S.building) return fail_s("music: no song is being described (call music_begin first)");
    if (slot < 0 || slot >= TC_MUSIC_INST) return fail_at("music: the instrument slot is 1..", TC_MUSIC_INST, "");
    const int i = instrument_find(name, len);
    if (i < 0) { fail_s(""); instrument_unknown(name, len); return -1; }
    slot_like(slot, i, clampi(vol, 0, 255));
    slot_load(slot, i);
    return 0;
}
