#include "tc.h"
#include "tc_state.h"
#include "font_data_6x10.h"
#include "font_data_6x12.h"
#include "font_data_8x16.h"
#include "gfx_cost.h"

typedef struct { uint8_t w, h; int count; const uint16_t *cp; const uint8_t *rows; } font_t;
static const font_t FONTS[TC_FONTS] = {
    {6, 10, TC_F6X10_COUNT, tc_f6x10_cp, &tc_f6x10_rows[0][0]},
    {6, 12, TC_F6X12_COUNT, tc_f6x12_cp, &tc_f6x12_rows[0][0]},
    {8, 16, TC_F8X16_COUNT, tc_f8x16_cp, &tc_f8x16_rows[0][0]},
};

#include "text_cjk.inc"

static font_t custom;
static const uint8_t *(*custom_glyph)(uint32_t cp);
static const uint8_t BLANK[TC_FONT_SHEET_MAX_H];

void tc_font_custom(const uint8_t *(*glyph)(uint32_t cp), int w, int h) {
    custom_glyph = glyph;
    custom.w = (uint8_t)(glyph ? w : 0);
    custom.h = (uint8_t)(glyph ? h : 0);
    if (!glyph && tc.font == TC_FONT_SHEET) tc.font = 0;
}

static const font_t *cur_font(void) { return tc.font == TC_FONT_SHEET ? &custom : &FONTS[tc.font]; }

static int is_cont(uint8_t b) { return (b & 0xC0) == 0x80; }

int tc_utf8_cut(const char *s, int n) {
    while (n > 0 && ((uint8_t)s[n] & 0xC0) == 0x80) n--;
    return n;
}

uint32_t tc_utf8_next(const char **pp) {
    const uint8_t *p = (const uint8_t *)*pp;
    uint8_t b = *p;
    if (b == 0) return 0;
    if (b < 0x80) { *pp += 1; return b; }
    int n;
    uint32_t cp, min;
    if (b >= 0xC0 && b < 0xE0) { n = 2; cp = b & 0x1F; min = 0x80; }
    else if (b >= 0xE0 && b < 0xF0) { n = 3; cp = b & 0x0F; min = 0x800; }
    else if (b >= 0xF0 && b < 0xF8) { n = 4; cp = b & 0x07; min = 0x10000; }
    else { *pp += 1; return '?'; }
    for (int i = 1; i < n; i++) {
        if (!is_cont(p[i])) { *pp += 1; return '?'; }
        cp = (cp << 6) | (p[i] & 0x3F);
    }
    *pp += n;
    if (cp < min || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) return '?';
    return cp;
}

int tc_font(int id) {
    tc_scale();              /* The first call initializes the screen, which resets the font. */
    if ((id >= 0 && id < TC_FONTS) || (id == TC_FONT_SHEET && custom_glyph)) tc.font = id;
    return tc.font;
}
int tc_font_w(void) { return tc.text_step > 0 ? tc.text_step : cur_font()->w; }
int tc_text_step(int px) {
    tc_scale();
    tc.text_step = px < 0 ? 0 : px > 32 ? 32 : px;
    return tc.text_step;
}
int tc_text_icons(int on) { tc_scale(); const int was = tc.icons; if (on >= 0) tc.icons = on != 0; return was; }
int tc_font_h(void) { return cur_font()->h; }

const uint8_t *tc_glyph(uint32_t cp) {
    if (tc.font == TC_FONT_SHEET) { const uint8_t *g = custom_glyph(cp); return g ? g : BLANK; }
    const font_t *f = &FONTS[tc.font];
    for (int pass = 0; pass < 2; pass++) {
        int lo = 0, hi = f->count - 1;
        while (lo <= hi) {
            int mid = (lo + hi) / 2;
            if (f->cp[mid] == cp) return f->rows + mid * f->h;
            if (f->cp[mid] < cp) lo = mid + 1; else hi = mid - 1;
        }
        cp = '?';
    }
    return 0;
}

int tc_font_has(uint32_t cp) {
    if (cp == ' ' || cp == '?') return 1;
    const int wide = wide_cp(cp);
    const uint16_t *cps = wide ? tc_cjk10_cp : tc_f6x10_cp;
    int lo = 0, hi = (wide ? TC_CJK10_COUNT : TC_F6X10_COUNT) - 1;
    while (lo <= hi && cp <= 0xFFFF) {
        const int mid = (lo + hi) / 2;
        if (cps[mid] == cp) return 1;
        if (cps[mid] < cp) lo = mid + 1; else hi = mid - 1;
    }
    return 0;
}

enum { MAX_TEXT_SCALE = 8 };

static const uint8_t popcount4[16] = {0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4};   /* The ESP32-S3 has no popcount instruction. */

