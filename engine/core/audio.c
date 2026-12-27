/* 22050 Hz mono, integer math only. The .inc parts below form one translation unit. */
#include "tc.h"
#include "tc_state.h"
#include "board.h"

enum { PH_OFF, PH_ATTACK, PH_DECAY, PH_HOLD, PH_RELEASE };
enum { BLOCK = 32, FREQ_MIN = 16, FREQ_MAX = 11000, ENV_ONE = 1 << 24 };
#define HOLD_FOREVER 0xFFFFFFFFu

typedef struct {
    uint8_t phase, wave, vol;
    uint16_t vib_pm;                      /* vibrato depth, parts per thousand of the frequency */
    int32_t level, step, sustain;
    uint32_t atk_n, dec_n, hold_n, rel_n;
    uint32_t hold_left;
    uint32_t osc, osc_inc, lfo, lfo_inc;
    int32_t freq, slide_blk;              /* Hz * 65536. slide_blk is the change per BLOCK samples. */
    int blk;
    uint16_t lfsr;
    uint32_t born;
} voice_t;

static uint8_t wavetab[TC_WAVE_TABLES][16];   /* 32 samples of 4 bits, high nibble first, shared by every voice */

static uint32_t samples(uint32_t ms) { return ms * TC_SAMPLE_RATE / 1000; }

static void enter(voice_t *v, int ph) {
    v->phase = (uint8_t)ph;
    switch (ph) {
    case PH_ATTACK:
        v->level = 0;
        if (!v->atk_n) { v->level = ENV_ONE; enter(v, PH_DECAY); return; }
        v->step = ENV_ONE / (int32_t)v->atk_n;
        break;
    case PH_DECAY:
        if (!v->dec_n || v->level <= v->sustain) { v->level = v->sustain; enter(v, PH_HOLD); return; }
        v->step = (v->level - v->sustain) / (int32_t)v->dec_n;
        if (v->step < 1) v->step = 1;
        break;
    case PH_HOLD:
        v->hold_left = v->hold_n;
        break;
    case PH_RELEASE:
        if (!v->rel_n || v->level <= 0) { v->phase = PH_OFF; return; }
        v->step = v->level / (int32_t)v->rel_n;
        if (v->step < 1) v->step = 1;
        break;
    }
}

static void env_tick(voice_t *v) {
    switch (v->phase) {
    case PH_ATTACK:
        v->level += v->step;
        if (v->level >= ENV_ONE) { v->level = ENV_ONE; enter(v, PH_DECAY); }
        break;
    case PH_DECAY:
        v->level -= v->step;
        if (v->level <= v->sustain) { v->level = v->sustain; enter(v, PH_HOLD); }
        break;
    case PH_HOLD:
        if (v->hold_left) v->hold_left--; else enter(v, PH_RELEASE);
        break;
    case PH_RELEASE:
        v->level -= v->step;
        if (v->level <= 0) v->phase = PH_OFF;
        break;
    default:
        break;
    }
}

static void block_update(voice_t *v) {
    v->freq += v->slide_blk;
    if (v->freq < FREQ_MIN << 16) v->freq = FREQ_MIN << 16;
    if (v->freq > FREQ_MAX << 16) v->freq = FREQ_MAX << 16;
    int64_t f = v->freq;
    if (v->vib_pm) {
        int t = (int)(v->lfo >> 24);
        int tri = (t < 128 ? t : 255 - t) * 2 - 127;
        f += f * tri * v->vib_pm / (127 * 1000);
        v->lfo += v->lfo_inc * BLOCK;
    }
    v->osc_inc = (uint32_t)((uint64_t)f * 65536u / TC_SAMPLE_RATE);
    v->blk = BLOCK;
}

