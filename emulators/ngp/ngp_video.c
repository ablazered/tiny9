/* The K2GE video chip. Source: SNK, "K2GE technical reference". Layer order and corner cases as in NgpCraft Emulator (Tixul, MIT). */
#include "ngp.h"
#include "../common/rgb.h"

uint8_t vid[PAGE], ng_picture[(NG_H + 2) * NG_W] __attribute__((aligned(8)));
uint32_t ng_changed[NG_H][2];
static uint8_t luma[256];                           /* luminance of the colors at 0x8200: 64 for sprites, 64 for each plane, 64 for black and white mode, background and outside */
static uint8_t old[3][2][4];
static uint8_t stale[54];
static uint8_t known[2][32], tiles_changed;
static uint32_t filled[2][256];
static uint32_t version = 1;                        /* Counts the writes that can change any line. Writes to the sprite list are not counted. */
static struct { uint32_t version, a, b, c; } drawn[NG_H];
static uint8_t old_changed;
static uint8_t moved = 1, sx[64], sy[64];
static uint8_t on_line[256][3][65], bands[256];     /* Sprites of each line and priority, the count first. bands[y] is 0 when the lists of line y are empty. */
static int listed_v = -1;
static struct { uint8_t po_h, po_v, front, x1, y1, x2, y2, control, back; } now;
static uint8_t buf[8 + NG_W + 8] __attribute__((aligned(8)));

