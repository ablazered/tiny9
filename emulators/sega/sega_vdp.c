/* Sega VDP, mode 4. Sources: Charles MacDonald, "Sega Master System VDP documentation"; MAME's sega315_5124.cpp (BSD-3-Clause, Wilbert Pol, Enik Land). */
#include "sega.h"
#include "../common/rgb.h"

enum { ST_FRAME = 0x80, ST_OVER = 0x40, ST_HIT = 0x20 };
enum { FRONT = PX_FRONT, FRONT4 = FRONT * 0x01010101 };

uint8_t sg_pixels[SG_W * SG_H] __attribute__((aligned(4)));
uint32_t vdp_sprites[SG_H][8];
uint8_t vdp_tones[256];
uint16_t *vdp_colors;
uint8_t vdp_irq;
static uint8_t vram[0x4000] __attribute__((aligned(4))), cram[64], reg[16];
static uint8_t lum[32];                             /* Tone (0..127) of the 32 colors: 5/8 luminance and 3/8 the strongest of R, G, B. Red and blue shapes on black stay visible. */
enum { T_FRAME_FLAG = 0, T_LINE_IRQ = 1, T_XSCROLL = -2, T_HIT = 24 };     /* T_XSCROLL: latest time to write the X scroll of the next line. T_HIT: time of a collision at the left edge (3 pixels take 2 cycles). */
static uint8_t status, first, code, rbuf, cram_latch, hint, line_ctr, vscroll, machine, pal;
static uint16_t addr;
static uint8_t hs, line_due, frame_due, frame_next, over_seen;
static int32_t next_line, hit_at;                   /* next_line: cpu.t at the start of the next line. hit_at: time of the collision on this line (0: none). */
static int height;
uint32_t vdp_spread[256][2];                        /* the 8 bits of a plane as 8 bytes of 0 or 1, left pixel first */
#define spread vdp_spread
static uint32_t tiles[512][16];
static uint8_t tile_ok[512];
static void make_tile(uint32_t n) {
    const uint8_t *p = vram + n * 32;
    for (int y = 0; y < 16; y += 2, p += 4) for (int k = 0; k < 2; k++) tiles[n][y + k] = spread[p[0]][k] | spread[p[1]][k] << 1 | spread[p[2]][k] << 2 | spread[p[3]][k] << 3;
    tile_ok[n] = 1;
}
static uint32_t mirror(uint32_t v) { v = (v & 0x00FF00FFu) << 8 | (v >> 8 & 0x00FF00FFu); return v << 16 | v >> 16; }
/* Sprites of each line. Line l is at index l + ABOVE, because sprites also collide in the border above. */
enum { ABOVE = 16, LISTS = ABOVE + 256 + 32 };
static uint8_t list[LISTS][8], listed[LISTS], list_old;
static int line_now, pal_from;                      /* line_now: the last drawn line. pal_from: the first line that uses the current CRAM colors. */
static uint8_t changed, still, drawing, picture_new;         /* still: this picture repeats the last one. */