static int32_t osc_sample(voice_t *v) {
    uint32_t prev = v->osc;
    v->osc += v->osc_inc;
    uint32_t p = v->osc;
    switch (v->wave) {
    case TC_WAVE_SQ12: return p < 0x20000000u ? 32767 : -32768;
    case TC_WAVE_SQ25: return p < 0x40000000u ? 32767 : -32768;
    case TC_WAVE_SQ50: return p < 0x80000000u ? 32767 : -32768;
    case TC_WAVE_SQ75: return p < 0xC0000000u ? 32767 : -32768;
    case TC_WAVE_TRI: {
        int32_t u = (int32_t)(p >> 16);
        return (u < 32768 ? u : 65535 - u) * 2 - 32768;
    }
    case TC_WAVE_SAW: return (int32_t)(p >> 16) - 32768;
    case TC_WAVE_NOISE:
        if (v->osc < prev) v->lfsr = (uint16_t)((v->lfsr >> 1) ^ (-(v->lfsr & 1) & 0xB400u));
        return (v->lfsr & 1) ? 32767 : -32768;
    default: {
        uint32_t i = p >> 27;
        int nib = (wavetab[v->wave - TC_WAVE_TAB0][i >> 1] >> ((i & 1) ? 0 : 4)) & 15;
        return nib * 4369 - 32768;
    }
    }
}

static int32_t voice_sample(voice_t *v) {
    if (v->blk <= 0) block_update(v);
    v->blk--;
    int32_t s = osc_sample(v);
    s = (s * (v->level >> 9)) >> 15;
    s = (s * v->vol) >> 8;
    env_tick(v);
    return s >> 2;
}

static int32_t clamp_freq(int32_t hz16) {
    if (hz16 < FREQ_MIN << 16) return FREQ_MIN << 16;
    if (hz16 > FREQ_MAX << 16) return FREQ_MAX << 16;
    return hz16;
}

static void voice_load(voice_t *v, const uint8_t p[TC_SFX_BYTES], int held) {
    memset(v, 0, sizeof *v);
    v->wave = p[0] > TC_WAVE_TAB0 + TC_WAVE_TABLES - 1 ? TC_WAVE_NOISE : p[0];
    v->vol = p[1];
    const int hz = p[2] | p[3] << 8;
    v->freq = clamp_freq((hz < FREQ_MAX ? hz : FREQ_MAX) << 16);
    int slide = (int16_t)(p[4] | p[5] << 8);
    v->slide_blk = (int32_t)((int64_t)slide * 65536 * BLOCK / TC_SAMPLE_RATE);
    v->atk_n = samples(p[6] * 2u);
    v->dec_n = samples(p[7] * 4u);
    v->sustain = (int32_t)p[8] * (ENV_ONE / 255);
    v->hold_n = held ? HOLD_FOREVER : samples(p[9] * 10u);
    v->rel_n = samples(p[10] * 4u);
    v->vib_pm = (uint16_t)((p[11] >> 4) * 10);
    v->lfo_inc = (uint32_t)((uint64_t)(p[11] & 15) * 2 * 4294967296ull / TC_SAMPLE_RATE);
    v->lfsr = 0xACE1;
    enter(v, PH_ATTACK);
}

static void voice_release(voice_t *v) {
    if (v->phase != PH_OFF && v->phase != PH_RELEASE) enter(v, PH_RELEASE);
}

/* hz4 is the frequency in quarter hertz. The slide and the vibrato phase do not change. */
static void voice_pitch(voice_t *v, uint32_t hz4) {
    v->freq = clamp_freq((int32_t)(hz4 << 14));
    v->blk = 0;
}
/* One writer (the program) and one reader (the mixer, possibly on another task), so the two counters need no lock. */
static int16_t pcm_ring[TC_PCM_RING];
static uint32_t pcm_wrote, pcm_underruns, pcm_was_empty;
uint32_t tc_pcm_underruns(void) { return pcm_underruns; }
static uint32_t pcm_wr, pcm_rd;

int tc_pcm_free(void) {
    return TC_PCM_RING - (int)(__atomic_load_n(&pcm_wr, __ATOMIC_RELAXED) - __atomic_load_n(&pcm_rd, __ATOMIC_ACQUIRE));
}