void vid_reset(void) {
    static const uint8_t LEVELS[24] = { 0, 0, 4, 7, 4, 7, 7, 0, 7, 7, 7, 7, 7, 7, 7, 7, 7, 0, 0, 0, 0, 7, 7, 7 };
    for (int i = 0; i < PAGE; i++) vid[i] = 0;
    for (int i = 0; i < 256; i++) luma[i] = 0;
    vid[0] = 0xC0; vid[4] = vid[5] = 0xFF; vid[6] = 0xC6; vid[0x118] = 0x80;
    vid_wr(0x83E0, 0xFF); vid_wr(0x83E1, 0x0F); vid_wr(0x83F0, 0xFF); vid_wr(0x83F1, 0x0F);
    vid[0x400] = 0xFF; vid[0x402] = 0x80; vid[0x7F4] = 0x80; vid[0x7E0] = 1; vid[0x7FE] = 0x1F;
    for (int i = 0; i < 24; i++) vid[0x100 + i] = LEVELS[i];
    version++; moved = tiles_changed = old_changed = 1;
    for (int i = 0; i < 54; i++) stale[i] = 1;
}
uint8_t vid_rd(uint32_t a) { a -= 0x8000; return a >= 0xC00 && a < 0xC40 && !(vid[0x7E2] & 0x80) ? vid[a] & 15 : vid[a]; }
void vid_wr(uint32_t a, uint8_t v) {
    a -= 0x8000;
    if (vid[a] == v) return;
    vid[a] = v;
    if ((a >= 0x100 && a < 0x800) || a >= 0x900) version++;
    if (a >= 0x2000) { tiles_changed = 1; return; }
    if (a >= 0x1000) { known[a >> 11 & 1][a >> 6 & 31] = 0; return; }
    if (a >= 0x800 && a < 0x900) moved = 1;
    else if (a >= 0x200 && a < 0x400) { const unsigned lo = vid[a & ~1u], b = vid[a | 1] & 15; luma[(a - 0x200) >> 1] = (uint8_t)(((lo & 15) * 5 + (lo >> 4) * 10 + b * 2) >> 1); if (a < 0x380) stale[(a - 0x200) >> 3] = 1; }
    if ((a >= 0x100 && a < 0x118) || (a >= 0x380 && a < 0x3E0)) old_changed = 1;
}
void vid_latch(void) {
    now.control = vid[0x12]; now.po_h = vid[0x20]; now.po_v = vid[0x21]; now.front = vid[0x30] >> 7;
    now.x1 = vid[0x32]; now.y1 = vid[0x33]; now.x2 = vid[0x34]; now.y2 = vid[0x35]; now.back = vid[0x118] & 7;
}
static unsigned row_of(unsigned attr_tile, unsigned y) {        /* 8 pixels of 2 bits each, the left pixel in the highest bits */
    if (attr_tile & 0x4000) y = 7 - y;
    const uint8_t *p = vid + 0x2000 + (attr_tile & 0x1FF) * 16 + y * 2;
    return p[0] | (unsigned)p[1] << 8;
}
/* pairs[p][n]: pixel values n >> 2 (left) and n & 3 (right). p: 0..15 sprites, 16..47 planes, 48..53 black and white mode (2 each). */
static uint16_t pairs[54][16];
static const uint16_t MASK[16] = { 0, 0xFF00, 0xFF00, 0xFF00, 0xFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFF, 0xFFFF, 0xFFFF, 0xFFFF };
static const uint16_t *palette(unsigned p) {
    if (stale[p]) {
        stale[p] = 0;
        const uint8_t *c = p < 48 ? luma + p * 4 : old[(p - 48) >> 1][p & 1];
        for (int n = 1; n < 16; n++) pairs[p][n] = (uint16_t)((n >> 2 ? c[n >> 2] : 0) | (n & 3 ? c[n & 3] : 0) << 8);
    }
    return pairs[p];
}
static inline void two(uint8_t *o, unsigned n, const uint16_t *pal, unsigned mark) {
    uint16_t *d = (uint16_t *)(void *)o;
    const unsigned m = MASK[n], v = pal[n] | (mark & m);
    __builtin_memcpy(d, &(uint16_t){ (uint16_t)(m == 0xFFFF ? v : ((unsigned)o[0] | (unsigned)o[1] << 8) & ~m) | v }, 2);
}
static inline void put(uint8_t *o, unsigned bits, unsigned flip, const uint16_t *pal, unsigned mark) {
    if (flip) { bits = (bits & 0x3333) << 2 | (bits >> 2 & 0x3333); bits = (bits & 0x0F0F) << 4 | (bits >> 4 & 0x0F0F); bits = (bits & 0xFF) << 8 | bits >> 8; }
    if (((bits | bits >> 1) & 0x5555) == 0x5555) {
        const uint32_t w[2] = { (pal[bits >> 12] | (uint32_t)pal[bits >> 8 & 15] << 16) | mark * 0x10001u, (pal[bits >> 4 & 15] | (uint32_t)pal[bits & 15] << 16) | mark * 0x10001u };
        __builtin_memcpy(o, w, 8);
        return;
    }
    unsigned n;
    if ((n = bits >> 12)) two(o, n, pal, mark);
    if ((n = bits >> 8 & 15)) two(o + 2, n, pal, mark);
    if ((n = bits >> 4 & 15)) two(o + 4, n, pal, mark);
    if ((n = bits & 15)) two(o + 6, n, pal, mark);
}
static uint32_t find_filled(int n, unsigned y) {
    const uint16_t *map = (const uint16_t *)(const void *)(vid + 0x1000 + n * 0x800) + (y >> 3) * 32;
    uint32_t f = 0;
    for (unsigned c = 0; c < 32; c++) if (row_of(map[c], y & 7)) f |= 1u << c;
    known[n][y >> 3] |= (uint8_t)(1u << (y & 7));
    return filled[n][y] = f;
}
static void plane(int n, unsigned x, unsigned y, int bw) {
    const uint32_t all = known[n - 1][y >> 3] >> (y & 7) & 1 ? filled[n - 1][y] : find_filled(n - 1, y);
    const unsigned first = x >> 3;
    uint32_t f = first ? all >> first | all << (32 - first) : all;
    if (!(f &= 0x1FFFFF)) return;
    const uint16_t *map = (const uint16_t *)(const void *)(vid + (n == 1 ? 0x1000 : 0x1800)) + (y >> 3) * 32;
    uint8_t *const o = buf + 8 - (x & 7);
    for (; f; f &= f - 1) {
        const unsigned i = (unsigned)__builtin_ctz(f), e = map[(first + i) & 31];
        put(o + i * 8, row_of(e, y & 7), e & 0x8000, palette(bw ? 48u + (unsigned)n * 2 + (e >> 13 & 1) : (unsigned)n * 16 + (e >> 9 & 15)), 0);
    }
}
static void sprites(const uint8_t *list, int n, int y, int bw) {
    while (n--) {
        const unsigned i = list[n];
        const uint8_t *s = vid + 0x800 + i * 4;
        const unsigned x = (sx[i] + now.po_h + 8u) & 0xFF, e = s[0] | (unsigned)s[1] << 8;
        if (x > 8 + NG_W) continue;
        const unsigned bits = row_of(e, ((unsigned)y - sy[i] - now.po_v) & 7);
        if (bits) put(buf + x, bits, e & 0x8000, palette(bw ? 48u + (e >> 13 & 1) : vid[0xC00 + i] & 15u), 0x8080);
    }
}
void vid_line(int y) {
    const int bw = vid[0x7E2] >> 7;
    if (tiles_changed) { tiles_changed = 0; for (int i = 0; i < 32; i++) known[0][i] = known[1][i] = 0; }
    if (bw && old_changed) { old_changed = 0; for (int i = 48; i < 54; i++) stale[i] = 1; for (int p = 0; p < 3; p++) for (int i = 0; i < 8; i++) old[p][i >> 2][i & 3] = luma[0xC0 + p * 16 + (i >> 2) * 8 + (vid[0x100 + p * 8 + i] & 7)]; }
    if (moved || listed_v != now.po_v) {
        for (int i = 0; i < 256; i++) if (bands[i]) { bands[i] = 0; if (i < NG_H) drawn[i].version = 0; on_line[i][0][0] = on_line[i][1][0] = on_line[i][2][0] = 0; }
        moved = 0; listed_v = now.po_v;
        for (unsigned i = 0, h = 0, v = 0; i < 64; i++) {
            const uint8_t *s = vid + 0x800 + i * 4;
            sx[i] = (uint8_t)(h = (s[1] & 4 ? h : 0) + s[2]); sy[i] = (uint8_t)(v = (s[1] & 2 ? v : 0) + s[3]);
            const int p = (s[1] >> 3 & 3) - 1;
            if (p >= 0) for (unsigned k = 0; k < 8; k++) { const unsigned l = (sy[i] + now.po_v + k) & 0xFF; uint8_t *o = on_line[l][p]; bands[l] = 1; if (l < NG_H) drawn[l].version = 0; o[++o[0]] = (uint8_t)i; }
        }
    }
    const uint32_t a = now.po_h | (uint32_t)now.front << 8 | (uint32_t)now.control << 16 | (uint32_t)now.back << 24, b = now.x1 | (uint32_t)now.y1 << 8 | (uint32_t)now.x2 << 16 | (uint32_t)now.y2 << 24;
    const uint32_t c0 = vid[2] | (uint32_t)vid[3] << 8 | (uint32_t)vid[4] << 16 | (uint32_t)vid[5] << 24;
    if (drawn[y].version == version && drawn[y].a == a && drawn[y].b == b && drawn[y].c == c0) return;
    drawn[y].version = version; drawn[y].a = a; drawn[y].b = b; drawn[y].c = c0;
    const uint32_t back = luma[0xF0 + now.back] * 0x01010101u;
    for (uint32_t *b = (uint32_t *)(void *)buf, *e = b + (NG_W + 16) / 4; b < e; b += 4) b[0] = b[1] = b[2] = b[3] = back;
    const uint8_t y1 = (uint8_t)(y + now.y1), y2 = (uint8_t)(y + now.y2);
    const uint8_t (*const list)[65] = on_line[y];
    sprites(list[0] + 1, list[0][0], y, bw);
    if (now.front) plane(1, now.x1, y1, bw); else plane(2, now.x2, y2, bw);
    sprites(list[1] + 1, list[1][0], y, bw);
    if (now.front) plane(2, now.x2, y2, bw); else plane(1, now.x1, y1, bw);
    sprites(list[2] + 1, list[2][0], y, bw);
    const uint8_t outside = luma[0xF8 + (now.control & 7)];
    int l = vid[2], r = l + vid[4];
    if (y < vid[3] || y >= vid[3] + vid[5]) l = r = 0;
    if (l > NG_W) l = NG_W;
    if (r > NG_W) r = NG_W;
    for (int i = 0; i < l; i++) buf[8 + i] = outside;
    for (int i = r > l ? r : l; i < NG_W; i++) buf[8 + i] = outside;
    if (now.control & 0x80) for (int i = 0; i < NG_W; i++) buf[8 + i] ^= 127;
    uint32_t *d = (uint32_t *)(void *)(ng_pixels + y * NG_W);
    const uint32_t *s = (const uint32_t *)(const void *)(buf + 8);
    uint32_t *const c = ng_changed[y];
    for (int half = 0; half < 2; half++) for (uint32_t bit = 1; bit < 1u << 20; bit <<= 1, d++, s++) { const uint32_t v = *s; if (*d != v) { *d = v; c[half] |= bit; } }
}

