/* The Sega machine's picture on the console's screen, as gray levels for blit_pal. */
#include "plat.h"
#include "sega.h"
#include "sega_screen.h"
#include "../common/rgb.h"

enum { OUT_W = 384, OUT_H = 288, LIGHT = 55, NEAR = 32 };
static uint8_t gray_pal[1024];
static uint8_t was[128];
static uint32_t scaled[OUT_W * OUT_H / 4];
static int half, w, h, dw, dh;           /* half: the scale in halves (2, 3, 4) */

static void size(void) {
    const int gg = sg_machine() == SG_GG, sw = p_width(), sh = p_height();
    w = gg ? 160 : SG_W; h = gg ? 144 : vdp_height();
    half = 2;
    for (int k = 4; k > 2; k--) if (w * k / 2 <= sw && h * k / 2 <= sh && w * k / 2 <= OUT_W && h * k / 2 <= OUT_H) { half = k; break; }
    dw = w * half / 2; dh = h * half / 2;
    if (dh > sh) dh = sh;
    p_cls(1);
}
static void set_gray(int i, uint32_t t) { gray_pal[i * 4] = gray_pal[i * 4 + 1] = gray_pal[i * 4 + 2] = (uint8_t)(t * 2 + (t >> 6)); gray_pal[i * 4 + 3] = 0; }
void ss_open(void) {
    for (int i = 0; i < 128; i++) { set_gray(PX_TONE + i, (uint32_t)i); was[i] = 0; set_gray(i, 0); }
    size();
}
static uint8_t *source(int y) { return sg_pixels + (sg_machine() == SG_GG ? (y + 24) * SG_W + 48 : y * SG_W); }
static void contours(void) {
    const int lines = vdp_height();
    for (int y = 1; y < lines - 1; y++) {
        const uint32_t *m = vdp_sprites[y], *up = m - 8, *dn = m + 8;
        uint8_t *row = sg_pixels + y * SG_W;
        uint32_t left = 0;
        for (int i = 0; i < 8; i++) {
            const uint32_t c = m[i], next = i < 7 ? m[i + 1] : 0;
            uint32_t e = (c << 1 | left >> 31 | c >> 1 | next << 31 | up[i] | dn[i]) & ~c;
            left = c;
            for (; e; e &= e - 1) {
                const int x = i * 32 + __builtin_ctz(e), v = vdp_tones[row[x]], b = x & 31;
                int sum = 0, n = 0;
                if (up[i] >> b & 1) { sum += vdp_tones[row[x - SG_W]]; n++; }
                if (dn[i] >> b & 1) { sum += vdp_tones[row[x + SG_W]]; n++; }
                if (x > 0 && m[(x - 1) >> 5] >> ((x - 1) & 31) & 1) { sum += vdp_tones[row[x - 1]]; n++; }
                if (x < 255 && m[(x + 1) >> 5] >> ((x + 1) & 31) & 1) { sum += vdp_tones[row[x + 1]]; n++; }
                if (n == 2) sum >>= 1; else if (n > 2) sum /= n;
                if (sum - v < NEAR && v - sum < NEAR) row[x] = sum >= LIGHT ? PX_DARK : PX_LIGHT;
            }
        }
    }
}
static uint32_t mean4(uint32_t a, uint32_t b) { return (a & b) + (((a ^ b) & 0xFEFEFEFEu) >> 1); }
static uint8_t toned[256];               /* Maps a color number to the pixel PX_TONE + tone, so the mean of two such pixels is also a valid pixel. */
static void row15(uint32_t *o, const uint8_t *s) {
    for (int x = 0; x < w; x += 8, s += 8, o += 3) {
        const uint32_t a = toned[s[0]], b = toned[s[1]], c = toned[s[2]], d = toned[s[3]], e = toned[s[4]], f = toned[s[5]], g = toned[s[6]], i = toned[s[7]];
        o[0] = a | (a + b) >> 1 << 8 | b << 16 | c << 24;
        o[1] = (c + d) >> 1 | d << 8 | e << 16 | (e + f) >> 1 << 24;
        o[2] = f | g << 8 | (g + i) >> 1 << 16 | i << 24;
    }
}
static void scale(void) {
    const int n = dw / 4;
    for (int i = 0; i < 256; i++) toned[i] = PX_TONE | vdp_tones[i];
    if (half == 4) for (int y = 0; y < h; y++) {
        const uint8_t *s = source(y);
        uint32_t *o = scaled + y * 2 * n;
        for (int x = 0; x < w; x += 2) o[x / 2] = o[n + x / 2] = s[x] * 0x0101u | (uint32_t)s[x + 1] * 0x01010000u;
    }
    else if (half == 3) for (int y = 0; y < h; y += 2) {
        uint32_t *o = scaled + y / 2 * 3 * n;
        row15(o, source(y)); row15(o + 2 * n, source(y + 1));
        for (int x = 0; x < n; x++) o[n + x] = mean4(o[x], o[2 * n + x]);
    }
    else for (int y = 0; y < dh; y++) {
        const int y0 = y * h / dh, y1 = (y + 1) * h / dh - 1;
        const uint8_t *a = source(y0), *b = source(y1);
        uint32_t *o = scaled + y * n;
        if (y0 == y1) for (int x = 0; x < n; x++) o[x] = ((const uint32_t *)(const void *)a)[x];
        else for (int x = 0; x < w; x++) ((uint8_t *)o)[x] = (uint8_t)((toned[a[x]] + toned[b[x]]) >> 1);
    }
}
static int colors(void) {
    static uint16_t *mem;
    const int on = p_realcolors();
    if (on == (vdp_colors != 0)) return on;
    if (on && !mem && !(mem = p_more_memory(SG_W * SG_H * 2))) return 0;
    vdp_colors = on ? mem : 0;
    vdp_again();
    return 0;
}
static void draw_colors(void) {
    static uint16_t line[OUT_W];
    const int x0 = (p_width() - dw) / 2, y0 = (p_height() - dh) / 2;
    for (int y = 0; y < dh; y++) {
        const int gg = sg_machine() == SG_GG, k = y * 2 / half, odd = half == 3 && y % 3 == 1, ya = dh < h ? y * h / dh : half == 3 ? y / 3 * 2 + (y % 3 == 2) : k, yb = dh < h ? (y + 1) * h / dh - 1 : ya + odd;
        const uint16_t *a = vdp_colors + (gg ? (ya + 24) * SG_W + 48 : ya * SG_W), *b = vdp_colors + (gg ? (yb + 24) * SG_W + 48 : yb * SG_W);
        for (int x = 0; x < dw; x++) {
            const int m = half == 3 && x % 3 == 1, xa = half == 3 ? x / 3 * 2 + (x % 3 == 2) : x * 2 / half;
            line[x] = rgb_mean(rgb_mean(a[xa], a[xa + m]), rgb_mean(b[xa], b[xa + m]));
        }
        p_colors(line, dw, 1, x0, y0 + y);
    }
}
static int direct(void) { return half == 2 && dh == h; }
void ss_picture(void) {
    if (h != vdp_height() && sg_machine() != SG_GG) size();
    for (int i = 0; i < 128; i++) if (was[i] != vdp_tones[i]) { was[i] = vdp_tones[i]; set_gray(i, was[i]); }
    contours();
    if (!direct()) scale();
}
void ss_draw(int threshold_default) {
    p_blit_pal8(direct() ? source(0) : (const uint8_t *)scaled, dw, dh, direct() ? SG_W : dw, (p_width() - dw) / 2, (p_height() - dh) / 2, gray_pal, threshold_default);
    if (colors()) draw_colors();
}
