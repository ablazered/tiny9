/* md_ym.c - the YM2612 of the Mega Drive in C, after ymfm by Aaron Giles (https://github.com/aaronsgiles/ymfm, commit 7c14828549bcfc0fde5347aa32518eb25386d68b, src/ymfm_fm.ipp and src/ymfm_opn.cpp), cut down to this one chip:
 * the tables, the envelopes, the phases, the LFO and the timers are ymfm's, and tools/ym_diff.sh compares the two sample by sample. Mono, resampled here to the rate of the engine's ring (the mean over each output sample).
 * BSD 3-Clause License
 *
 * Copyright (c) 2021, Aaron Giles
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this
 *    list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice,
 *    this list of conditions and the following disclaimer in the documentation
 *    and/or other materials provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its
 *    contributors may be used to endorse or promote products derived from
 *    this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
 * CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
 * OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */
#include "md.h"

static const uint16_t SIN[256] = {      /* -log2 of a quarter sine wave, 4.8 fixed point */
    2137, 1731, 1543, 1419, 1326, 1252, 1190, 1137, 1091, 1050, 1013, 979, 949, 920, 894, 869, 846, 825, 804, 785, 767, 749, 732, 717, 701, 687, 672, 659, 646, 633, 621, 609,
    598, 587, 576, 566, 556, 546, 536, 527, 518, 509, 501, 492, 484, 476, 468, 461, 453, 446, 439, 432, 425, 418, 411, 405, 399, 392, 386, 380, 375, 369, 363, 358,
    352, 347, 341, 336, 331, 326, 321, 316, 311, 307, 302, 297, 293, 289, 284, 280, 276, 271, 267, 263, 259, 255, 251, 248, 244, 240, 236, 233, 229, 226, 222, 219,
    215, 212, 209, 205, 202, 199, 196, 193, 190, 187, 184, 181, 178, 175, 172, 169, 167, 164, 161, 159, 156, 153, 151, 148, 146, 143, 141, 138, 136, 134, 131, 129,
    127, 125, 122, 120, 118, 116, 114, 112, 110, 108, 106, 104, 102, 100, 98, 96, 94, 92, 91, 89, 87, 85, 83, 82, 80, 78, 77, 75, 74, 72, 70, 69,
    67, 66, 64, 63, 62, 60, 59, 57, 56, 55, 53, 52, 51, 49, 48, 47, 46, 45, 43, 42, 41, 40, 39, 38, 37, 36, 35, 34, 33, 32, 31, 30,
    29, 28, 27, 26, 25, 24, 23, 23, 22, 21, 20, 20, 19, 18, 17, 17, 16, 15, 15, 14, 13, 13, 12, 12, 11, 10, 10, 9, 9, 8, 8, 7,
    7, 7, 6, 6, 5, 5, 5, 4, 4, 4, 3, 3, 3, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0 };
static const uint16_t EXP[256] = {
    1018, 1013, 1007, 1002, 996, 991, 986, 980, 975, 969, 964, 959, 953, 948, 942, 937, 932, 927, 921, 916, 911, 906, 900, 895, 890, 885, 880, 874, 869, 864, 859, 854,
    849, 844, 839, 834, 829, 824, 819, 814, 809, 804, 799, 794, 789, 784, 779, 774, 770, 765, 760, 755, 750, 745, 741, 736, 731, 726, 722, 717, 712, 708, 703, 698,
    693, 689, 684, 680, 675, 670, 666, 661, 657, 652, 648, 643, 639, 634, 630, 625, 621, 616, 612, 607, 603, 599, 594, 590, 585, 581, 577, 572, 568, 564, 560, 555,
    551, 547, 542, 538, 534, 530, 526, 521, 517, 513, 509, 505, 501, 496, 492, 488, 484, 480, 476, 472, 468, 464, 460, 456, 452, 448, 444, 440, 436, 432, 428, 424,
    420, 416, 412, 409, 405, 401, 397, 393, 389, 385, 382, 378, 374, 370, 367, 363, 359, 355, 352, 348, 344, 340, 337, 333, 329, 326, 322, 318, 315, 311, 308, 304,
    300, 297, 293, 290, 286, 283, 279, 276, 272, 268, 265, 262, 258, 255, 251, 248, 244, 241, 237, 234, 231, 227, 224, 220, 217, 214, 210, 207, 204, 200, 197, 194,
    190, 187, 184, 181, 177, 174, 171, 168, 164, 161, 158, 155, 152, 148, 145, 142, 139, 136, 133, 130, 126, 123, 120, 117, 114, 111, 108, 105, 102, 99, 96, 93,
    90, 87, 84, 81, 78, 75, 72, 69, 66, 63, 60, 57, 54, 51, 48, 45, 42, 40, 37, 34, 31, 28, 25, 22, 20, 17, 14, 11, 8, 6, 3, 0 };