int tc_pcm_push(const uint8_t *b, int len) {
    int n = len / 2, room = tc_pcm_free();
    if (n > room) n = room;
    if (n < 0) n = 0;
    uint32_t w = pcm_wr;
    for (int i = 0; i < n; i++, w++) pcm_ring[w % TC_PCM_RING] = (int16_t)(uint16_t)(b[2 * i] | b[2 * i + 1] << 8);
    __atomic_store_n(&pcm_wr, w, __ATOMIC_RELEASE);
    if (n) pcm_wrote = 1;
    return n;
}

static uint32_t pcm_phase;

int tc_pcm_square(int hz, int ms, int vol, int duty) {
    if (ms <= 0) return 0;
    int n = (int)((int64_t)ms * TC_SAMPLE_RATE / 1000), room = tc_pcm_free();
    if (n > room) n = room;
    if (hz < 0) hz = 0;
    if (hz > TC_SAMPLE_RATE / 2) hz = TC_SAMPLE_RATE / 2;
    if (vol < 0) vol = 0;
    if (vol > 255) vol = 255;
    if (duty < 1) duty = 1;
    if (duty > 99) duty = 99;
    uint32_t step = (uint32_t)(((uint64_t)hz << 32) / TC_SAMPLE_RATE), high = (uint32_t)(((uint64_t)duty << 32) / 100), phase = pcm_phase;
    int16_t amp = (int16_t)(vol * 128);
    uint32_t w = pcm_wr;
    for (int i = 0; i < n; i++, w++) {
        pcm_ring[w % TC_PCM_RING] = hz == 0 ? 0 : phase < high ? amp : (int16_t)-amp;
        phase += step;
    }
    pcm_phase = phase;
    __atomic_store_n(&pcm_wr, w, __ATOMIC_RELEASE);
    if (n) pcm_wrote = 1;
    return n;
}

static int pcm_playing(void) { return __atomic_load_n(&pcm_wr, __ATOMIC_ACQUIRE) != pcm_rd; }
static int32_t pcm_sample(void) {
    if (!pcm_playing()) {
        if (pcm_wrote && !pcm_was_empty) pcm_underruns++;
        pcm_was_empty = 1;
        return 0;
    }
    pcm_was_empty = 0;
    int32_t s = pcm_ring[pcm_rd % TC_PCM_RING];
    __atomic_store_n(&pcm_rd, pcm_rd + 1, __ATOMIC_RELEASE);
    return s;
}
static void pcm_clear(void) { __atomic_store_n(&pcm_rd, pcm_wr, __ATOMIC_RELEASE); pcm_wrote = pcm_was_empty = 0; pcm_phase = 0; }

int tc_pcm_drain(int16_t *out, int max) {
    int n = 0;
    while (n < max && pcm_playing()) out[n++] = (int16_t)pcm_sample();
    return n;
}

static voice_t voices[TC_VOICES];
static uint32_t serial;
static int peak;
static TC_STATE int paused, gain = 10, cap_pm = 1000;   /* gain is in tenths (volume 0..10). cap_pm is the output level at volume 10, in parts per thousand of full scale. */
static TC_STATE int class_music = 10, class_sfx = 10;

static int mod_playing(void);
static void mod_stop(void);
static void mod_mute(int track, int on);
static void jingle_stop(void);
static int jingle_playing(void);
static void mod_tempo(int bpm);
static int mod_pos_ms(int lat_ms);
static int mod_channels(void);
static int32_t mod_sample(void);
static int mod_sniff(const uint8_t *s, int n);

__attribute__((weak)) void tc_host_audio_lock(void) {}
__attribute__((weak)) void tc_host_audio_unlock(void) {}
#include "audio_seq.inc"
/* MOD, XM and S3M playback with ibxm (third_party/ibxm, BSD-3). The ibxm allocations are music memory (tc_arena_music) on a list, so the program end frees all of them. */
int memcmp(const void *a, const void *b, size_t n);

