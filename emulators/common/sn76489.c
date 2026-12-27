/* SN76489 sound chip: three square wave channels and a noise channel. Source: Maxim, "SN76489 notes" (smspower.org). */
#include "sn76489.h"

enum { TICK = 16 * 256 };                           /* The chip counts once every 16 Z80 cycles. Times here are in Z80 cycles times 256. */
static const uint16_t VOL[16] = { 8000, 6355, 5048, 4009, 3185, 2530, 2010, 1596, 1268, 1007, 800, 635, 505, 401, 318, 0 };
static struct {
    uint16_t tone[3]; uint8_t vol[4], noise, latch, stereo;
    uint8_t high[4];                                /* Index 3 is the flip-flop that clocks the noise. */
    int32_t left[4];
    uint16_t lfsr;
    int32_t step, now;                              /* now: time from the frame start up to which samples are made. Below 0: a sample began in the previous frame. */
    int32_t x, y;
} p;
static int ti, count;
static int16_t out[PSG_OUT_MAX];

void psg_reset(int ti_chip) {
    uint8_t *b = (uint8_t *)&p;
    for (unsigned i = 0; i < sizeof p; i++) b[i] = 0;
    for (int i = 0; i < 4; i++) { p.vol[i] = 15; p.left[i] = TICK; }
    p.lfsr = 0x8000; p.stereo = 0xFF; p.step = 41613; ti = ti_chip; count = 0;
}
void psg_rate(int32_t s) { p.step = s; }
static void shift(void) {
    const uint32_t s = p.lfsr;
    if (ti) p.lfsr = (uint16_t)(s >> 1 | ((p.noise & 4 ? (s ^ s >> 1) : s) & 1) << 14);
    else p.lfsr = (uint16_t)(s >> 1 | ((p.noise & 4 ? (s ^ s >> 3) : s) & 1) << 15);
}
static void sample(void) {
    const int32_t len = p.step;
    uint32_t whole = 0, part = 0;
    for (int c = 0; c < 4; c++) {
        const uint32_t both = (p.stereo >> c & 1) + (p.stereo >> (c + 4) & 1u), vol = VOL[p.vol[c]] * both / 2;
        const int32_t n = c < 3 ? p.tone[c] : (p.noise & 3) == 3 ? p.tone[2] : 16 << (p.noise & 3);
        if (c < 3 && n < 2) { whole += vol; continue; }     /* A period of 0 or 1 gives a constant level, which is used to play samples through the volume. */
        if (p.left[c] > len) { p.left[c] -= len; if (c < 3 ? p.high[c] : p.lfsr & 1) whole += vol; continue; }
        int32_t t = len, on = 0;
        const int32_t turn = (n ? n : 1) * TICK;
        while (p.left[c] <= t) {
            if (c < 3 ? p.high[c] : p.lfsr & 1) on += p.left[c];
            t -= p.left[c];
            p.left[c] = turn; p.high[c] ^= 1;
            if (c == 3 && p.high[3]) shift();
        }
        if (c < 3 ? p.high[c] : p.lfsr & 1) on += t;
        p.left[c] -= t;
        part += (uint32_t)on * vol;
    }
    const int32_t x = (int32_t)(whole + (part ? part / (uint32_t)len : 0)), y = x - p.x + p.y - (p.y >> 8);
    p.x = x; p.y = y;
    if (count < PSG_OUT_MAX) out[count++] = (int16_t)(y > 32767 ? 32767 : y < -32768 ? -32768 : y);
}
static void catch_up(int32_t t) { const int32_t end = t * 256; while (p.now + p.step <= end) { sample(); p.now += p.step; } }
void psg_write(uint8_t v, int32_t t) {
    catch_up(t);
    if (v & 0x80) p.latch = v >> 4 & 7;
    const int c = p.latch >> 1;
    if (p.latch & 1) p.vol[c] = v & 15;
    else if (c == 3) { p.noise = v & 7; p.lfsr = ti ? 0x4000 : 0x8000; }
    else if (v & 0x80) p.tone[c] = (uint16_t)((p.tone[c] & 0x3F0) | (v & 15));
    else p.tone[c] = (uint16_t)((p.tone[c] & 15) | (v & 63) << 4);
}
void psg_stereo(uint8_t v, int32_t t) { catch_up(t); p.stereo = v; }
int psg_end_frame(int32_t t, int32_t frame_t, const int16_t **o) {
    catch_up(t);
    p.now -= frame_t * 256;
    const int n = count;
    count = 0; *o = out;
    return n;
}