static const uint32_t STEP[64] = {      /* Envelope increments for each rate: 8 steps of 4 bits each, with the last step in the highest bits */
    0x00000000, 0x00000000, 0x10101010, 0x10101010, 0x10101010, 0x10101010, 0x11101110, 0x11101110,
    0x10101010, 0x10111010, 0x11101110, 0x11111110, 0x10101010, 0x10111010, 0x11101110, 0x11111110,
    0x10101010, 0x10111010, 0x11101110, 0x11111110, 0x10101010, 0x10111010, 0x11101110, 0x11111110,
    0x10101010, 0x10111010, 0x11101110, 0x11111110, 0x10101010, 0x10111010, 0x11101110, 0x11111110,
    0x10101010, 0x10111010, 0x11101110, 0x11111110, 0x10101010, 0x10111010, 0x11101110, 0x11111110,
    0x10101010, 0x10111010, 0x11101110, 0x11111110, 0x10101010, 0x10111010, 0x11101110, 0x11111110,
    0x11111111, 0x21112111, 0x21212121, 0x22212221, 0x22222222, 0x42224222, 0x42424242, 0x44424442,
    0x44444444, 0x84448444, 0x84848484, 0x88848884, 0x88888888, 0x88888888, 0x88888888, 0x88888888 };
static const uint8_t DETUNE[32][4] = {
    { 0, 0, 1, 2 }, { 0, 0, 1, 2 }, { 0, 0, 1, 2 }, { 0, 0, 1, 2 }, { 0, 1, 2, 2 }, { 0, 1, 2, 3 }, { 0, 1, 2, 3 }, { 0, 1, 2, 3 },
    { 0, 1, 2, 4 }, { 0, 1, 3, 4 }, { 0, 1, 3, 4 }, { 0, 1, 3, 5 }, { 0, 2, 4, 5 }, { 0, 2, 4, 6 }, { 0, 2, 4, 6 }, { 0, 2, 5, 7 },
    { 0, 2, 5, 8 }, { 0, 3, 6, 8 }, { 0, 3, 6, 9 }, { 0, 3, 7, 10 }, { 0, 4, 8, 11 }, { 0, 4, 8, 12 }, { 0, 4, 9, 13 }, { 0, 5, 10, 14 },
    { 0, 5, 11, 16 }, { 0, 6, 12, 17 }, { 0, 6, 13, 19 }, { 0, 7, 14, 20 }, { 0, 8, 16, 22 }, { 0, 8, 16, 22 }, { 0, 8, 16, 22 }, { 0, 8, 16, 22 } };
static const uint8_t PM_SHIFT[8][8] = {
    { 0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77 }, { 0x77, 0x77, 0x77, 0x77, 0x72, 0x72, 0x72, 0x72 },
    { 0x77, 0x77, 0x77, 0x72, 0x72, 0x72, 0x17, 0x17 }, { 0x77, 0x77, 0x72, 0x72, 0x17, 0x17, 0x12, 0x12 },
    { 0x77, 0x77, 0x72, 0x17, 0x17, 0x17, 0x12, 0x07 }, { 0x77, 0x77, 0x17, 0x12, 0x07, 0x07, 0x02, 0x01 },
    { 0x77, 0x77, 0x17, 0x12, 0x07, 0x07, 0x02, 0x01 }, { 0x77, 0x77, 0x17, 0x12, 0x07, 0x07, 0x02, 0x01 } };

