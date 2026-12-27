/* Source: the TMS9918A data manual. The undocumented mixes of modes follow Sean Young's "Undocumented TMS9918A/TMS9928A/TMS9929A behaviour". */
#include "sega.h"

/* Tones (0..127) of the 16 fixed colors at 85 % of their luminance, so that only white is as bright as the light of the screen. 0 is transparent. */
const uint8_t TMS_LUM[16] = { 0, 0, 66, 79, 41, 55, 46, 85, 51, 63, 80, 87, 58, 51, 87, 127 };

static void put8(uint8_t *row, int c, int bits, uint32_t ink, uint32_t paper) {
    uint32_t *o = (uint32_t *)(void *)(row + c * 8);
    const uint32_t p = (PX_TMS | paper) * 0x01010101u, d = ink ^ paper;
    o[0] = p ^ vdp_spread[bits & 255][0] * d; o[1] = p ^ vdp_spread[bits & 255][1] * d;
}
static void sprites(const uint8_t *reg, const uint8_t *vram, int line, uint8_t *row, uint32_t *mask, uint8_t *status) {
    const uint8_t *sat = vram + ((uint32_t)(reg[5] & 0x7F) << 7), *gen = vram + ((uint32_t)(reg[6] & 7) << 11);
    const int zoom = reg[1] & 1, big = reg[1] >> 1 & 1, h = (8 << big) << zoom;
    uint32_t taken[8] = { 0 };
    int n = 0, i = 0;
    for (; i < 32; i++) {
        const uint8_t *s = sat + i * 4;
        int y = s[0];
        if (y == 0xD0) break;
        if (++y > 0xE0) y -= 256;
        if (line < y || line >= y + h) continue;
        if (n++ == 4) { if (!(*status & 0x40)) *status = (uint8_t)((*status & 0xA0) | 0x40 | i); return; }
        const int dy = (line - y) >> zoom, color = s[3] & 15, x0 = s[1] - (s[3] & 0x80 ? 32 : 0);
        const uint8_t *p = gen + (big ? s[2] & 0xFC : s[2]) * 8 + dy;
        const uint32_t bits = (uint32_t)p[0] << 8 | (big ? p[16] : 0);
        if (!bits) continue;
        for (int x = 0; x < h; x++) {
            const int at = x0 + x;
            if (at < 0 || at > 255 || !(bits & 0x8000u >> (x >> zoom))) continue;
            const uint32_t bit = 1u << (at & 31);
            if (taken[at >> 5] & bit) { *status |= 0x20; continue; }
            taken[at >> 5] |= bit;
            if (row && color) { row[at] = (uint8_t)(PX_TMS | color); mask[at >> 5] |= bit; }
        }
    }
    if (!(*status & 0x40)) *status = (uint8_t)((*status & 0xE0) | (i < 32 ? i : 31));
}
void tms_line(const uint8_t *reg, const uint8_t *vram, int line, uint8_t *row, uint32_t *mask, uint8_t *status) {
    const int m1 = reg[1] >> 4 & 1, m2 = reg[0] >> 1 & 1, m3 = reg[1] >> 3 & 1;
    const uint8_t *name = vram + ((uint32_t)(reg[2] & 15) << 10);
    const uint32_t pat = (uint32_t)(reg[4] & 7) << 11;
    if (row) for (int i = 0; i < 8; i++) mask[i] = 0;
    if (!row) { }
    else if (m1) {
        const uint8_t ink = (uint8_t)(PX_TMS | reg[7] >> 4);
        for (int x = 0; x < 8; x++) row[x] = row[248 + x] = PX_TMS;
        name += (line >> 3) * 40;
        for (int c = 0; c < 40; c++) {
            const int bits = m3 ? 0xF0 : vram[(m2 ? ((pat & 0x2000) | ((uint32_t)(line & 0xC0) << 5 & pat)) : pat) + name[c] * 8u + (uint32_t)(line & 7)];
            for (int x = 0; x < 6; x++) row[8 + c * 6 + x] = bits & 0x80 >> x ? ink : PX_TMS;
        }
    } else if (m3) {
        name += (line >> 3) * 32;
        const uint32_t base = m2 ? (pat & 0x2000) | ((uint32_t)(line & 0xC0) << 5 & pat) : pat;
        for (int c = 0; c < 32; c++) { const uint8_t v = vram[base + name[c] * 8u + (uint32_t)(line >> 2 & 7)]; put8(row, c, 0xF0, v >> 4, v & 15); }
    } else {
        name += (line >> 3) * 32;
        const uint32_t third = (uint32_t)(line & 0xC0) << 2;
        if (m2) {                                   /* Graphics II: the low bits of registers 3 and 4 are masks */
            const uint32_t pmask = (uint32_t)(reg[4] & 3) << 8 | 0xFF, cmask = (uint32_t)(reg[3] & 0x7F) << 3 | 7;
            const uint8_t *g = vram + (pat & 0x2000) + (line & 7), *col = vram + ((uint32_t)(reg[3] & 0x80) << 6) + (line & 7);
            for (int c = 0; c < 32; c++) {
                const uint32_t t = name[c] | third;
                const uint8_t v = col[(t & cmask) * 8];
                put8(row, c, g[(t & pmask) * 8], v >> 4, v & 15);
            }
        } else {
            const uint8_t *col = vram + ((uint32_t)reg[3] << 6);
            for (int c = 0; c < 32; c++) { const uint8_t v = col[name[c] >> 3]; put8(row, c, vram[pat + name[c] * 8u + (uint32_t)(line & 7)], v >> 4, v & 15); }
        }
    }
    if (!m1) sprites(reg, vram, line, row, mask, status);
}