#if TC_MUS_HEAP
typedef struct mblk { struct mblk *prev, *next; size_t n; } mblk;
enum { MHDR = (sizeof(mblk) + 15) & ~15 };
static mblk *mod_blocks;
static void *mus_calloc(size_t n, size_t sz) {
    if (sz && n > (0x7fffffffu - MHDR) / sz) return NULL;
    size_t b = MHDR + n * sz;
    mblk *h = mus_resize(0, 0, b);
    if (!h) return NULL;
    memset(h, 0, b);
    h->n = b; h->next = mod_blocks;
    if (mod_blocks) mod_blocks->prev = h;
    mod_blocks = h;
    return (uint8_t *)h + MHDR;
}
static void mus_free(void *p) {
    if (!p) return;
    mblk *h = (mblk *)(void *)((uint8_t *)p - MHDR);
    if (h->prev) h->prev->next = h->next; else mod_blocks = h->next;
    if (h->next) h->next->prev = h->prev;
    mus_resize(h, h->n, 0);
}
#define calloc mus_calloc
#define free mus_free
#include "../third_party/ibxm/ibxm_tc.c"
#undef calloc
#undef free

__attribute__((weak)) int tc_instrument_read(const char *name, const uint8_t **p, uint32_t *len) { (void)name; (void)p; (void)len; return -2; }
static int shared_instrument(const char *name, struct data *shared) {
    char key[24];
    int n = 0;
    for (; name[n] && n < (int)sizeof key - 1; n++) key[n] = name[n];
    while (n && key[n - 1] == ' ') n--;                /* XM files pad names with spaces. */
    key[n] = 0;
    const uint8_t *p;
    uint32_t len;
    const int r = tc_instrument_read(key, &p, &len);
    if (!r) { shared->buffer = (char *)(uintptr_t)p; shared->length = (int)len; return 1; }
    if (!err_len) { fail_s("warning: the song plays without instrument \""); err_add(key); err_add(r == -1 ? "\": this engine's set has no such name" : "\": the instrument set of this engine cannot be read"); }
    return 0;
}

enum { MOD_SHIFT = 0, MOD_COST = 2 };                  /* MOD_COST is the chip cost of one active channel in channel-samples (2x oversampling). */
static struct {
    struct module *m;
    struct replay *r;
    int *buf, pos, tick_len, active, playing, loop, mute;
    int wrapped;
    uint32_t played, duration;                         /* In samples. duration is the time to the first repeated row, or 0 before playback reaches that row. With loop = 0, playback stops there. */
} M;

static int mod_playing(void) { return M.playing; }
static void mod_stop(void) { M.playing = 0; }
static void mod_free(void) {
    while (mod_blocks) mus_free((uint8_t *)mod_blocks + MHDR);
    M.m = 0; M.r = 0; M.buf = 0; M.playing = 0;
}
static void mod_mute(int t, int on) { if (t >= 0 && t < 32) M.mute = on ? M.mute | (1 << t) : M.mute & ~(1 << t); }
static void mod_tempo(int bpm) { if (M.playing) M.r->tempo = bpm < 32 ? 32 : bpm > 255 ? 255 : bpm; }
static int mod_pos_ms(int lat_ms) {
    if (!M.playing) return 0;
    int64_t ms = (int64_t)((uint64_t)M.played * 1000 / TC_SAMPLE_RATE) - lat_ms;
    if (ms < 0 && M.wrapped) ms += (int64_t)((uint64_t)M.duration * 1000 / TC_SAMPLE_RATE);
    return ms < 0 ? 0 : (int)ms;
}
static int mod_channels(void) { return M.playing && !S.hold ? M.active * MOD_COST : 0; }

/* The end of the first pass is detected during playback with the test of ibxm's replay_calculate_duration. A walk of the whole module under the audio lock would interrupt the output. */
static void mod_refill(void) {
    M.tick_len = replay_get_audio(M.r, M.buf, M.mute);
    if (!M.duration && (!M.r->play_count || !M.r->play_count[0] || M.r->play_count[M.r->seq_pos][M.r->row] > 1)) M.duration = M.played + (uint32_t)M.tick_len;
    M.pos = 0;
    M.active = 0;
    for (int c = 0; c < M.m->num_channels; c++) M.active += M.r->channels[c].ampl > 0 && !(M.mute >> c & 1);
}

