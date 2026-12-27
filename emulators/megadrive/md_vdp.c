/* The Mega Drive video chip (315-5313) in mode 5. A whole line is drawn at its start, with the register values of that moment. Sources: Sega, "Genesis Technical Overview" and "Genesis Software Manual", Charles MacDonald, "Sega Genesis VDP documentation", Nemesis and others at SpritesMind. */
#include "md.h"
#include "../common/rgb.h"

enum { ST_PAL = 1, ST_BUSY = 2, ST_HBLANK = 4, ST_VBLANK = 8, ST_ODD = 16, ST_HIT = 32, ST_OVER = 64, ST_FRAME = 128, ST_EMPTY = 0x200 };
enum { PRIO = 0x40, SHADOW = 0x40, LIGHTER = 0x80 };

uint8_t mv_pixels[MD_W * MD_H] __attribute__((aligned(4)));
uint32_t mv_sprites[MD_H][10];
uint8_t mv_tones[256];
uint16_t *mv_colors;
static uint16_t vram[0x8000], cram[64], vsram[64];  /* Words are in host byte order: byte a of video memory is byte a ^ 1 of vram. */
static uint8_t reg[32], lum[64], pal, first, code, fill_waits, vint, hint, flags;
static uint16_t addr, latch, sat_cache[80 * 2];     /* The chip's cache of the first two words of every sprite, as last written. */
static uint32_t debt;                               /* Video memory access slots that a transfer has left to use. */
static int line_ctr, line_now, height, width, odd, over_before;
static uint8_t changed, still, drawing, picture_new;
static int pal_from;
static uint32_t plane_a[84], plane_b[84], sprite_line[84];    /* A line of pixels, 4 per word. Values 0..63 are the color. PRIO: the tile is in front. */

static int h40(void) { return reg[12] & 1; }
int mv_width(void) { return width; }
int mv_height(void) { return height; }
int mv_new_picture(void) { return picture_new; }

static uint8_t tone_of(uint32_t c) {
    const uint32_t r = (c >> 1 & 7) * 255 / 7, g = (c >> 5 & 7) * 255 / 7, b = (c >> 9 & 7) * 255 / 7, m = r > g ? (r > b ? r : b) : g > b ? g : b;
    return (uint8_t)((((54 * r + 183 * g + 19 * b) >> 8) * 5 + m * 3) >> 4);
}
static void make_tones(void) {
    for (int i = 0; i < 64; i++) { const uint32_t t = lum[i]; mv_tones[i] = (uint8_t)t; mv_tones[SHADOW + i] = (uint8_t)(t / 2); mv_tones[LIGHTER + i] = (uint8_t)(t / 2 + 64); }
    for (int i = 0; i < 64; i++) mv_tones[MP_TONE + i] = (uint8_t)(i * 2 + (i >> 5));
}
static void keep_colors(int a, int b) {
    uint16_t c[192];
    if (!mv_colors) return;
    for (int i = 0; i < 64; i++) {
        const uint32_t v = cram[i], r = (v >> 1 & 7) * 255 / 7, g = (v >> 5 & 7) * 255 / 7, u = (v >> 9 & 7) * 255 / 7;
        c[i] = rgb565(r, g, u); c[SHADOW + i] = rgb565(r / 2, g / 2, u / 2); c[LIGHTER + i] = rgb565(r / 2 + 128, g / 2 + 128, u / 2 + 128);
    }
    for (int l = a; l <= b; l++) for (int x = 0; x < width; x++) { const uint8_t p = mv_pixels[l * MD_W + x]; if (p < MP_TONE) mv_colors[l * MD_W + x] = c[p]; }
}
void mv_again(void) { changed = 1; still = drawing = 0; }
static void keep_tones(void) {
    changed = 1; still = 0;
    if (!drawing || line_now < 0 || line_now >= height || line_now < pal_from) return;
    make_tones(); keep_colors(pal_from, line_now);
    for (int l = pal_from; l <= line_now; l++) { uint8_t *p = mv_pixels + l * MD_W; for (int x = 0; x < MD_W; x++) p[x] = (uint8_t)(MP_TONE + (mv_tones[p[x]] >> 1)); }
    pal_from = line_now + 1;
}