/* Color numbers: 0..127 planes, 128..191 sprites (a sprite adds 128), 192 and up the rest (black and white mode, background, outside). */
uint16_t *ng_colors;
uint8_t ng_recolored;
void vid_line_colors(int y) {
    static uint8_t luma_was[256];
    uint8_t *const line = ng_pixels + y * NG_W;
    uint8_t line_was[NG_W];
    const uint32_t c0 = ng_changed[y][0], c1 = ng_changed[y][1];
    uint16_t *const o = ng_colors + y * NG_W;
    for (int i = 0; i < NG_W; i++) line_was[i] = line[i];
    for (int i = 0; i < 256; i++) { luma_was[i] = luma[i]; luma[i] = (uint8_t)(i >= 64 && i < 192 ? i - 64 : i); }
    for (int i = 0; i < 54; i++) stale[i] = 1;
    old_changed = 1; drawn[y].version = 0;
    vid_line(y);
    for (int x = 0; x < NG_W; x++) {
        const unsigned v = now.control & 0x80 ? line[x] ^ 127u : line[x], i = v < 128 ? v + 64 : v < 192 ? v - 128 : v;
        const uint8_t *const p = vid + 0x200 + i * 2;
        uint16_t c = rgb565((p[0] & 15u) * 17, (p[0] >> 4) * 17u, (p[1] & 15u) * 17);
        if (now.control & 0x80) c = (uint16_t)~c;
        if (o[x] != c) { o[x] = c; ng_recolored = 1; }
        line[x] = line_was[x];
    }
    for (int i = 0; i < 256; i++) luma[i] = luma_was[i];
    for (int i = 0; i < 54; i++) stale[i] = 1;
    old_changed = 1; drawn[y].version = 0;
    ng_changed[y][0] = c0; ng_changed[y][1] = c1;
}