static int32_t mod_sample(void) {
    if (!M.playing || S.hold) return 0;
    if (M.pos >= M.tick_len) mod_refill();
    int32_t s = (M.buf[M.pos * 2] + M.buf[M.pos * 2 + 1]) >> (1 + MOD_SHIFT);
    int g = music_gain(256);
    if (g != 256) s = s * g >> 8;
    M.pos++;
    M.played++;
    if (M.duration && M.played >= M.duration) { if (!M.loop) M.playing = 0; M.played = 0; M.wrapped = 1; }
    return s > 32767 ? 32767 : s < -32768 ? -32768 : s;
}

/* The decode runs without the audio lock, so the old music is stopped and freed first. self is 0 when the caller holds the lock. */
static int mod_start(const uint8_t *b, int len, int loop, int self) {
    if (self) tc_host_audio_lock();
    tc_music_stop(0);
    jingle_stop();
    music_free();
    memset(&S, 0, sizeof S); memset(&ST, 0, sizeof ST);
    err_len = 0; err_text[0] = 0;
    if (self) tc_host_audio_unlock();
    struct data d = { (char *)(uintptr_t)b, len };
    char msg[64] = "";
    struct module *m = module_load(&d, msg);
    if (!m) { mod_free(); fail_s("module: "); err_add(msg[0] ? msg : "out of memory for this module (decoded, it needs 2 to 6 times the file size)"); return -1; }
    struct replay *r = new_replay(m, TC_SAMPLE_RATE, 1);
    int *buf = mus_calloc((size_t)calculate_mix_buf_len(TC_SAMPLE_RATE), sizeof(int));
    if (!r || !buf) { mod_free(); return fail_s("module: out of memory to play it"); }
    if (self) tc_host_audio_lock();
    memset(&M, 0, sizeof M);
    M.m = m; M.r = r; M.buf = buf;
    M.loop = loop != 0;
    S.master = 256; S.rate = 65536;
    M.playing = 1;
    if (self) tc_host_audio_unlock();
    return 0;
}
int tc_music_module(const uint8_t *b, int len, int loop) { return mod_start(b, len, loop, 1); }
#else
static int mod_playing(void) { return 0; }
static void mod_stop(void) {}
static void mod_free(void) {}
static void mod_mute(int t, int on) { (void)t; (void)on; }
static void mod_tempo(int bpm) { (void)bpm; }
static int mod_pos_ms(int lat_ms) { (void)lat_ms; return 0; }
static int mod_channels(void) { return 0; }
static int32_t mod_sample(void) { return 0; }
int tc_music_module(const uint8_t *b, int len, int loop) { (void)b; (void)len; (void)loop; return fail_s("module: this build has no module player (compiled without it)"); }
static int mod_start(const uint8_t *b, int len, int loop, int self) { (void)self; return tc_music_module(b, len, loop); }
#endif

static int mod_sniff(const uint8_t *s, int n) {
    if (n > 60 && !memcmp(s, "Extended Module: ", 17)) return 1;
    if (n > 48 && !memcmp(s + 44, "SCRM", 4)) return 1;
    if (n > 1084) {
        const uint8_t *t = s + 1080;
        if (!memcmp(t, "M.K.", 4) || !memcmp(t, "M!K!", 4) || !memcmp(t, "FLT4", 4) || !memcmp(t, "FLT8", 4) || !memcmp(t, "CD81", 4) || !memcmp(t, "OKTA", 4)) return 1;
        if (t[0] >= '1' && t[0] <= '9' && !memcmp(t + 1, "CHN", 3)) return 1;
        if (t[0] >= '1' && t[0] <= '3' && t[1] >= '0' && t[1] <= '9' && (!memcmp(t + 2, "CH", 2) || !memcmp(t + 2, "CN", 2))) return 1;
    }
    return 0;
}
/* MML (QBasic PLAY) compiler: T tempo, O octave, L length, A..G # + - dots, R/P rest, N 0..84, > <, V 0..15. Other characters are skipped. */
static const uint32_t SEMI_Q16[12] = { 65536, 69433, 73561, 77935, 82570, 87480, 92682, 98193, 104032, 110218, 116772, 123715 };