static void vram_byte(uint32_t a, uint8_t v) {
    a &= 0xFFFF;
    uint8_t *p = (uint8_t *)vram + (a ^ 1);
    if (*p == v) return;
    *p = v; changed = 1; still = 0;
    const uint32_t base = (uint32_t)(reg[5] & (h40() ? 0x7E : 0x7F)) << 9, off = a - base;
    if (off < 640 && !(off & 4)) ((uint8_t *)sat_cache)[(off >> 3) * 4 + ((off & 3) ^ 1)] = v;
}
static void vram_word(uint32_t a, uint16_t v) {
    if (a & 1) { vram_byte(a & ~1u, (uint8_t)v); vram_byte(a, (uint8_t)(v >> 8)); }
    else { vram_byte(a, (uint8_t)(v >> 8)); vram_byte(a + 1, (uint8_t)v); }
}
static void put_word(uint16_t v) {
    switch (code & 15) {
    case 1: vram_word(addr, v); break;
    case 3: {
        const int i = addr >> 1 & 63;
        v &= 0xEEE;
        if (cram[i] != v) { keep_tones(); cram[i] = v; lum[i] = tone_of(v); }
        break; }
    case 5: { const int i = addr >> 1 & 63; if (i < 40 && vsram[i] != (v & 0x7FF)) { vsram[i] = v & 0x7FF; changed = 1; still = 0; } break; }
    default: break;
    }
    addr = (uint16_t)(addr + reg[15]);
}

static int blank(void) { return line_now < 0 || line_now >= height || !(reg[1] & 0x40); }
static void length_done(void) { reg[19] = reg[20] = 0; }
static void dma(void) {
    uint32_t n = (uint32_t)reg[19] | (uint32_t)reg[20] << 8;
    if (!n) n = 0x10000;
    if (!(reg[23] & 0x80)) {                        /* A transfer from 68000 memory. The source wraps within 128 KB. */
        uint32_t s = ((uint32_t)reg[21] | (uint32_t)reg[22] << 8 | (uint32_t)(reg[23] & 0x7F) << 16) << 1;
        for (uint32_t i = 0; i < n; i++) { put_word((uint16_t)md_read16(s)); s = (s & 0xFE0000) | ((s + 2) & 0x1FFFF); }
        reg[21] = (uint8_t)(s >> 1); reg[22] = (uint8_t)(s >> 9);
        debt += (code & 15) == 1 ? n * 2 : n;
        length_done(); code &= 0x1F;
        md_steal();
    } else if (reg[23] & 0x40) {
        uint32_t s = (uint32_t)reg[21] | (uint32_t)reg[22] << 8;
        for (uint32_t i = 0; i < n; i++) { vram_byte(addr, ((const uint8_t *)vram)[(s & 0xFFFF) ^ 1]); s++; addr = (uint16_t)(addr + reg[15]); }
        reg[21] = (uint8_t)s; reg[22] = (uint8_t)(s >> 8);
        length_done(); code &= 0x1F;
    } else fill_waits = 1;                          /* A fill begins with the next word written. */
}
static void fill(uint16_t v) {
    uint32_t n = (uint32_t)reg[19] | (uint32_t)reg[20] << 8;
    if (!n) n = 0x10000;
    fill_waits = 0;
    if ((code & 15) == 1) for (uint32_t i = 0; i < n; i++) { vram_byte(addr ^ 1u, (uint8_t)(v >> 8)); addr = (uint16_t)(addr + reg[15]); }
    else for (uint32_t i = 0; i < n; i++) put_word(v);
    length_done(); code &= 0x1F;
}