static void irq_update(void) { vdp_irq = (status & ST_FRAME && reg[1] & 0x20) || (hint && reg[0] & 0x10); }
static int mode4(void) { return reg[0] & 4; }
static int lines_of_mode(void) {
    if (!mode4() || !(reg[0] & 2)) return 192;
    return (reg[1] & 0x18) == 0x10 ? 224 : (reg[1] & 0x18) == 0x08 ? 240 : 192;
}
int vdp_height(void) { return height; }
void vdp_again(void) { changed = 1; still = drawing = 0; }
static void keep_colors(int a, int b) {
    static const uint32_t TMS[16] = { 0x000000, 0x000000, 0x21C842, 0x5EDC78, 0x5455ED, 0x7D76FC, 0xD4524D, 0x42EBF5, 0xFC5554, 0xFF7978, 0xD4C154, 0xE6CE80, 0x21B03B, 0xC95BBA, 0xCCCCCC, 0xFFFFFF };
    uint16_t c[64];
    const int back = reg[7] & 15;
    if (!vdp_colors) return;
    for (int i = 0; i < 32; i++) {
        if (machine == SG_GG) c[i] = rgb565((cram[i * 2] & 15u) * 17, (cram[i * 2] >> 4) * 17u, (cram[i * 2 + 1] & 15u) * 17);
        else c[i] = rgb565((cram[i] & 3u) * 85, (cram[i] >> 2 & 3u) * 85, (cram[i] >> 4 & 3u) * 85);
    }
    for (int i = 0; i < 16; i++) { const uint32_t t = TMS[i ? i : back]; c[PX_TMS + i] = machine == SG_GG ? c[16 | (i ? i : back)] : rgb565(t >> 16, t >> 8 & 255, t & 255); }
    for (int l = a; l <= b; l++) for (int x = 0; x < SG_W; x++) {
        const int p = sg_pixels[l * SG_W + x];
        if (p < PX_TONE && (p & 63) < PX_DARK) vdp_colors[l * SG_W + x] = c[p & 63];
    }
}
/* On a color change below drawn lines, the drawn lines get tones in place of color numbers. */
static void make_tones(void);
static void keep_tones(void) {
    changed = 1; still = 0;
    if (!drawing || line_now >= height || line_now < pal_from) return;
    make_tones(); keep_colors(pal_from, line_now);
    for (int l = pal_from; l <= line_now; l++) { uint8_t *p = sg_pixels + l * SG_W; for (int x = 0; x < SG_W; x++) p[x] = PX_TONE | vdp_tones[p[x]]; }
    pal_from = line_now + 1;
}
static void make_tones(void) {
    const int back = reg[7] & 15;
    for (int i = 0; i < 32; i++) vdp_tones[i] = vdp_tones[FRONT + i] = lum[i];
    for (int i = 0; i < 16; i++) vdp_tones[PX_TMS + i] = machine == SG_GG ? lum[16 | (i ? i : back)] : TMS_LUM[i ? i : back];
    vdp_tones[PX_DARK] = 0; vdp_tones[PX_LIGHT] = 127;
    for (int i = 0; i < 128; i++) vdp_tones[PX_TONE + i] = (uint8_t)i;
}
static void lum_set(int i) {
    uint32_t r, g, b;
    if (machine == SG_GG) { r = (cram[i * 2] & 15u) * 17; g = (cram[i * 2] >> 4) * 17u; b = (cram[i * 2 + 1] & 15u) * 17; }
    else { r = (cram[i] & 3u) * 85; g = (cram[i] >> 2 & 3u) * 85; b = (cram[i] >> 4 & 3u) * 85; }
    const uint32_t m = r > g ? (r > b ? r : b) : g > b ? g : b;
    lum[i] = (uint8_t)((((54 * r + 183 * g + 19 * b) >> 8) * 5 + m * 3) >> 4);
}
void vdp_reset(int kind, int is_pal) {
    static const uint8_t R[11] = { 0x36, 0x80, 0xFF, 0xFF, 0xFF, 0xFF, 0xFB, 0x00, 0x00, 0x00, 0xFF };     /* Register values after the BIOS. */
    machine = (uint8_t)kind; pal = (uint8_t)is_pal;
    for (unsigned i = 0; i < sizeof vram; i++) vram[i] = 0;
    for (int i = 0; i < 512; i++) tile_ok[i] = 0;
    for (int i = 0; i < 64; i++) cram[i] = 0;
    for (int i = 0; i < 16; i++) reg[i] = i < 11 && kind != SG_1000 ? R[i] : 0;
    for (int i = 0; i < 32; i++) lum_set(i);
    for (unsigned i = 0; i < sizeof sg_pixels; i++) sg_pixels[i] = 0;
    status = first = code = rbuf = cram_latch = hint = 0; line_ctr = 0xFF; vscroll = hs = line_due = frame_due = frame_next = over_seen = 0; next_line = hit_at = 0; addr = 0; height = 192;
    for (int i = 0; i < 256; i++) for (int x = 0; x < 8; x++) {
        uint8_t *a = (uint8_t *)spread[i];
        a[x] = (uint8_t)(i >> (7 - x) & 1);
    }
    changed = list_old = 1; still = drawing = picture_new = 0; line_now = SG_H; pal_from = 0;
    for (unsigned i = 0; i < sizeof vdp_sprites / 4; i++) vdp_sprites[0][i] = 0;
    make_tones();
    irq_update();
}