static uint32_t midi_hz4(int m) {
    m = m < 0 ? 0 : m > 140 ? 140 : m;
    int k = m - 69, oct = k >= 0 ? k / 12 : -((11 - k) / 12), r = k - oct * 12;
    uint64_t f = (uint64_t)1760 * SEMI_Q16[r];
    f = oct >= 0 ? f << oct : f >> -oct;
    uint32_t hz4 = (uint32_t)((f + 32768) >> 16);
    return hz4 < FREQ_MIN * 4 ? FREQ_MIN * 4 : hz4 > FREQ_MAX * 4 ? FREQ_MAX * 4 : hz4;
}

typedef struct { const char *s; int i, n; } mml_in;
static int mml_num(mml_in *m) {
    if (m->i >= m->n || m->s[m->i] < '0' || m->s[m->i] > '9') return -1;
    int v = 0;
    while (m->i < m->n && m->s[m->i] >= '0' && m->s[m->i] <= '9') { if (v < 100000) v = v * 10 + (m->s[m->i] - '0'); m->i++; }
    return v;
}
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static uint64_t mml_dur(mml_in *m, int tempo, int len, int l) {
    if (l < 1) l = len;
    uint64_t d = (uint64_t)TC_SAMPLE_RATE * 240 * 65536 / ((uint64_t)tempo * (uint64_t)l), add = d / 2, sum = d;
    while (m->i < m->n && m->s[m->i] == '.') { sum += add; add /= 2; m->i++; }
    return sum;
}

/* d and t are in samples * 65536. */
static int mml_note(int trk, uint64_t t, uint64_t d, int midi, int vol) {
    uint64_t hold = d * 92 / 100, lo = (uint64_t)samples(20) << 16, hi = (uint64_t)samples(4000) << 16;
    hold = hold < lo ? lo : hold > hi ? hi : hold;
    uint64_t off = hold > ((uint64_t)samples(22) << 16) ? hold - ((uint64_t)samples(22) << 16) : 0;
    if (ev_add((uint32_t)(t >> 16), OP_NOTE, trk, trk, vol, midi_hz4(midi), 0)) return -1;
    return ev_add((uint32_t)((t + off) >> 16), OP_END, trk, trk, 0, 0, 0);
}

static void mml_warn(int low_high, int midi, int oct_like) {
    if (err_len) return;
    if (low_high) { err_add("warning: MML note out of range: MIDI "); err_num(midi); err_add(" (28..108); check o and > <"); }
    else if (oct_like) err_add("warning: MML b4 = B quarter note (the number is a length); set the octave with o4 or > <");
}