int mv_irq(void) { return vint && reg[1] & 0x20 ? 6 : hint && reg[0] & 0x10 ? 4 : 0; }
void mv_irq_taken(int level) { if (level == 6) vint = 0; else hint = 0; }
static void set_reg(int r, uint8_t v) {
    if (r > 23) return;
    if (reg[r] != v) {
        if (r == 7) keep_tones();
        if (r <= 18) { changed = 1; still = 0; }
    }
    reg[r] = v;
    if (r <= 1) md_irq_changed();
}
static void control(uint16_t v) {
    if (!first) {
        if ((v & 0xC000) == 0x8000) { set_reg(v >> 8 & 31, (uint8_t)v); code &= 0x3C; return; }
        first = 1;
        addr = (uint16_t)((addr & 0xC000) | (v & 0x3FFF)); code = (uint8_t)((code & 0x3C) | v >> 14);
        return;
    }
    first = 0;
    addr = (uint16_t)((addr & 0x3FFF) | v << 14); code = (uint8_t)((code & 3) | (v >> 2 & 0x3C));
    if (code & 0x20 && reg[1] & 0x10) dma();
}
static uint8_t hcount(void) {                       /* A line starts in the horizontal blank after the picture. */
    const int c = md_line_cycle();
    if (h40()) { const int i = (0xA5 + c * 210 / 488) % 210; return (uint8_t)(i <= 0xB6 ? i : i + 0xE4 - 0xB7); }
    const int i = (0x85 + c * 171 / 488) % 171;
    return (uint8_t)(i <= 0x93 ? i : i + 0xE9 - 0x94);
}
static uint8_t vcount(void) {
    int l = line_now;
    if (pal) { const int top = height == 240 ? 0x10A : 0x102; if (l > top) l -= 57; }
    else { const int top = height == 240 ? 0x1FF : 0xEA; if (l > top) l -= 6; }
    if ((reg[12] & 6) == 6) l = (l << 1 & 0xFE) | (l >> 7 & 1);
    return (uint8_t)l;
}
static uint16_t status(void) {
    const uint8_t h = hcount();
    const uint16_t s = (uint16_t)(0x3400 | ST_EMPTY | (vint ? ST_FRAME : 0) | flags | (odd ? ST_ODD : 0) | (blank() ? ST_VBLANK : 0) | (h >= (h40() ? 0xB2 : 0x92) || h < 5 ? ST_HBLANK : 0) | (debt ? ST_BUSY : 0) | (pal ? ST_PAL : 0));
    first = 0; flags = 0;
    return s;
}
uint32_t mv_read(uint32_t port) {
    switch (port & 0x1C) {
    case 0x00: {
        uint16_t v;
        first = 0;
        switch (code & 15) {
        case 0: v = vram[addr >> 1]; break;
        case 8: v = cram[addr >> 1 & 63]; break;
        case 4: v = vsram[addr >> 1 & 63]; break;
        default: v = 0; break;
        }
        addr = (uint16_t)(addr + reg[15]);
        return v; }
    case 0x04: return status();
    case 0x08: case 0x0C: if (reg[0] & 2) return latch; return (uint32_t)vcount() << 8 | hcount();
    default: return 0xFFFF;
    }
}
void mv_write(uint32_t port, uint32_t v) {
    switch (port & 0x1C) {
    case 0x00:
        first = 0;
        put_word((uint16_t)v);
        if (fill_waits) fill((uint16_t)v);
        return;
    case 0x04: control((uint16_t)v); return;
    default: return;
    }
}

