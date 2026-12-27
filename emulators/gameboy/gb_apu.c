/* Register-level model of the Game Boy sound unit. No sample generation: gb_sound.c turns the channel state into engine voices. */
#include "gb_apu.h"

typedef struct {
    uint8_t en, dac, len_en, duty, vol, env_init, env_dir, env_period, env_timer;
    uint16_t len, freq;
} ch_t;
static struct {
    ch_t c[4];
    uint8_t power, fs, skip, nr[0x30];
    uint32_t sysctr;
    uint16_t shadow; uint8_t sw_timer, sw_on, sw_neg_used;
    uint8_t wave[16];
} A;
uint8_t gb_apu_trigger[4];

static const uint8_t MASK[0x30] = {    /* bits that read as 1 */
    0x80,0x3F,0x00,0xFF,0xBF, 0xFF,0x3F,0x00,0xFF,0xBF, 0x7F,0xFF,0x9F,0xFF,0xBF, 0xFF,0xFF,0x00,0x00,0xBF,
    0x00,0x00,0x70, 0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0 };

static int sweep_calc(void) {
    int d = A.shadow >> (A.nr[0] & 7), n = (A.nr[0] & 8) ? A.shadow - d : A.shadow + d;
    if (A.nr[0] & 8) A.sw_neg_used = 1;
    if (n > 2047) A.c[0].en = 0;
    return n;
}
static void env_clock(ch_t *c) {
    if (!c->env_period) return;
    if (c->env_timer && --c->env_timer) return;
    c->env_timer = c->env_period;
    if (c->env_dir && c->vol < 15) c->vol++; else if (!c->env_dir && c->vol > 0) c->vol--;
}
void gb_apu_frame_seq(void) {
    if (!A.power) return;
    if (A.skip) { A.skip = 0; return; }
    int s = (A.fs + 1) & 7;
    A.fs = (uint8_t)s;
    if (!(s & 1)) for (int i = 0; i < 4; i++) { ch_t *c = &A.c[i]; if (c->len_en && c->len && --c->len == 0) c->en = 0; }
    if (s == 2 || s == 6) {
        if (A.sw_timer && --A.sw_timer == 0) {
            A.sw_timer = (uint8_t)((A.nr[0] >> 4 & 7) ? (A.nr[0] >> 4 & 7) : 8);
            if (A.sw_on && (A.nr[0] >> 4 & 7)) {
                int n = sweep_calc();
                if (n <= 2047 && (A.nr[0] & 7)) { A.shadow = A.c[0].freq = (uint16_t)n; sweep_calc(); }
            }
        }
    }
    if (s == 7) { env_clock(&A.c[0]); env_clock(&A.c[1]); env_clock(&A.c[3]); }
}
int gb_apu_sync(uint32_t sysctr, int limit) {
    int n = (int)(((sysctr >> 13) - (A.sysctr >> 13)) & 7), run = n < limit ? n : limit;
    for (int i = 0; i < run; i++) gb_apu_frame_seq();
    A.sysctr = sysctr;
    return run;
}
static void trigger(int i) {
    ch_t *c = &A.c[i];
    gb_apu_trigger[i]++;
    c->en = c->dac;
    if (!c->len) { c->len = i == 2 ? 256 : 64; if (c->len_en && !(A.fs & 1)) c->len--; }
    if (i != 2) { c->vol = c->env_init; c->env_timer = c->env_period ? c->env_period : 8; }
    if (i == 0) {
        A.shadow = c->freq; A.sw_neg_used = 0;
        A.sw_timer = (uint8_t)((A.nr[0] >> 4 & 7) ? (A.nr[0] >> 4 & 7) : 8);
        A.sw_on = (A.nr[0] >> 4 & 7) || (A.nr[0] & 7);
        if (A.nr[0] & 7) sweep_calc();
    }
}
static void power(int on) {
    if (!on) {
        for (int i = 0; i < 0x16; i++) A.nr[i] = 0;
        for (int i = 0; i < 4; i++) { uint16_t l = A.c[i].len; A.c[i] = (ch_t){ 0 }; A.c[i].len = l; }
        A.nr[0x16] = 0; A.nr[0x15] = 0;
    } else { A.fs = 7; A.skip = (A.sysctr & 0x1000) != 0; }   /* powered on while DIV bit 4 is set: the next step is lost */
    A.power = (uint8_t)on;
}
void gb_apu_init(void) {
    static const uint8_t POST[0x17] = { 0x80,0xBF,0xF3,0xFF,0xBF, 0,0x3F,0x00,0xFF,0xBF, 0x7F,0xFF,0x9F,0xFF,0xBF, 0,0xFF,0x00,0x00,0xBF, 0x77,0xF3,0xF1 };
    for (int i = 0; i < 0x30; i++) A.nr[i] = i < 0x17 ? POST[i] : 0;
    for (int i = 0; i < 4; i++) A.c[i] = (ch_t){ 0 };
    for (int i = 0; i < 4; i++) gb_apu_trigger[i] = 0;
    A.power = 1; A.sysctr = 0xAB00;
    ch_t *c = &A.c[0];                       /* the boot ROM's chime leaves channel 1 enabled at volume 0 */
    c->en = c->dac = 1; c->duty = 2; c->env_init = 15; c->env_period = 3; c->freq = 0x7FF;
    for (int i = 0; i < 16; i++) A.wave[i] = (uint8_t)((i & 1) ? 0xFF : 0x00);
}
uint8_t gb_apu_rd(uint8_t r) {
    if (r >= 0x30) return A.wave[r - 0x30];
    if (r == 0x26) return (uint8_t)(0x70 | A.power << 7 | A.c[0].en | A.c[1].en << 1 | A.c[2].en << 2 | A.c[3].en << 3);
    return (uint8_t)(A.nr[r - 0x10] | MASK[r - 0x10]);
}
void gb_apu_wr(uint8_t r, uint8_t v) {
    if (r >= 0x30) { A.wave[r - 0x30] = v; return; }
    if (r == 0x26) { if ((v & 0x80) != (A.power << 7)) power(v >> 7); return; }
    int k = r - 0x10;
    if (!A.power) {
        if (r == 0x11 || r == 0x16 || r == 0x20) A.c[r == 0x11 ? 0 : r == 0x16 ? 1 : 3].len = (uint16_t)(64 - (v & 63));
        else if (r == 0x1B) A.c[2].len = (uint16_t)(256 - v);
        return;
    }
    static const int8_t CH[0x14] = { 0,0,0,0,0, -1, 1,1,1,1, 2,2,2,2,2, -1, 3,3,3,3 };
    int ch = k < 0x14 ? CH[k] : -1;
    ch_t *c = ch >= 0 ? &A.c[ch] : 0;
    int kind = ch < 0 ? -1 : ch == 1 ? k - 5 : ch == 3 ? k - 15 : k % 5;
    if (r == 0x10 && (A.nr[0] & 8) && !(v & 8) && A.sw_neg_used) A.c[0].en = 0;
    A.nr[k] = v;
    switch (kind) {
    case 0: if (ch == 2) { c->dac = v >> 7; if (!c->dac) c->en = 0; } break;
    case 1: c->len = (uint16_t)((ch == 2 ? 256 : 64) - (ch == 2 ? v : (v & 63))); if (ch != 2) c->duty = v >> 6; break;
    case 2:
        if (ch == 2) break;
        c->env_init = v >> 4; c->env_dir = v >> 3 & 1; c->env_period = v & 7; c->dac = (v & 0xF8) != 0;
        if (!c->dac) c->en = 0;
        break;
    case 3: if (ch != 3) c->freq = (uint16_t)((c->freq & 0x700) | v); break;
    case 4: {
        int was = c->len_en;
        c->len_en = v >> 6 & 1; if (ch != 3) c->freq = (uint16_t)((c->freq & 0xFF) | (v & 7) << 8);
        if (!was && c->len_en && !(A.fs & 1) && c->len && --c->len == 0 && !(v & 0x80)) c->en = 0;
        if (v & 0x80) trigger(ch);
        break; }
    }
}
int gb_apu_chan(int i, gb_chan_t *o) {
    ch_t *c = &A.c[i];
    uint8_t routed = (uint8_t)((A.nr[0x15] | A.nr[0x15] >> 4) >> i & 1);
    o->vol = i == 2 ? (uint8_t)(((A.nr[0x0C] >> 5 & 3) == 0) ? 0 : 15 >> ((A.nr[0x0C] >> 5 & 3) - 1)) : c->vol;
    o->duty = c->duty; o->env_dir = c->env_dir ? 1 : 255; o->env_period = c->env_period; o->env_left = c->env_timer;
    if (!c->env_period || i == 2) o->env_dir = 0;
    o->freq = c->freq; o->nshift = A.nr[0x12] >> 4; o->nwidth = A.nr[0x12] >> 3 & 1; o->ndiv = A.nr[0x12] & 7;
    o->len_left = c->len_en ? (int16_t)c->len : -1;
    o->on = (uint8_t)(A.power && c->dac && c->en && routed);
    return o->on;
}
uint8_t gb_apu_master(void) { uint8_t l = A.nr[0x14] >> 4 & 7, r = A.nr[0x14] & 7; return (uint8_t)((l > r ? l : r) + 1); }
const uint8_t *gb_apu_wave(void) { return A.wave; }