enum { ATTACK, DECAY, SUSTAIN, RELEASE };
enum { QUIET = 0x380, PERIOD = 144 * 7 * 256 / 3 };       /* PERIOD: one chip sample (144 clocks of the 68000) in units of 1/1280 Z80 cycle */
typedef struct {
    uint32_t phase, step;
    uint32_t freq;
    int32_t detune;
    uint16_t env, tl, sustain;
    uint8_t rate[4], mul, state, inverted, key, live, am, ssg;      /* live: bit 0 is the key from register 0x28, bit 1 the key from CSM. ssg: bit 3 enables SSG-EG, bits 0..2 are the mode. */
} op_t;
typedef struct { op_t op[4]; int32_t fb0, fb1, fb_in; uint8_t alg, feedback, out, ams, pms; } ch_t;
static struct {
    ch_t ch[6];
    uint8_t reg[512], lfo_am, dac_on, stale, status, on_a, on_b;
    uint16_t addr;
    int32_t dac, left_a, left_b, busy;
    uint32_t env_count, lfo_count, clocks;
    int32_t now, step, into;             /* now: generated time in this frame. step: output sample length. into: filled part of the current sample. All in 1/1280 Z80 cycle. */
    int64_t sum;
} y;
static int16_t out[PSG_OUT_MAX];
static int count, wave[1024];