static inline uint32_t four(uint32_t h) { return h >> 12 | (h & 0xF00) | (h & 0xF0) << 12 | (h & 15) << 24; }
static inline uint32_t four_back(uint32_t h) { return (h & 15) | (h & 0xF0) << 4 | (h & 0xF00) << 8 | (h & 0xF000) << 12; }
static inline uint32_t solid(uint32_t v) { return ((((v & 0x0F0F0F0Fu) + 0x7F7F7F7Fu) & 0x80808080u) >> 7) * 255; }
static inline void tile(uint32_t w, uint32_t y, int two, uint32_t *a, uint32_t *b) {
    const uint32_t rows = two ? 15 : 7, r = w & 0x1000 ? rows - y : y;
    const uint16_t *p = vram + (((two ? (w & 0x3FF) << 5 : (w & 0x7FF) << 4) + r * 2) & 0x7FFF);
    const uint32_t c = ((w >> 9 & 0x30) | (w >> 9 & PRIO)) * 0x01010101u;
    if (w & 0x800) { *a = four_back(p[1]) | c; *b = four_back(p[0]) | c; } else { *a = four(p[0]) | c; *b = four(p[1]) | c; }
}
static void plane(int l, int which, uint32_t *out) {
    static const uint8_t CELLS[4] = { 32, 64, 64, 128 };
    const int two = (reg[12] & 6) == 6;
    const uint32_t wide = CELLS[reg[16] & 3], tall = CELLS[reg[16] >> 4 & 3], names = which ? (uint32_t)(reg[4] & 7) << 12 : (uint32_t)(reg[2] & 0x38) << 9;
    const uint32_t hs_at = ((uint32_t)(reg[13] & 63) << 9) + (uint32_t)((reg[11] & 3) == 0 ? 0 : (reg[11] & 3) == 1 ? l & 7 : (reg[11] & 3) == 2 ? l & ~7 : l) * 2 + (uint32_t)which;
    const uint32_t hs = vram[hs_at & 0x7FFF] & 0x3FF, sh = (hs & 3) * 8;
    const int cells = width / 8, by_two = reg[11] & 4;
    uint32_t last = 0, cell[2], *o = out - 2 + (hs & 4 ? 1 : 0);       /* out has two spare words before the line and two after it. */
    int col = -(int)(hs >> 3) - 1;
    for (int c = -1; c < cells; c++, col++, o += 2) {
        const uint32_t vs = vsram[(by_two ? (c < 0 ? 0 : c & ~1) : 0) + which];
        uint32_t y = two ? (uint32_t)(l * 2 + odd) + vs : (uint32_t)l + vs;
        const uint32_t row = (two ? y >> 4 : y >> 3) & (tall - 1);
        y &= two ? 15 : 7;
        tile(vram[(names + row * wide + ((uint32_t)col & (wide - 1))) & 0x7FFF], y, two, &cell[0], &cell[1]);
        o[0] = sh ? cell[0] << sh | last >> (32 - sh) : cell[0]; o[1] = sh ? cell[1] << sh | cell[0] >> (32 - sh) : cell[1];
        last = cell[1];
    }
}
static void window(int l, uint32_t *out) {
    const int cells = width / 8, v = reg[18] & 31, h = (reg[17] & 31) * 2, two = (reg[12] & 6) == 6;
    int from = 0, to = 0;
    if (reg[18] & 0x80 ? l / 8 >= v : l / 8 < v) to = cells;
    else if (reg[17] & 0x80) { from = h; to = cells; } else to = h;
    if (to > cells) to = cells;
    const uint32_t names = ((uint32_t)(reg[3] & (h40() ? 0x3C : 0x3E)) << 9) + (uint32_t)(l >> 3) * (h40() ? 64 : 32), y = two ? (uint32_t)(l * 2 + odd) & 15 : (uint32_t)l & 7;
    for (int c = from; c < to; c++) tile(vram[(names + (uint32_t)c) & 0x7FFF], y, two, &out[c * 2], &out[c * 2 + 1]);
}
static void sprites(int l) {
    const int two = (reg[12] & 6) == 6, most = h40() ? 80 : 64, on_line = h40() ? 20 : 16, base = (reg[5] & (h40() ? 0x7E : 0x7F)) << 8;
    int pixels = width, n = 0, masked = 0, before = over_before;
    uint8_t *out = (uint8_t *)sprite_line;
    const int y0 = two ? l * 2 + odd + 256 : l + 128;
    over_before = 0;
    for (int i = 0, k = 0; k < most; k++) {
        const uint32_t w0 = sat_cache[i * 2], w1 = sat_cache[i * 2 + 1];
        const int hc = (int)(w1 >> 8 & 3) + 1, wc = (int)(w1 >> 10 & 3) + 1, y = y0 - (int)(w0 & (two ? 0x7FF : 0x3FF)), next = w1 & 127;
        if (y >= 0 && y < hc * (two ? 16 : 8)) {
            if (n == on_line) { flags |= ST_OVER; break; }
            n++;
            const uint16_t *s = vram + ((base + i * 4) & 0x7FFF);
            const uint32_t t = s[2];
            const int x = (int)(s[3] & 0x1FF) - 128;
            if (x == -128) { if (before) masked = 1; } else before = 1;
            const int cells = pixels < wc * 8 ? pixels / 8 : wc;
            pixels -= wc * 8;
            if (!masked) {
                const int row = t & 0x1000 ? hc * (two ? 16 : 8) - 1 - y : y;
                const uint8_t c = (uint8_t)((t >> 9 & 0x30) | (t >> 9 & PRIO));
                for (int q = 0; q < cells; q++) {
                    const int at = x + q * 8;
                    if (at <= -8 || at >= width) continue;
                    const uint32_t cn = (uint32_t)((t & 0x800 ? wc - 1 - q : q) * hc);
                    const uint16_t *p = vram + (((t & 0x7FF) * (two ? 32 : 16) + cn * (two ? 32 : 16) + (uint32_t)row * 2) & 0x7FFF);
                    uint32_t bits = (uint32_t)p[0] << 16 | p[1];
                    if (!bits) continue;
                    for (int j = 0; j < 8; j++) {
                        uint32_t v;
                        if (t & 0x800) { v = bits & 15; bits >>= 4; } else { v = bits >> 28; bits <<= 4; }
                        const int px = at + j;
                        if (!v || px < 0 || px >= width) continue;
                        if (out[px]) flags |= ST_HIT; else out[px] = (uint8_t)(v | c);
                    }
                }
            }
            if (pixels <= 0) { over_before = 1; break; }
        }
        if (!next || next >= most) break;
        i = next;
    }
}
static void draw_line(int l) {
    uint32_t *const row = (uint32_t *)(void *)(mv_pixels + l * MD_W), *const mask = mv_sprites[l];
    const uint32_t back = (reg[7] & 63) * 0x01010101u;
    const int words = width / 4;
    for (int i = 0; i < 10; i++) mask[i] = 0;
    if (!(reg[1] & 0x40)) { for (int i = 0; i < MD_W / 4; i++) row[i] = back; return; }
    plane(l, 1, plane_b + 2); plane(l, 0, plane_a + 2); window(l, plane_a + 2);
    for (int i = 0; i < words; i++) sprite_line[i] = 0;
    sprites(l);
    const int sh = reg[12] & 8;
    const uint32_t *a = plane_a + 2, *b = plane_b + 2;
    for (int i = 0; i < words; i++) {
        const uint32_t va = a[i], vb = b[i], sa = solid(va), sb = solid(vb), front_b = ((vb & ~va & 0x40404040u) >> 6) * 255 & sb;
        const uint32_t use_a = sa & ~front_b, use_b = sb & ~use_a;
        uint32_t v = (va & use_a) | (vb & use_b) | (back & ~(use_a | use_b));
        const uint32_t dark = sh ? (~(va | vb) & 0x40404040u) : 0;
        const uint32_t s = sprite_line[i];
        if (!s) { row[i] = (v & 0x3F3F3F3Fu) | dark; continue; }
        uint8_t *const o = (uint8_t *)&row[i];
        for (int k = 0; k < 4; k++) {
            const uint32_t p = s >> k * 8 & 255, u = v >> k * 8 & 255, d = dark >> k * 8 & 255;
            if (p && (p & PRIO || !(u & PRIO))) {
                if (sh && (p & 63) == 62) o[k] = (uint8_t)((u & 63) | (d ? 0 : LIGHTER));
                else if (sh && (p & 63) == 63) o[k] = (uint8_t)((u & 63) | SHADOW);
                else { o[k] = (uint8_t)((p & 63) | (p & PRIO || (p & 15) == 14 ? 0 : d)); mask[(i * 4 + k) >> 5] |= 1u << ((i * 4 + k) & 31); }
            } else o[k] = (uint8_t)((u & 63) | d);
        }
    }
    if (reg[0] & 0x20) { row[0] = row[1] = back; mask[0] &= ~255u; }
}