void vdp_ctrl(uint8_t v, int32_t t) {
    if (!first) { first = 1; addr = (uint16_t)((addr & 0x3F00) | v); return; }
    first = 0;
    code = v >> 6;
    addr = (uint16_t)((addr & 0xFF) | (v & 0x3F) << 8);
    if (code == 0) { rbuf = vram[addr]; addr = (addr + 1) & 0x3FFF; }
    else if (code == 2) {
        const int r = v & (machine == SG_1000 ? 7 : 15);
        if (reg[r] != (uint8_t)addr) {
            if (r == 7 && !mode4()) keep_tones();
            changed = 1; still = 0;
            if (r <= 1 || r == 5) list_old = 1;
        }
        reg[r] = (uint8_t)addr;
        if (machine == SG_1000) reg[0] &= 3;
        if (r < 2) irq_update();
        if (r == 8 && t <= next_line + T_XSCROLL) hs = reg[8];
    }
}
void vdp_data(uint8_t v) {
    first = 0;
    if (code == 3 && machine != SG_1000) {
        if (machine == SG_GG) {
            if (addr & 1) {
                const int a = addr & 0x3E;
                if (cram[a] != cram_latch || cram[a + 1] != v) { keep_tones(); cram[a] = cram_latch; cram[a + 1] = v; lum_set(a >> 1); }
            } else cram_latch = v;
        } else if (cram[addr & 31] != v) { keep_tones(); cram[addr & 31] = v; lum_set(addr & 31); }
    } else if (vram[addr] != v) {
        vram[addr] = v; tile_ok[addr >> 5] = 0; changed = 1; still = 0;
        if (addr - ((reg[5] & 0x7Eu) << 7) < 64) list_old = 1;
    }
    rbuf = v;
    addr = (addr + 1) & 0x3FFF;
}
uint8_t vdp_read(void) { first = 0; const uint8_t v = rbuf; rbuf = vram[addr]; addr = (addr + 1) & 0x3FFF; return v; }
static void make_lists(void) {
    const uint8_t *sat = vram + ((uint32_t)(reg[5] & 0x7E) << 7);
    const int h = (reg[1] & 2 ? 16 : 8) << (reg[1] & 1);
    list_old = 0;
    for (int i = 0; i < LISTS; i++) listed[i] = 0;
    for (int i = 0; i < 64 && !(sat[i] == 0xD0 && height == 192); i++) {
        const int y = (sat[i] + 1 > 240 ? sat[i] - 255 : sat[i] + 1) + ABOVE;
        for (int l = y; l < y + h; l++) if (listed[l] < 9) { if (listed[l] < 8) list[l][listed[l]] = (uint8_t)i; listed[l]++; }
    }
}
static int ninth(int l) { if (list_old) make_lists(); return listed[l + ABOVE] > 8; }
static void flags(int32_t t) {
    if (hit_at && t >= hit_at) { status |= ST_HIT; hit_at = 0; }
}
uint8_t vdp_status(int32_t t) {
    flags(t);
    if (frame_next && t >= next_line + T_FRAME_FLAG) { status |= ST_FRAME; frame_next = 0; }       /* The status can be read by an instruction that crosses the end of the line. */
    if (mode4() && t >= next_line && next_line < height * SG_LINE_T && !over_seen && ninth(next_line / SG_LINE_T)) { status |= ST_OVER; over_seen = 1; }
    const uint8_t v = (uint8_t)(status | (machine == SG_1000 || !mode4() ? 0 : 0x1F));
    first = 0; hint = 0; status &= 0x1F;
    irq_update();
    return v;
}
uint8_t vdp_vcount(int l) {
    if (pal) return (uint8_t)(height == 192 ? (l <= 0xF2 ? l : l - 57) : height == 224 ? (l <= 0x102 ? l : l - 57) : (l <= 0x10A ? l : l - 57));
    return (uint8_t)(height == 192 ? (l <= 0xDA ? l : l - 6) : height == 224 ? (l <= 0xEA ? l : l - 6) : l);
}

