/* T6W28 sound chip, based on ../common/sn76489.c. Source of the chip differences: "T6W28" in the notes of NgpCraft Emulator (Tixul, MIT). */
#include "ngp.h"

enum { TICK = 16 * 256 };                           /* All times are in units of 1/256 of a Z80 cycle. The chip counts once in 16 Z80 cycles. */
static const uint16_t VOL[16] = { 4000, 3177, 2524, 2005, 1592, 1265, 1005, 798, 634, 504, 400, 318, 252, 200, 159, 0 };
static struct {
    uint16_t tone[4]; uint8_t vol[2][4], noise, latch[2];
    uint8_t high[4];
    int32_t left[4];
    uint16_t lfsr;
    int32_t step, now, dac, dac_sum, dac_at;
    int32_t x, y;
} p;
static int count;
static int16_t out[PSG_OUT_MAX];

void psg_reset(void) {
    uint8_t *b = (uint8_t *)&p;
    for (unsigned i = 0; i < sizeof p; i++) b[i] = 0;
    for (int i = 0; i < 4; i++) { p.vol[0][i] = p.vol[1][i] = 15; p.left[i] = TICK; }
    p.lfsr = 0x4000; p.dac = 256; p.x = 256 * 32; p.step = 35665; count = 0;
}
void psg_rate(int32_t s) { p.step = s; }
static void sample(void) {
    const int32_t len = p.step;
    int32_t sum = 0;
    for (int c = 0; c < 4; c++) {
        const int32_t vol = VOL[p.vol[0][c]] + VOL[p.vol[1][c]], n = c < 3 ? p.tone[c] : (p.noise & 3) == 3 ? p.tone[3] : 16 << (p.noise & 3);
        int32_t t = len, on = 0;
        if (!vol && c < 3) continue;
        if (c < 3 && n < 8) on = len / 2;           /* A tone above the range of hearing is replaced by its mean level. */
        else {
            const int32_t turn = (n ? n : 1) * TICK;
            while (p.left[c] <= t) {
                if (c < 3 ? p.high[c] : p.lfsr & 1) on += p.left[c];
                t -= p.left[c];
                p.left[c] = turn; p.high[c] ^= 1;
                if (c == 3 && p.high[3]) p.lfsr = (uint16_t)(p.lfsr >> 1 | ((p.noise & 4 ? p.lfsr ^ p.lfsr >> 1 : p.lfsr) & 1) << 14);
            }
            if (c < 3 ? p.high[c] : p.lfsr & 1) on += t;
            p.left[c] -= t;
        }
        sum += on / 64 * vol / (len / 64);
    }
    p.dac_sum += p.dac * ((p.now + len - p.dac_at) >> 6);
    sum += p.dac_sum / (len >> 6) * 32;
    p.dac_sum = 0; p.dac_at = p.now + len;
    const int32_t y = sum - p.x + p.y - (p.y >> 8);
    p.x = sum; p.y = y;
    if (count < PSG_OUT_MAX) out[count++] = (int16_t)(y > 32767 ? 32767 : y < -32768 ? -32768 : y);
}
static void catch_up(int32_t t) { const int32_t end = t * 256; while (p.now + p.step <= end) { sample(); p.now += p.step; } }
void psg_write(int right, uint8_t v, int32_t t) {
    catch_up(t);
    if (v & 0x80) p.latch[right] = v >> 4 & 7;
    int c = p.latch[right] >> 1;
    if (p.latch[right] & 1) { p.vol[right][c] = v & 15; return; }
    if (right) {                                    /* The left port sets the tones. The right port sets the noise, and the third tone period of the right port is the noise period. */
        if (c == 3) { p.noise = v & 7; p.lfsr = 0x4000; }
        if (c != 2) return;
    }
    c = right ? 3 : c;
    if (c == 3 && !right) return;
    if (v & 0x80) p.tone[c] = (uint16_t)((p.tone[c] & 0x3F0) | (v & 15)); else p.tone[c] = (uint16_t)((p.tone[c] & 15) | (v & 63) << 4);
}
void psg_dac(int right, uint8_t v, int32_t t) {
    static uint8_t side[2] = { 128, 128 };
    catch_up(t);
    const int32_t at = t * 256;
    if (at > p.dac_at) { p.dac_sum += p.dac * ((at - p.dac_at) >> 6); p.dac_at = at; }
    side[right] = v;
    p.dac = side[0] + side[1];
}
int psg_end_frame(int32_t t, int32_t frame_t, const int16_t **o) {
    catch_up(t);
    p.now -= frame_t * 256; p.dac_at -= frame_t * 256;
    const int n = count;
    count = 0; *o = out;
    return n;
}