void mv_reset(int is_pal) {
    for (int i = 0; i < 0x8000; i++) vram[i] = 0;
    for (int i = 0; i < 64; i++) { cram[i] = vsram[i] = 0; lum[i] = 0; }
    for (int i = 0; i < 32; i++) reg[i] = 0;
    for (int i = 0; i < 160; i++) sat_cache[i] = 0;
    for (int i = 0; i < MD_W * MD_H; i++) mv_pixels[i] = 0;
    for (int i = 0; i < MD_H; i++) for (int k = 0; k < 10; k++) mv_sprites[i][k] = 0;
    pal = (uint8_t)is_pal; first = code = fill_waits = vint = hint = flags = 0; addr = latch = 0; debt = 0; line_ctr = 0; line_now = -1; height = 224; width = 320; odd = over_before = 0;
    reg[1] = 4; reg[12] = 0x81; reg[15] = 2;
    changed = 1; still = drawing = picture_new = 0; pal_from = 0;
    make_tones();
}
int mv_line(int l, int render) {
    if (l == 0) {
        height = reg[1] & 8 && pal ? 240 : 224; width = h40() ? 320 : 256;
        odd = reg[12] & 2 ? !odd : 0;
        if (reg[12] & 2) changed = 1;
        still = render && !changed;
        if (render) changed = 0;
        drawing = render != 0; picture_new = 0; pal_from = 0; over_before = 0;
        line_ctr = reg[10];
    }
    line_now = l;
    if (l < height) {
        if (render && !still) draw_line(l);
        else if (reg[1] & 0x40) { for (int i = 0; i < width / 4; i++) sprite_line[i] = 0; sprites(l); }
    }
    if (l == height) {
        if (render && !still) { make_tones(); keep_colors(pal_from, height - 1); picture_new = 1; }
    }
    if (l > 0 && l <= height) { if (--line_ctr < 0) { line_ctr = reg[10]; hint = 1; } } else if (l > height) line_ctr = reg[10];
    if (!debt) return 0;
    const uint32_t slots = blank() ? (h40() ? 205 : 167) : h40() ? 18 : 16;
    if (debt >= slots) { debt -= slots; return 489; }
    const int c = (int)(debt * 488 / slots);
    debt = 0;
    return c;
}
/* Called some cycles into the first line below the picture. */
void mv_frame_irq(void) { vint = 1; }
int mv_debt_now(int left) {
    const uint32_t per = blank() ? (h40() ? 205 : 167) : h40() ? 18 : 16, slots = per * (uint32_t)left / 488;
    if (debt > slots) { debt -= slots; return left; }
    const int c = (int)(debt * 488 / per);
    debt = 0;
    return c;
}