static int mml_compile(int trk, const char *s, int n) {
    if (track_ok(trk)) return -1;
    mml_in in = { s, 0, n };
    int tempo = (int)S.tempo0, oct = 4, len = 4, vol = 255;
    int notes = 0, with_digit = 0, odd_len = 0, has_ol = 0, letters = 0;   /* letters has one bit for each note letter in use. A drum part uses only one note, which matters for the scientific pitch warning. */
    for (int i = 0; i < n; i++) { char c = s[i] | 32; if (c == 'o' || c == 'l') has_ol = 1; }
    uint64_t *t = &S.tq[trk];
    while (in.i < in.n) {
        int c = in.s[in.i++];
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        int midi = -1;
        switch (c) {
        case 'c': midi = 0; break;
        case 'd': midi = 2; break;
        case 'e': midi = 4; break;
        case 'f': midi = 5; break;
        case 'g': midi = 7; break;
        case 'a': midi = 9; break;
        case 'b': midi = 11; break;
        case 'r': case 'p': *t += mml_dur(&in, tempo, len, mml_num(&in)); continue;
        case 't': {
            int v = mml_num(&in);
            if (v >= 0) { tempo = clampi(v, 32, 480); if (trk == 0 && *t == 0) S.tempo0 = (uint32_t)tempo; }
            continue;
        }
        case 'o': { int v = mml_num(&in); if (v >= 0) oct = clampi(v, 0, 8); continue; }
        case 'l': { int v = mml_num(&in); if (v >= 0) len = clampi(v, 1, 64); continue; }
        case 'v': { int v = mml_num(&in); if (v >= 0) vol = clampi(v, 0, 15) * 17; continue; }
        case '>': oct++; continue;
        case '<': oct--; continue;
        case 'm': in.i++; continue;
        case 'n': {
            int k = mml_num(&in);
            uint64_t d = mml_dur(&in, tempo, len, -1);
            if (k > 0) { if (mml_note(trk, *t, d, 11 + k, vol)) return -1; }
            *t += d;
            continue;
        }
        default: continue;
        }
        letters |= 1 << midi;
        while (in.i < in.n) {
            char a = in.s[in.i];
            if (a == '#' || a == '+') midi++; else if (a == '-') midi--; else break;
            in.i++;
        }
        int l = mml_num(&in);
        notes++;
        if (l >= 0) with_digit++;
        if (l == 3 || l == 5 || l == 6 || l == 7) odd_len = 1;
        int m = (oct + 1) * 12 + midi;
        if (m < 28 || m > 108) mml_warn(1, m, 0);
        uint64_t d = mml_dur(&in, tempo, len, l);
        if (mml_note(trk, *t, d, m, vol)) return -1;
        *t += d;
    }
    if (odd_len || (!has_ol && notes >= 4 && with_digit == notes && (letters & (letters - 1)))) mml_warn(0, 0, 1);
    return 0;
}

int tc_music_mml(int track, const char *s, int len) {
    if (track_ok(track)) return -1;
    if (track >= S.n_trk) S.n_trk = track + 1;
    return mml_compile(track, s, len);
}

static int grid_is(const char *s, int n);
static int grid_compile(const char *s, int n);
static int instrument_find(const char *s, int n);
static void instrument_unknown(const char *s, int n);
static void slot_like(int slot, int i, int vol);
static void slot_load(int slot, int i);

int tc_music_play(const char *s, int len, int loop) {
    if (mod_sniff((const uint8_t *)s, len)) return mod_start((const uint8_t *)s, len, loop, 1);
    tc_host_audio_lock();
    tc_music_begin(120, loop);
    tc_host_audio_unlock();
    int r = grid_is(s, len) ? grid_compile(s, len) : tc_music_mml(0, s, len);
    tc_host_audio_lock();
    if (r) { S.building = 0; music_free(); r = -1; }
    else r = tc_music_go();
    tc_host_audio_unlock();
    return r;
}
#include "audio_grid.inc"
#include "audio_sample.inc"
#include "audio_jingle.inc"

void tc_voice_stop(int i) { if (i >= 0 && i < TC_VOICES) voices[i].phase = PH_OFF; }
void tc_wave_table(int slot, const uint8_t b[16]) { if (slot >= 0 && slot < TC_WAVE_TABLES) memcpy(wavetab[slot], b, 16); }

int tc_sfx(const uint8_t p[TC_SFX_BYTES]) {
    int idx = 0;
    for (int i = 0; i < TC_VOICES; i++) {
        if (voices[i].phase == PH_OFF) { idx = i; break; }
        if (voices[i].born < voices[idx].born) idx = i;
    }
    voice_load(&voices[idx], p, 0);
    voices[idx].born = ++serial;
    return idx;
}

static void tone_block(uint8_t p[TC_SFX_BYTES], int freq_hz, int ms, int wave, int vol) {
    int hold = ms < 22 ? 0 : (ms - 22) / 10;
    memset(p, 0, TC_SFX_BYTES);
    p[0] = (uint8_t)(wave < 0 ? 0 : wave);
    p[1] = (uint8_t)(vol < 0 ? 0 : vol > 255 ? 255 : vol);
    if (freq_hz < 0) freq_hz = 0;
    if (freq_hz > 0xFFFF) freq_hz = 0xFFFF;
    p[2] = (uint8_t)(freq_hz & 255);
    p[3] = (uint8_t)(freq_hz >> 8);
    p[6] = 1;
    p[8] = 255;
    p[9] = (uint8_t)(hold < 0 ? 0 : hold > 255 ? 255 : hold);
    p[10] = 5;
}