static void catch_up(int32_t t);
void ym_reset(void) {
    uint8_t *b = (uint8_t *)&y;
    for (unsigned i = 0; i < sizeof y; i++) b[i] = 0;
    for (int i = 0; i < 1024; i++) wave[i] = SIN[i & 256 ? ~i & 255 : i & 255] | (i & 512 ? 0x8000 : 0);
    for (int c = 0; c < 6; c++) { y.reg[(c / 3) * 256 + 0xB4 + c % 3] = 0xC0; for (int o = 0; o < 4; o++) { y.ch[c].op[o].env = 0x3FF; y.ch[c].op[o].state = RELEASE; } }
    y.stale = 63; y.step = 41613 * 5; count = 0;
}
void ym_reset_at(int32_t t) {
    catch_up(t);
    const int32_t now = y.now, step = y.step, into = y.into, n = count;
    const int64_t sum = y.sum;
    ym_reset();
    y.now = now; y.step = step; y.into = into; y.sum = sum; count = n;
}
void ym_rate(int32_t s) { y.step = s * 5; }
static uint32_t phase_step(const ch_t *c, const op_t *o, int32_t pm) {
    uint32_t fnum = (o->freq & 0x7FF) << 1;
    if (c->pms) {
        const uint32_t bits = o->freq >> 4 & 0x7F, sh = PM_SHIFT[c->pms][(pm < 0 ? -pm : pm) & 7];
        int32_t adj = (int32_t)((bits >> (sh & 15)) + (bits >> (sh >> 4)));
        if (c->pms > 5) adj <<= c->pms - 5;
        adj >>= 2;
        fnum = (fnum + (uint32_t)(pm < 0 ? -adj : adj)) & 0xFFF;
    }
    const uint32_t s = (((fnum << (o->freq >> 11 & 7)) >> 2) + (uint32_t)o->detune) & 0x1FFFF;
    return s * o->mul >> 1;
}
static void start_attack(op_t *o, int again) {
    if (o->state == ATTACK) return;
    o->state = ATTACK;
    if (!again) { o->inverted = o->ssg >> 3 & o->ssg >> 2 & 1; o->phase = 0; }
    if (o->rate[ATTACK] >= 62) o->env = 0;
}
static uint8_t rate_of(uint32_t raw, uint32_t ksr) { return (uint8_t)(raw == 0 ? 0 : raw + ksr > 63 ? 63 : raw + ksr); }
static void refresh(int n) {
    static const uint8_t SLOT[4] = { 0, 8, 4, 12 };
    ch_t *c = &y.ch[n];
    const uint8_t *r = y.reg + (n / 3) * 256 + n % 3, *m = y.reg;
    c->alg = r[0xB0] & 7; c->feedback = r[0xB0] >> 3 & 7; c->out = r[0xB4] >> 6; c->ams = r[0xB4] >> 4 & 3; c->pms = r[0xB4] & 7;
    for (int i = 0; i < 4; i++) {
        op_t *o = &c->op[i];
        const uint8_t *q = r + SLOT[i];
        o->freq = (uint32_t)(r[0xA4] & 63) << 8 | r[0xA0];
        if (n == 2 && m[0x27] >> 6 && i < 3) { static const uint8_t F[3] = { 1, 2, 0 }; const int k = i == 0 ? F[0] : i == 1 ? F[1] : F[2]; o->freq = (uint32_t)(m[0xAC + k] & 63) << 8 | m[0xA8 + k]; }
        const uint32_t code = (o->freq >> 10 & 15) << 1 | (0xFE80 >> (o->freq >> 7 & 15) & 1), dt = q[0x30] >> 4 & 7;
        o->detune = dt & 4 ? -(int32_t)DETUNE[code][dt & 3] : DETUNE[code][dt & 3];
        o->mul = (uint8_t)((q[0x30] & 15) * 2); if (!o->mul) o->mul = 1;
        o->tl = (uint16_t)((q[0x40] & 127) << 3);
        const uint32_t sl = q[0x80] >> 4;
        o->sustain = (uint16_t)((sl | ((sl + 1) & 16)) << 5);
        const uint32_t ksr = code >> (q[0x50] >> 6 ^ 3);
        o->rate[ATTACK] = rate_of((q[0x50] & 31u) * 2, ksr); o->rate[DECAY] = rate_of((q[0x60] & 31u) * 2, ksr);
        o->rate[SUSTAIN] = rate_of((q[0x70] & 31u) * 2, ksr); o->rate[RELEASE] = rate_of((q[0x80] & 15u) * 4 + 2, ksr);
        o->am = q[0x60] >> 7; o->ssg = q[0x90] & 15;
        o->step = phase_step(c, o, 0);
        const int key = o->live != 0;
        o->live &= 1;
        if (key != o->key) {
            o->key = (uint8_t)key;
            if (key) start_attack(o, 0);
            else if (o->state != RELEASE) {
                o->state = RELEASE;
                if (o->inverted) { o->env = (0x200 - o->env) & 0x3FF; o->inverted = 0; }
            }
        }
    }
}
static void ssg_turn(op_t *o) {
    const int mode = o->ssg & 7;
    if (mode & 1) {
        o->inverted = (mode >> 2 ^ mode >> 1) & 1;
        if (o->state != ATTACK) o->env = o->inverted ? 0x200 : 0x3FF;
    } else {
        o->inverted ^= mode >> 1 & 1;
        if (o->state == DECAY || o->state == SUSTAIN) start_attack(o, 1);
        if (!(mode & 2)) o->phase = 0;
    }
    if (o->state == RELEASE) o->env = 0x3FF;
}
static void envelope(op_t *o, uint32_t n) {
    if (o->state == ATTACK && o->env == 0) o->state = DECAY;
    if (o->state == DECAY && o->env >= o->sustain) o->state = SUSTAIN;
    const uint32_t rate = o->rate[o->state], sh = rate >> 2;
    n <<= sh;
    if (n & 0x7FF) return;
    const uint32_t d = STEP[rate] >> (n >> (sh <= 11 ? 11 : sh) & 7) * 4 & 15;
    if (o->state == ATTACK) { if (rate < 62) o->env = (uint16_t)(o->env + ((int32_t)(~(uint32_t)o->env * d) >> 4)); return; }
    if (!(o->ssg & 8)) o->env = (uint16_t)(o->env + d); else if (o->env < 0x200) o->env = (uint16_t)(o->env + 4 * d);
    if (o->env >= 0x400) o->env = 0x3FF;
}
static inline int32_t volume(const op_t *o, int32_t mod, uint32_t am) {
    if (o->env > QUIET) return 0;
    uint32_t e = o->env;
    if (o->inverted) e = (0x200 - e) & 0x3FF;
    if (o->am) e += am;
    e += o->tl;
    if (e > 0x3FF) e = 0x3FF;
    const uint32_t s = (uint32_t)wave[((o->phase >> 10) + (uint32_t)mod) & 1023], a = (s & 0x7FFF) + (e << 2);
    const int32_t v = (int32_t)((EXP[a & 255] | 0x400u) << 2 >> (a >> 8));
    return s & 0x8000 ? -v : v;
}
static int32_t clip(int32_t v) { return v > 256 ? 256 : v < -257 ? -257 : v; }
static int32_t crossover(int32_t v) { return v < 0 ? v - 3 : v + 4; }          /* models the step of the chip's DAC around zero */
static int32_t channel(ch_t *c) {
    const uint32_t am = (uint32_t)(y.lfo_am << 1) >> ((1 << (c->ams ^ 3)) - 1);
    const int32_t o1 = c->fb_in = volume(&c->op[0], c->feedback ? (c->fb0 + c->fb1) >> (10 - c->feedback) : 0, am);
    if (!c->out) return 0;
    const op_t *p = c->op;
#define V(i, m) volume(&p[i], (m) >> 1, am)
    int32_t o2, o3, r;
    switch (c->alg) {
    case 0: o2 = V(1, o1); o3 = V(2, o2); return clip(V(3, o3) >> 5);
    case 1: o2 = V(1, 0); o3 = V(2, o1 + o2); return clip(V(3, o3) >> 5);
    case 2: o2 = V(1, 0); o3 = V(2, o2); return clip(V(3, o1 + o3) >> 5);
    case 3: o2 = V(1, o1); o3 = V(2, 0); return clip(V(3, o2 + o3) >> 5);
    case 4: o2 = V(1, o1); o3 = V(2, 0); return clip((V(3, o3) >> 5) + (o2 >> 5));
    case 5: o2 = V(1, o1); o3 = V(2, o1); r = clip((V(3, o1) >> 5) + (o2 >> 5)); return clip(r + (o3 >> 5));
    case 6: o2 = V(1, o1); o3 = V(2, 0); r = clip((V(3, 0) >> 5) + (o2 >> 5)); return clip(r + (o3 >> 5));
    default: o2 = V(1, 0); o3 = V(2, 0); r = clip((V(3, 0) >> 5) + (o1 >> 5)); r = clip(r + (o2 >> 5)); return clip(r + (o3 >> 5));
    }
}
static int32_t lfo(void) {
    static const uint8_t MAX[8] = { 109, 78, 72, 68, 63, 45, 9, 6 };
    if (!(y.reg[0x22] & 8)) { y.lfo_count = 0; y.lfo_am = 0x3F; return 0; }
    const uint32_t sub = y.lfo_count++ & 255;
    if (sub >= MAX[y.reg[0x22] & 7]) y.lfo_count += 0x101 - sub;
    y.lfo_am = y.lfo_count >> 8 & 63;
    if (!(y.lfo_count >> 14 & 1)) y.lfo_am ^= 63;
    int32_t pm = y.lfo_count >> 10 & 7;
    if (y.lfo_count >> 13 & 1) pm ^= 7;
    return y.lfo_count >> 14 & 1 ? -pm : pm;
}
int32_t ym_sample(void) {                /* One mono chip sample (mean of left and right). A channel at full volume is about 5400. */
    y.clocks++;
    if (y.on_a && --y.left_a <= 0) {
        y.left_a = 1024 - (y.reg[0x24] << 2 | (y.reg[0x25] & 3));
        if (y.reg[0x27] & 4) y.status |= 1;
        if (y.reg[0x27] >> 6 == 2) { for (int i = 0; i < 4; i++) y.ch[2].op[i].live |= 2; y.stale |= 4; }
    }
    if (y.on_b && --y.left_b <= 0) { y.left_b = 16 * (256 - y.reg[0x26]); if (y.reg[0x27] & 8) y.status |= 2; }
    if (y.stale) {
        const uint8_t s = y.stale;
        y.stale = 0;
        for (int c = 0; c < 6; c++) if (s >> c & 1) { refresh(c); for (int i = 0; i < 4; i++) if (y.ch[c].op[i].live != y.ch[c].op[i].key) y.stale |= 1 << c; }
    }
    if ((++y.env_count & 3) == 3) y.env_count++;
    const int32_t pm = lfo();
    const int bend = y.reg[0x22] & 8, step_env = !(y.env_count & 3);
    int32_t sum = 0;
    for (int n = 0; n < 6; n++) {
        ch_t *c = &y.ch[n];
        c->fb0 = c->fb1; c->fb1 = c->fb_in;
        for (int i = 0; i < 4; i++) {
            op_t *o = &c->op[i];
            if (o->ssg & 8) { if (o->env & 0x200) ssg_turn(o); } else o->inverted = 0;
            if (step_env) envelope(o, y.env_count >> 2);
            o->phase += bend && c->pms ? phase_step(c, o, pm) : o->step;
        }
        if (n == 5 && y.dac_on) break;
        const int32_t v = crossover(channel(c));
        sum += v * (c->out & 1) + v * (c->out >> 1) + (c->out == 3 ? 0 : c->out ? 4 : 8);
    }
    if (y.dac_on) { const int32_t v = crossover(y.dac); const int o = y.ch[5].out; sum += v * (o & 1) + v * (o >> 1) + (o == 3 ? 0 : o ? 4 : 8); }
    return sum * 64 * 64 / (6 * 65);
}
/* t: Z80 cycles from the start of the frame */
static void catch_up(int32_t t) {
    const int32_t end = t * 1280;
    while (y.now + PERIOD <= end) {
        const int32_t v = ym_sample();
        int32_t rest = PERIOD;
        y.now += PERIOD;
        while (y.into + rest >= y.step) {
            const int32_t part = y.step - y.into;
            y.sum += (int64_t)v * part;
            if (count < PSG_OUT_MAX) out[count++] = (int16_t)(y.sum / y.step);
            y.sum = 0; y.into = 0; rest -= part;
        }
        y.sum += (int64_t)v * rest; y.into += rest;
    }
}
static void write_mode(uint8_t v) {
    y.reg[0x27] = v; y.stale = 63;
    if (v & 0x20) y.status &= ~2;
    if (v & 0x10) y.status &= ~1;
    if (!(v & 2)) y.on_b = 0; else if (!y.on_b) { y.on_b = 1; y.left_b = 16 * (256 - y.reg[0x26]) - (int32_t)(y.clocks & 15); }
    if (!(v & 1)) y.on_a = 0; else if (!y.on_a) { y.on_a = 1; y.left_a = 1024 - (y.reg[0x24] << 2 | (y.reg[0x25] & 3)); }
}
void ym_write_now(int port, uint8_t v) {
    if (port == 0) { y.addr = v; return; }
    if (port == 2) { y.addr = 0x100 | v; return; }
    const int a = y.addr, low = a & 255;
    if (low < 0x30) {
        if (a >= 0x100 || port == 3) return;
        switch (a) {
        case 0x27: write_mode(v); return;
        case 0x28: {
            y.reg[a] = v;
            if ((v & 3) == 3) return;
            const int c = (v & 3) + (v & 4 ? 3 : 0);
            for (int i = 0; i < 4; i++) y.ch[c].op[i].live = (uint8_t)((y.ch[c].op[i].live & 2) | (v >> (4 + i) & 1));
            y.stale |= 1 << c;
            return; }
        case 0x2A: y.dac = (y.dac & 1) | ((v ^ 0x80) << 1); if (y.dac & 0x100) y.dac |= ~0x1FF; else y.dac &= 0x1FF; return;
        case 0x2B: y.dac_on = v >> 7; return;
        case 0x2C: y.dac = (y.dac & ~1) | (v >> 3 & 1); return;
        default: y.reg[a] = v; return;
        }
    }
    if ((low & 0xF0) == 0xA0) {
        if ((low & 3) == 3) return;
        const int latch = 0xB8 | (low >> 3 & 1);
        if (low & 4) { y.reg[latch] = v & 63; return; }
        y.reg[a] = v; y.reg[a | 4] = y.reg[latch];
        y.stale = 63;
        return;
    }
    if ((low & 0xF8) == 0xB8 || (low & 3) == 3) return;
    y.reg[a] = v;
    y.stale |= 1 << ((low & 3) + (a >= 0x100 ? 3 : 0));
}
void ym_write(int port, uint8_t v, int32_t t) { catch_up(t); ym_write_now(port, v); if (port & 1) y.busy = t + 90; }
uint8_t ym_status(int32_t t) { catch_up(t); return y.status | (t < y.busy ? 0x80 : 0); }
int ym_end_frame(int32_t t, int32_t frame_t, const int16_t **o) {
    catch_up(t);
    y.now -= frame_t * 1280; y.busy -= frame_t;
    const int n = count;
    count = 0; *o = out;
    return n;
}
