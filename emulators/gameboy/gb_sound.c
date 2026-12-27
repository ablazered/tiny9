#include "gb_apu.h"
#include "gb_sound.h"
#include "plat.h"

enum { CH_NOISE_SHORT_SLOT = 1, CH_WAVE_SLOT = 0, FRAME_MS_X10 = 167, PITCH_PCT = 2 };
typedef struct { int8_t voice; uint8_t duty, v0, dir, period; uint16_t hz; int expire, start; } voice_state_t;
static voice_state_t S[4];
static uint8_t busy[8];                 /* Copy of the engine's voice state. Wasm programs do not get the voice number of a sound, so this layer stops every voice itself. */
int gb_sound_mismatch;
static int frame_no;
int gb_sound_starts, gb_sound_mask = 15;

static void put16(uint8_t *p, int v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void stop(int ch) { if (S[ch].voice >= 0) { p_voice_stop(S[ch].voice); busy[S[ch].voice] = 0; } S[ch].voice = -1; }
void gb_sound_reset(void) {
    for (int i = 0; i < 8; i++) { p_voice_stop(i); busy[i] = 0; }
    for (int i = 0; i < 4; i++) S[i].voice = -1;
    gb_sound_starts = gb_sound_mismatch = 0;
    /* 7-bit noise: the 127-step cycle is sampled into 32 steps (slot 1) and played at clock / 127. */
    uint8_t t[16] = { 0 };
    unsigned l = 0x7F;
    for (int i = 0; i < 32; i++) {
        int steps = (i + 1) * 127 / 32 - i * 127 / 32;
        for (int s = 0; s < steps; s++) { unsigned b = (l ^ l >> 1) & 1; l = (l >> 1) | b << 6; }
        t[i >> 1] = (uint8_t)(t[i >> 1] | ((l & 1) ? 15 : 0) << ((i & 1) ? 0 : 4));
    }
    p_wave_table(CH_NOISE_SHORT_SLOT, t);
    frame_no = 0;
}
int gb_sound_pitch_hz(int ch, const gb_chan_t *c) {
    if (ch == 3) { int d = (c->ndiv ? 2 * c->ndiv : 1) << c->nshift; return 524288 / d; }
    int d = 2048 - c->freq;
    return ((ch == 2 ? 65536 : 131072) + d / 2) / d;
}
static int abs_i(int v) { return v < 0 ? -v : v; }
static void start(int ch, const gb_chan_t *c, int hz) {
    uint8_t b[12] = { 0 };
    int vol = c->vol * (ch == 3 ? 11 : 8) * gb_apu_master() / 8;
    int wave = ch < 2 ? c->duty : ch == 2 ? 7 + CH_WAVE_SLOT : (c->nwidth ? 7 + CH_NOISE_SHORT_SLOT : 6);
    int hz_play = ch == 3 && c->nwidth ? (hz + 63) / 127 : hz;
    int sustain = 255, dec_ms = 0, hold_ms = 2550;
    if (ch == 2) p_wave_table(CH_WAVE_SLOT, gb_apu_wave());
    if (c->env_dir) {                                   /* env_dir 1: rising envelope, held at the start level and restarted when the level changes. 255: falling envelope. */
        if (c->env_dir == 255 && c->vol) {
            int end = 0, ms = c->vol * c->env_period * 1000 / 64;
            if (ms > 1020) { end = c->vol - 1020 * 64 / (c->env_period * 1000); ms = 1020; }
            sustain = end * 255 / c->vol; dec_ms = ms;
        }
    }
    b[0] = (uint8_t)wave; b[1] = (uint8_t)(vol > 255 ? 255 : vol);
    put16(b + 2, hz_play);
    b[6] = 1; b[7] = (uint8_t)(dec_ms / 4); b[8] = (uint8_t)sustain; b[9] = (uint8_t)(hold_ms / 10); b[10] = 1;
    stop(ch);
    int j = 0;
    while (busy[j]) j++;
    int got = p_sfx(b);
    if (got >= 0 && got != j) gb_sound_mismatch++;
    busy[j] = (uint8_t)(ch + 1);
    S[ch].voice = (int8_t)j;
    S[ch].duty = (uint8_t)wave; S[ch].hz = (uint16_t)hz; S[ch].v0 = c->vol; S[ch].dir = c->env_dir; S[ch].period = c->env_period; S[ch].start = frame_no;
    S[ch].expire = frame_no + 2400 * 10 / FRAME_MS_X10;
    gb_sound_starts++;
}
void gb_sound_frame(void) {
    frame_no++;
    for (int ch = 0; ch < 4; ch++) {
        gb_chan_t c;
        int on = gb_apu_chan(ch, &c), trig = gb_apu_trigger[ch];
        gb_apu_trigger[ch] = 0;
        if (!(gb_sound_mask >> ch & 1)) { stop(ch); continue; }
        int hz = on ? gb_sound_pitch_hz(ch, &c) : 0;
        if (!on || hz >= 11000 || (c.vol == 0 && c.env_dir != 1)) { stop(ch); continue; }
        voice_state_t *s = &S[ch];
        int predicted = s->v0;
        if (s->dir == 255) { predicted = s->v0 - ((frame_no - s->start) * FRAME_MS_X10 * 64 / 10000) / s->period; if (predicted < 0) predicted = 0; }
        int wave = ch < 2 ? c.duty : ch == 3 ? (c.nwidth ? 7 + CH_NOISE_SHORT_SLOT : 6) : s->duty;
        int bad = s->voice < 0 || trig || frame_no >= s->expire || (ch != 2 && wave != s->duty)
            || (s->dir != 255 ? c.vol != s->v0 : abs_i(c.vol - predicted) > 1)
            || abs_i(hz - s->hz) * 100 > hz * PITCH_PCT;
        if (bad) start(ch, &c, hz);
    }
}
