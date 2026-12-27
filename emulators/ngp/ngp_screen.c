#include "ngp_prog.h"
#include "plat.h"
#include "../common/rgb.h"

enum { OUT_W = NG_W * 3 / 2, LIGHT = 55, NEAR = 32, THIN = 14 };      /* LIGHT, NEAR and THIN are luminances in the range 0..127. */
static uint8_t gray_pal[1024], out[OUT_W * NG_H * 3 / 2] __attribute__((aligned(8)));
static int half, dw, dh, first;                   /* half: the scale in halves (2 or 3) */

void scr_open(void) {
    for (int i = 0; i < 256; i++) { gray_pal[i * 4] = gray_pal[i * 4 + 1] = gray_pal[i * 4 + 2] = (uint8_t)((i & 127) * 2 + (i >> 6 & 1)); gray_pal[i * 4 + 3] = 0; }
    half = p_width() >= NG_W * 3 / 2 && p_height() >= NG_H * 3 / 2 ? 3 : 2;
    dw = NG_W * half / 2; dh = NG_H * half / 2;
    first = 1;
    p_cls(1);
}
static int told(int v, int sum, int n) {            /* Returns v, or black or white if v is too close to the mean of the n neighbor pixels to be visible. */
    const int m = sum / n;
    return m - v < NEAR && v - m < NEAR ? (m >= LIGHT ? 0 : 127) : v;
}
/* Thin lines turn white between darker pixels and black between lighter ones, so gray dots do not break the lines. Sprites get an outer contour. */
static uint8_t pixel(const uint8_t *p) {
    const int v = *p & 127, l = p[-1] & 127, r = p[1] & 127, u = p[-NG_W] & 127, d = p[NG_W] & 127;
    if ((l + THIN <= v && r + THIN <= v) || (u + THIN <= v && d + THIN <= v)) return 127;
    if ((l >= v + THIN && r >= v + THIN && v < LIGHT) || (u >= v + THIN && d >= v + THIN && v < LIGHT)) return 0;
    if (!(*p & 0x80)) {
        const int sl = p[-1] >> 7, sr = p[1] >> 7, su = p[-NG_W] >> 7, sd = p[NG_W] >> 7, n = sl + sr + su + sd;
        if (n) return (uint8_t)told(v, (sl ? l : 0) + (sr ? r : 0) + (su ? u : 0) + (sd ? d : 0), n);
    }
    return (uint8_t)v;
}
static void slow(int y, int i, uint8_t *o) {
    const uint8_t *p = ng_pixels + y * NG_W;
    for (int x = i * 4; x < i * 4 + 4; x++) o[x] = x && x < NG_W - 1 ? pixel(p + x) : p[x] & 127;
}
static void two_lines(int y, const uint32_t *which) {       /* which: a bit mask of the 4 x 2 blocks to draw, 20 bits per word */
    static uint32_t two[2];
    const uint32_t *b = (const uint32_t *)(const void *)(ng_pixels + y * NG_W), *a = b - NG_W / 4, *c = b + NG_W / 4, *d = c + NG_W / 4;
    uint8_t *const o0 = out + y * half / 2 * dw, *const ta = (uint8_t *)&two[0], *const tb = (uint8_t *)&two[1];
    for (int part = 0; part < 2; part++) for (uint32_t f = which[part]; f; f &= f - 1) {
        const int i = part * 20 + __builtin_ctz(f);
        uint16_t *o = (uint16_t *)(void *)(o0 + i * half * 2), *o1 = (uint16_t *)(void *)((uint8_t *)o + dw), *o2 = (uint16_t *)(void *)((uint8_t *)o1 + dw);
        const uint32_t w = b[i];
        if (!((w ^ a[i]) | (w ^ c[i]) | (w ^ d[i]) | (w ^ (w >> 8 | w << 24))) && (!i || !(((w ^ b[i - 1]) | (w ^ c[i - 1])) >> 24)) && (i == NG_W / 4 - 1 || !(((w ^ b[i + 1]) | (w ^ c[i + 1])) & 0xFF))) {
            const uint32_t v = w & 0x7F7F7F7Fu;
            if (half == 3) { const uint16_t h = (uint16_t)v; o[0] = o[1] = o[2] = o1[0] = o1[1] = o1[2] = o2[0] = o2[1] = o2[2] = h; }
            else *(uint32_t *)(void *)o = *(uint32_t *)(void *)o1 = v;
            continue;
        }
        slow(y, i, ta - i * 4); slow(y + 1, i, tb - i * 4);
        if (half == 3) {
            const uint8_t *s = ta, *t = tb;
            uint8_t *p = (uint8_t *)o, *q = (uint8_t *)o1, *r = (uint8_t *)o2;
            for (int k = 0; k < 2; k++, s += 2, t += 2, p += 3, q += 3, r += 3) {
                const unsigned l = (unsigned)(s[0] + t[0]) >> 1, m = (unsigned)(s[1] + t[1]) >> 1;
                p[0] = s[0]; p[1] = (uint8_t)((s[0] + s[1]) >> 1); p[2] = s[1];
                q[0] = (uint8_t)l; q[1] = (uint8_t)((l + m) >> 1); q[2] = (uint8_t)m;
                r[0] = t[0]; r[1] = (uint8_t)((t[0] + t[1]) >> 1); r[2] = t[1];
            }
        } else { *(uint32_t *)(void *)o = two[0]; *(uint32_t *)(void *)o1 = two[1]; }
    }
}
int scr_picture(void) {
    enum { ALL = (1 << 20) - 1 };
    static uint32_t c[NG_H / 2 + 2][2];
    uint32_t any = 0;
    for (int k = 0; k < NG_H / 2; k++) {
        uint32_t *a = ng_changed[k * 2], *b = ng_changed[k * 2 + 1];
        uint32_t l = a[0] | b[0], r = a[1] | b[1];
        if (first) l = r = ALL;
        a[0] = a[1] = b[0] = b[1] = 0;
        any |= l | r;
        c[k + 1][0] = (l | l << 1 | l >> 1 | r << 19) & ALL; c[k + 1][1] = (r | r << 1 | r >> 1 | l >> 19) & ALL;
    }
    first = 0;
    if (!any) { const int r = ng_recolored; ng_recolored = 0; return r; }
    for (int k = 1; k <= NG_H / 2; k++) {
        const uint32_t w[2] = { c[k - 1][0] | c[k][0] | c[k + 1][0], c[k - 1][1] | c[k][1] | c[k + 1][1] };
        if (w[0] | w[1]) two_lines(k * 2 - 2, w);
    }
    return 1;
}
static int colors(void) {
    static uint16_t *mem;
    const int on = p_realcolors();
    if (on == (ng_colors != 0)) return on;
    if (on && !mem && !(mem = p_more_memory(NG_W * NG_H * 2))) return 0;
    ng_colors = on ? mem : 0;
    return 0;
}
static void draw_colors(void) {
    static uint16_t line[OUT_W];
    const int x0 = (p_width() - dw) / 2, y0 = (p_height() - dh) / 2;
    if (half == 2) { p_colors(ng_colors, NG_W, NG_H, x0, y0); return; }
    for (int y = 0; y < dh; y++) {
        const uint16_t *a = ng_colors + (y / 3 * 2 + (y % 3 == 2)) * NG_W, *b = a + (y % 3 == 1 ? NG_W : 0);
        for (int x = 0; x < dw; x++) { const int xa = x / 3 * 2 + (x % 3 == 2), xb = xa + (x % 3 == 1); line[x] = rgb_mean(rgb_mean(a[xa], a[xb]), rgb_mean(b[xa], b[xb])); }
        p_colors(line, dw, 1, x0, y0 + y);
    }
}
void scr_draw(int threshold_default) {
    p_blit_pal8(out, dw, dh, dw, (p_width() - dw) / 2, (p_height() - dh) / 2, gray_pal, threshold_default);
    if (colors()) draw_colors();
}