static void background(int l, uint32_t *out, int c0, int c1) {
    const int scroll = l < 16 && reg[0] & 0x40 ? 0 : hs, tall = height != 192, sh = (scroll & 3) * 8;
    const uint32_t names = tall ? (uint32_t)(reg[2] & 0x0C) << 10 | 0x700 : (uint32_t)(reg[2] & 0x0E) << 10;
    const int col = 32 - (scroll >> 3), fixed = reg[0] & 0x80 ? 24 : 32;
    uint32_t fine[2], last = (0x10u | (reg[7] & 15)) * 0x01010101u;
    const uint16_t *name[2];
    for (int k = 0; k < 2; k++) {
        int y = l + (k ? 0 : vscroll);
        if (tall) y &= 255; else while (y >= 224) y -= 224;
        name[k] = (const uint16_t *)(const void *)(vram + ((names + (uint32_t)(y >> 3) * 64) & 0x3FFF));
        fine[k] = (uint32_t)(y & 7) * 2;
    }
    uint32_t *const stop = out + 64;
    out += c0 * 2;
    if (scroll & 4) *out++ = last;
    uint32_t seen = 0xFFFFFFFFu, a0 = 0, b0 = 0;
    for (int c = c0; c < c1; c++) {
        const int k = c >= fixed;
        const uint32_t w = name[k][(col + c) & 31], id = w | (uint32_t)k << 16;
        if (id != seen) {
            const uint32_t t = w & 511;
            seen = id;
            if (!tile_ok[t]) make_tile(t);
            const uint32_t *p = tiles[t] + (w & 0x400 ? 14 - fine[k] : fine[k]);
            a0 = p[0]; b0 = p[1];
            if (w & 0x1A00) {
                if (w & 0x200) { const uint32_t q = mirror(a0); a0 = mirror(b0); b0 = q; }
                if (w & 0x1000) { a0 |= ((a0 + 0x0F0F0F0Fu) & 0x10101010u) << 2; b0 |= ((b0 + 0x0F0F0F0Fu) & 0x10101010u) << 2; }
                if (w & 0x800) { a0 |= 0x10101010u; b0 |= 0x10101010u; }
            }
        }
        if (sh) { out[0] = a0 << sh | last >> (32 - sh); if (out + 1 < stop) out[1] = b0 << sh | a0 >> (32 - sh); last = b0; }
        else { out[0] = a0; if (out + 1 < stop) out[1] = b0; }
        out += 2;
    }
}
/* Draws the sprites of a line into row and marks the visible pixels in mask. row = 0: only set the flags. */
static void sprites(int l, uint8_t *row, uint32_t *mask) {
    const uint8_t *sat = vram + ((uint32_t)(reg[5] & 0x7E) << 7);
    const uint32_t base = reg[6] & 4 ? 0x2000 : 0;
    const int zoom = reg[1] & 1, tall = reg[1] >> 1 & 1, left = reg[0] & 8 ? 8 : 0, n = listed[l + ABOVE] > 8 ? 8 : listed[l + ABOVE];
    uint32_t taken[8] = { 0 };
    int hit = 256;
    if (!row && (n < 2 || status & ST_HIT)) return;
    for (int k = 0; k < n; k++) {
        const int i = list[l + ABOVE][k], dy = (l - (sat[i] + 1 > 240 ? sat[i] - 255 : sat[i] + 1)) >> zoom;
        const uint32_t tile = tall ? sat[0x81 + i * 2] & 0xFEu : sat[0x81 + i * 2];
        const uint8_t *p = vram + ((base + tile * 32 + (uint32_t)dy * 4) & 0x3FFF);
        if (!(p[0] | p[1] | p[2] | p[3])) continue;
        uint32_t c = spread[p[0]][0] | spread[p[1]][0] << 1 | spread[p[2]][0] << 2 | spread[p[3]][0] << 3;
        const uint32_t c1 = spread[p[0]][1] | spread[p[1]][1] << 1 | spread[p[2]][1] << 2 | spread[p[3]][1] << 3;
        const int x0 = sat[0x80 + i * 2] - left;
        for (int x = 0; x < 8 << zoom; x++) {
            const int at = x0 + x;
            const uint32_t v = c & 255;
            if (!zoom || x & 1) c >>= 8;
            if (x == (4 << zoom) - 1) c = c1;
            if (!v || at < 0 || at > 255) continue;
            const uint32_t bit = 1u << (at & 31);
            if (taken[at >> 5] & bit) { if (at < hit) hit = at; continue; }
            taken[at >> 5] |= bit;
            if (row && !(row[at] & FRONT)) { row[at] = (uint8_t)(v | 0x10); mask[at >> 5] |= bit; }
        }
    }
    if (hit < 256 && !(status & ST_HIT)) hit_at = next_line - SG_LINE_T + T_HIT + hit * 2 / 3;
}
static void line4(int l, int render) {
    const int gg = machine == SG_GG;
    uint8_t *row = sg_pixels + l * SG_W;
    uint32_t *mask = vdp_sprites[l];
    if (list_old) make_lists();
    if (listed[l + ABOVE] > 8 && !over_seen) status |= ST_OVER;
    if (!render || (gg && (l < 24 || l >= 168))) { sprites(l, 0, 0); return; }
    for (int i = 0; i < 8; i++) mask[i] = 0;
    background(l, (uint32_t *)(void *)row, gg ? 5 : 0, gg ? 27 : 32);
    sprites(l, row, mask);
    if (reg[0] & 0x20 && !gg) { for (int x = 0; x < 8; x++) row[x] = (uint8_t)(0x10 | (reg[7] & 15)); mask[0] &= ~255u; }
}

