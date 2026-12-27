/* ST7305 RAM: 2x4 pixels per byte, upside down. Byte = (x>>1)*(h/4) + ((h-1-y)>>2), bit = 7 - (((h-1-y)&3)<<1 | (x&1)). Sources: the Sitronix ST7305 datasheet v0.2 (commands), the Waveshare ESP32-S3-RLCD-4.2 example display_bsp.cpp (RLCD_Init and RLCD_SetLandscapePixel: the packing and the window of the 400x300 panel) and the ESPHome component st7305 (github.com/esphome/esphome, esphome/components/st7305/st7305.cpp: the arithmetic of the changed window). */
#include "panels.h"

int t9_st7305_init(t9_st7305 *s, uint32_t *shown, int w, int h, int col0, int row0, int ink_set) {
    if (w < 8 || (w & 7) || h < 12 || h % 12 || col0 < 0 || col0 + h / 12 - 1 > 63 || row0 < 0 || row0 + w / 2 - 1 > 255) return -1;
    s->shown = shown; s->w = w; s->h = h; s->col0 = col0; s->row0 = row0; s->flip = ink_set ? 0 : 0xFF; s->valid = 0;
    return 0;
}
void t9_st7305_reset(t9_st7305 *s) { s->valid = 0; }

/* In: 8 columns of lines y+3 (top bits)..y. Out: RAM row bytes for columns 0-1 (top bits), 2-3, 4-5, 6-7. */
static uint32_t turn(uint32_t v) {
    uint32_t t = (v ^ (v >> 6)) & 0x00CC00CCu;
    v ^= t ^ (t << 6);
    t = (v ^ (v >> 12)) & 0x0000F0F0u;
    return v ^ t ^ (t << 12);
}

long t9_st7305_build(t9_st7305 *s, const uint8_t *phys, int stride, uint8_t *out, size_t cap, t9_st7305_window *win) {
    const int blocks = s->h / 4, cells = s->w / 8, bands = s->h / 12, valid = s->valid;
    const uint32_t flip = s->flip ? 0xFFFFFFFFu : 0;
    if (cap < T9_ST7305_BYTES(s->w, s->h) || stride < cells) return -1;
    int c0 = cells, c1 = -1, k0 = blocks, k1 = -1;
    uint32_t d0 = 0, d1 = 0;
    uint32_t *cell = s->shown;
    for (int k = 0; k < blocks; k++) {
        const uint8_t *l0 = phys + (size_t)(s->h - 4 - 4 * k) * (size_t)stride, *l1 = l0 + stride, *l2 = l1 + stride, *l3 = l2 + stride;
        for (int c = 0; c < cells; c++, cell++) {
            const uint32_t v = turn((uint32_t)l3[c] << 24 | (uint32_t)l2[c] << 16 | (uint32_t)l1[c] << 8 | l0[c]) ^ flip, d = v ^ *cell;
            if (!d) continue;
            *cell = v;
            if (c < c0) { c0 = c; d0 = 0; }
            if (c == c0) d0 |= d;
            if (c > c1) { c1 = c; d1 = 0; }
            if (c == c1) d1 |= d;
            if (k < k0) k0 = k;
            k1 = k;
        }
    }
    if (!valid) { c0 = 0; c1 = cells - 1; k0 = 0; k1 = blocks - 1; d0 = d1 = 0xFFFFFFFFu; s->valid = 1; }
    if (c1 < 0) return 0;
    int r0 = 4 * c0, r1 = 4 * c1 + 3;
    while (!(d0 >> 24)) { d0 <<= 8; r0++; }
    while (!(d1 & 0xFF)) { d1 >>= 8; r1--; }
    const int b0 = k0 / 3, b1 = k1 / 3, n = (b1 - b0 + 1) * 3;
    for (int k = 0; k < n; k++) {
        const uint32_t *from = s->shown + (size_t)(b0 * 3 + k) * (size_t)cells;
        uint8_t *o = out + k;
        for (int r = r0; r <= r1;) {
            const uint32_t v = from[r >> 2];
            if (r & 3 || r + 3 > r1) { *o = (uint8_t)(v >> (24 - 8 * (r & 3))); o += n; r++; continue; }
            o[0] = (uint8_t)(v >> 24); o[n] = (uint8_t)(v >> 16); o[2 * n] = (uint8_t)(v >> 8); o[3 * n] = (uint8_t)v;
            o += 4 * n; r += 4;
        }
    }
    win->caset[0] = (uint8_t)(s->col0 + bands - 1 - b1);
    win->caset[1] = (uint8_t)(s->col0 + bands - 1 - b0);
    win->raset[0] = (uint8_t)(s->row0 + r0);
    win->raset[1] = (uint8_t)(s->row0 + r1);
    return (long)(r1 - r0 + 1) * n;
}