int tc_tone(int freq_hz, int ms, int wave, int vol) {
    uint8_t p[TC_SFX_BYTES];
    tone_block(p, freq_hz, ms, wave, vol);
    return tc_sfx(p);
}

typedef struct { uint32_t due; uint8_t block[TC_SFX_BYTES]; } note_t;
static note_t notes[TC_NOTE_QUEUE];
static int note_count;
static uint32_t tick;

int tc_sfx_at(int delay_frames, const uint8_t p[TC_SFX_BYTES]) {
    if (delay_frames <= 0) { tc_sfx(p); return 0; }
    if (note_count == TC_NOTE_QUEUE) return -1;
    notes[note_count].due = tick + (uint32_t)delay_frames;
    memcpy(notes[note_count].block, p, TC_SFX_BYTES);
    note_count++;
    return 0;
}

int tc_tone_at(int delay_frames, int freq_hz, int ms, int wave, int vol) {
    uint8_t p[TC_SFX_BYTES];
    tone_block(p, freq_hz, ms, wave, vol);
    return tc_sfx_at(delay_frames, p);
}

void tc_snd_clear(void) { note_count = 0; }

void tc_audio_pump(void) {
    tick++;
    int kept = 0;
    for (int i = 0; i < note_count; i++) {
        if ((int32_t)(notes[i].due - tick) <= 0) tc_sfx(notes[i].block);
        else notes[kept++] = notes[i];
    }
    note_count = kept;
}

void tc_audio_render(int16_t *out, int n) {
    if (paused) {
        memset(out, 0, (size_t)n * sizeof *out);
        return;
    }
    while (n > 0) {
        int c = seq_span(n);
        int active = seq_active_tracks() + mod_channels() + pcm_playing() + jingle_active();
        for (int k = 0; k < TC_VOICES; k++) active += voices[k].phase != PH_OFF;
        tc_chip_acc.audio_samples += (uint32_t)active * (uint32_t)c;
        if (active) tc_chip_acc.audio_rendered += (uint32_t)c;
        for (int i = 0; i < c; i++) {
            int32_t mix = jingle_mix(seq_sample() + mod_sample()) * class_music / 10, fx = 0;
            for (int k = 0; k < TC_VOICES; k++)
                if (voices[k].phase != PH_OFF) fx += voice_sample(&voices[k]);
            fx += pcm_sample();
            mix += fx * class_sfx / 10;
            if (mix > 32767) mix = 32767;
            if (mix < -32768) mix = -32768;
            mix = mix * gain * cap_pm / 10000;
            out[i] = (int16_t)mix;
            int a = mix < 0 ? -mix : mix;
            if (a > peak) peak = a;
        }
        seq_advance(c);
        out += c;
        n -= c;
    }
}

void tc_audio_reset(void) {
    for (int k = 0; k < TC_VOICES; k++) voices[k].phase = PH_OFF;
    tc_music_stop(0);
    jingle_stop();
    music_free();
    memset(&S, 0, sizeof S); memset(&ST, 0, sizeof ST);
    for (int t = 0; t < TC_MUSIC_TRACKS; t++) strk[t].v.phase = PH_OFF;
    note_count = 0;
    tick = 0;
    pcm_clear();
}

void tc_audio_pause(int on) { paused = on != 0; }
void tc_audio_set_cap(int pm) { cap_pm = pm < 0 ? 0 : pm > 1000 ? 1000 : pm; }
void tc_audio_set_gain(int tenths) { gain = tenths < 0 ? 0 : tenths > 10 ? 10 : tenths; }
void tc_audio_set_class_gain(int music_tenths, int sfx_tenths) {
    class_music = music_tenths < 0 ? 0 : music_tenths > 10 ? 10 : music_tenths;
    class_sfx = sfx_tenths < 0 ? 0 : sfx_tenths > 10 ? 10 : sfx_tenths;
}

int tc_audio_peak(void) {
    int p = peak;
    peak = 0;
    return p;
}