static void picture(int l, int render) {
    if (still) render = 0;
    if (!(reg[1] & 0x40)) {
        if (mode4() && !over_seen && ninth(l)) status |= ST_OVER;
        if (!render) return;
        const uint32_t v = (mode4() ? 0x10u | (reg[7] & 15) : PX_TMS) * 0x01010101u;
        uint32_t *row = (uint32_t *)(void *)(sg_pixels + l * SG_W);
        for (int x = 0; x < SG_W / 4; x++) row[x] = v;
        for (int i = 0; i < 8; i++) vdp_sprites[l][i] = 0;
    } else if (mode4()) line4(l, render);
    else tms_line(reg, vram, l, render ? sg_pixels + l * SG_W : 0, vdp_sprites[l], &status);
}
int vdp_line(int l, int total, int render) {
    next_line = (l + 1) * SG_LINE_T;
    flags(0x7FFFFFFF);
    if (l == 0) {
        const int h = lines_of_mode();
        if (h != height) { height = h; list_old = changed = 1; }
        if (vscroll != reg[9]) { vscroll = reg[9]; changed = 1; }
        still = render && !changed;
        if (render) changed = 0;
        drawing = render != 0;
        picture_new = 0; pal_from = 0;
    }
    line_due = frame_due = 0;
    if (l <= height) {
        if (line_ctr == 0) { line_ctr = reg[10]; line_due = machine != SG_1000; } else line_ctr--;
    } else line_ctr = reg[10];
    frame_due = l == height + 1 && frame_next;
    frame_next = l == height;
    line_now = l;
    if (l >= height) {
        if (l == height && render && !still) { make_tones(); keep_colors(pal_from, height - 1); picture_new = 1; }
        const int at = l < height + 24 ? l : l - total;                    /* Sprites also collide in the border: 24 lines below the picture and 13 above it. */
        if (mode4() && reg[1] & 0x40 && height == 192 && at >= -13) { if (list_old) make_lists(); sprites(at, 0, 0); }
    } else picture(l, render);
    over_seen = 0;
    hs = reg[8];
    return line_due ? T_LINE_IRQ : frame_due ? T_FRAME_FLAG : -1;
}
void vdp_due(void) {
    if (line_due) hint = 1;
    if (frame_due) status |= ST_FRAME;
    irq_update();
}
int vdp_new_picture(void) { return picture_new; }