static void draw_rows(const font_t *f, const uint8_t *g, int x, int y, int kx, int ky) {
    unsigned wmask = 0xFF00u >> f->w & 0xFF;
    tc_chip_acc.pixels += (uint32_t)(f->w * f->h) * TC_COST_GLYPH_CELL_64THS / 64;
    const int gx = x - tc.cam_x, gy = y - tc.cam_y;
    if (kx == 1 && ky == 1 && tc.plain && gx >= tc.clip_x0 && gx + f->w <= tc.clip_x1 && gy >= tc.clip_y0 && gy + f->h <= tc.clip_y1) {
        const size_t stride = (size_t)tc.stride;
        uint8_t *p = tc.fbp + (size_t)gy * stride + (size_t)(gx >> 3);
        const unsigned sh = (unsigned)gx & 7;
        uint32_t ink = 0;
        for (int r = 0; r < f->h; r++, p += stride) {
            unsigned bits = g[r] & wmask, v = bits << 8 >> sh;
            if (!bits) continue;
            ink += (uint32_t)((popcount4[bits >> 4] + popcount4[bits & 15]));
            if (tc.color) { p[0] |= (uint8_t)(v >> 8); if (v & 0xFF) p[1] |= (uint8_t)v; }
            else { p[0] &= (uint8_t)~(v >> 8); if (v & 0xFF) p[1] &= (uint8_t)~v; }
        }
        tc_chip_acc.pixels += ink;
        return;
    }
    for (int r = 0; r < f->h; r++) {
        unsigned bits = g[r] & wmask;
        if (kx == 1 && ky == 1) {
            tc_chip_acc.pixels += (uint32_t)__builtin_popcount(bits) + (bits && !tc.plain ? TC_COST_PUT_BITS : 0);
            tc_put_bits(x - tc.cam_x, y + r - tc.cam_y, bits, tc.color);
            continue;
        }
        for (int c = 0; c < f->w; c++) {
            if (!(bits & (0x80u >> c))) continue;
            int c1 = c + 1;
            while (c1 < f->w && (bits & (0x80u >> c1))) c1++;
            for (int dy = 0; dy < ky; dy++) tc_put_run(x + c * kx, x + c1 * kx, y + r * ky + dy, tc.color);
            c = c1 - 1;
        }
    }
}

static void draw_glyph(const font_t *f, uint32_t cp, int x, int y, int kx, int ky) { draw_rows(f, tc_glyph(cp), x, y, kx, ky); }

static void draw_wide(const font_t *f, uint32_t cp, int x, int y, int kx, int ky) {
    uint16_t cell[16];
    uint8_t half[2][16];
    cjk_cell(f, cp, cell);
    for (int r = 0; r < f->h; r++) { half[0][r] = (uint8_t)(cell[r] >> 8); half[1][r] = (uint8_t)((uint16_t)(cell[r] << f->w) >> 8); }
    draw_rows(f, half[0], x, y, kx, ky);
    draw_rows(f, half[1], x + (tc.text_step > 0 ? tc.text_step : f->w) * kx, y, kx, ky);
}

static int walk(const char *s, int x, int y, int kx, int ky, int draw) {
    const font_t *f = cur_font();
    int cx = x, widest = 0;
    uint32_t cp;
    while ((cp = tc_utf8_next(&s)) != 0) {
        if (cp == '\n') {
            if (cx - x > widest) widest = cx - x;
            cx = x;
            y += f->h * ky;
            continue;
        }
        const int cells = tc_cells(cp);
        if (draw && tc.icons && tc_icon_cell(cp, cx, y, kx == 1 && ky == 1)) { if (kx > 1 || ky > 1) draw_glyph(f, cp, cx + f->w * kx / 2, y, kx, ky); }
        else if (draw) { if (cells == 2) draw_wide(f, cp, cx, y, kx, ky); else draw_glyph(f, cp, cx, y, kx, ky); }
        cx += (tc.text_step > 0 ? tc.text_step : f->w) * kx * cells;
    }
    return cx - x > widest ? cx - x : widest;
}

int tc_text_fit(const char *s, int maxw, char *out, int cap) {
    const int adv = tc_font_w();
    int w = 0, keep = 0;
    const char *p = s;
    uint32_t cp;
    while ((cp = tc_utf8_next(&p)) != 0) {
        w += adv * tc_cells(cp);
        if (w + adv <= maxw) keep = (int)(p - s);
    }
    const int cut = w > maxw;
    int n = cut ? keep : (int)(p - s);
    if (n > cap - (cut ? 4 : 1)) {
        n = cap - (cut ? 4 : 1);
        while (n > 0 && ((uint8_t)s[n] & 0xC0) == 0x80) n--;
    }
    for (int i = 0; i < n; i++) out[i] = s[i];
    if (cut) { out[n++] = (char)0xE2; out[n++] = (char)0x80; out[n++] = (char)0xA6; }
    out[n] = 0;
    return cut;
}

static int clamp_scale(int k) { return k < 1 ? 1 : k > MAX_TEXT_SCALE ? MAX_TEXT_SCALE : k; }

int tc_text(const char *s, int x, int y) { tc_scale(); return walk(s, x, y, 1, 1, 1); }
int tc_text_scaled(const char *s, int x, int y, int sx, int sy) { return walk(s, x, y, clamp_scale(sx), clamp_scale(sy), 1); }
int tc_text_width(const char *s) { return walk(s, 0, 0, 1, 1, 0); }

/* align 0: each line starts at x. 1: each line is centered on x. 2: each line ends at x. Returns the right edge of the widest line. */
int tc_text_align(const char *s, int x, int y, int align) {
    int right = x;
    tc_scale();
    for (;;) {
        char line[256];
        int n = 0;
        while (s[n] && s[n] != '\n') n++;
        const int m = n < (int)sizeof line - 1 ? n : tc_utf8_cut(s, (int)sizeof line - 1);
        for (int i = 0; i < m; i++) line[i] = s[i];
        line[m] = 0;
        const int w = tc_text_width(line), at = align == 1 ? x - w / 2 : align == 2 ? x - w : x;
        walk(line, at, y, 1, 1, 1);
        if (at + w > right) right = at + w;
        if (!s[n]) return right;
        s += n + 1;
        y += tc_font_h();
    }
}

int tc_text_outline(const char *s, int x, int y, int sx, int sy) {
    int was = 0;
    sx = clamp_scale(sx); sy = clamp_scale(sy);
    tc_scale();
    tc_swap_ink(&was);
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
            if (dx || dy) walk(s, x + dx * sx, y + dy * sy, sx, sy, 1);
    tc_swap_back(was);
    return walk(s, x, y, sx, sy, 1);
}
