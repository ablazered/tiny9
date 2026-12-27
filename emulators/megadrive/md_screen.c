/* Gray game picture. A picture too high for the screen is shrunk evenly by averaging line pairs. */
#include "../sega/plat.h"
#include "md.h"
#include "md_prog.h"
#include "../common/rgb.h"

enum { LIGHT = 55, NEAR = 32 };     /* tones of 0..127 */
static uint8_t gray_pal[1024];
static uint8_t was[256];
static uint8_t scaled[MD_W * MD_H];
static int w, h, dh;

static void size(void) {
    w = mv_width(); h = mv_height();
    dh = h > p_height() ? p_height() : h;
    p_cls(1);
}
static void set_gray(int i, uint32_t t) { gray_pal[i * 4] = gray_pal[i * 4 + 1] = gray_pal[i * 4 + 2] = (uint8_t)(t * 2 + (t >> 6)); gray_pal[i * 4 + 3] = 0; }
void ms_open(void) {
    for (int i = 0; i < 256; i++) { was[i] = 0; set_gray(i, 0); }
    size();
}
static void contours(void) {
    const int lines = mv_height();
    for (int y = 1; y < lines - 1; y++) {
        const uint32_t *m = mv_sprites[y], *up = m - 10, *dn = m + 10;
        uint8_t *row = mv_pixels + y * MD_W;
        uint32_t left = 0;
        for (int i = 0; i < 10; i++) {
            const uint32_t c = m[i], next = i < 9 ? m[i + 1] : 0;
            uint32_t e = (c << 1 | left >> 31 | c >> 1 | next << 31 | up[i] | dn[i]) & ~c;
            left = c;
            for (; e; e &= e - 1) {
                const int x = i * 32 + __builtin_ctz(e), v = mv_tones[row[x]], b = x & 31;
                int sum = 0, n = 0;
                if (up[i] >> b & 1) { sum += mv_tones[row[x - MD_W]]; n++; }
                if (dn[i] >> b & 1) { sum += mv_tones[row[x + MD_W]]; n++; }
                if (x > 0 && m[(x - 1) >> 5] >> ((x - 1) & 31) & 1) { sum += mv_tones[row[x - 1]]; n++; }
                if (x < MD_W - 1 && m[(x + 1) >> 5] >> ((x + 1) & 31) & 1) { sum += mv_tones[row[x + 1]]; n++; }
                if (n == 2) sum >>= 1; else if (n > 2) sum /= n;
                if (sum - v < NEAR && v - sum < NEAR) row[x] = sum >= LIGHT ? MP_TONE : MP_TONE + 63;
            }
        }
    }
}
void ms_picture(void) {
    if (h != mv_height() || w != mv_width()) size();
    for (int i = 0; i < 256; i++) if (was[i] != mv_tones[i]) { was[i] = mv_tones[i]; set_gray(i, was[i]); }
    contours();
    if (dh < h) for (int y = 0; y < dh; y++) {
        const int y0 = y * h / dh, y1 = (y + 1) * h / dh - 1;
        const uint8_t *a = mv_pixels + y0 * MD_W, *b = mv_pixels + y1 * MD_W;
        uint8_t *o = scaled + y * MD_W;
        if (y0 == y1) for (int x = 0; x < w; x++) o[x] = a[x];
        else for (int x = 0; x < w; x++) o[x] = (uint8_t)(MP_TONE | (mv_tones[a[x]] + mv_tones[b[x]]) >> 2);
    }
}
static int colors(void) {
    static uint16_t *mem;
    const int on = p_realcolors();
    if (on == (mv_colors != 0)) return on;
    if (on && !mem && !(mem = p_more_memory(MD_W * MD_H * 2))) return 0;
    mv_colors = on ? mem : 0;
    mv_again();
    return 0;
}
static void draw_colors(void) {
    static uint16_t line[MD_W];
    const int x0 = (p_width() - w) / 2, y0 = (p_height() - dh) / 2;
    for (int y = 0; y < dh; y++) {
        const uint16_t *a = mv_colors + y * h / dh * MD_W, *b = mv_colors + ((y + 1) * h / dh - 1) * MD_W;
        if (a != b) for (int x = 0; x < w; x++) line[x] = rgb_mean(a[x], b[x]);
        p_colors(a != b ? line : a, w, 1, x0, y0 + y);
    }
}
void ms_draw(int threshold_default) {
    p_blit_pal8(dh < h ? scaled : mv_pixels, w, dh, MD_W, (p_width() - w) / 2, (p_height() - dh) / 2, gray_pal, threshold_default);
    if (colors()) draw_colors();
}
