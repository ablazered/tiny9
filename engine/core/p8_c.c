/* Drawing shared by WASM and Lua. Colors are 0..15 (7 ink, 0 paper). A color argument becomes the pen, except in psetc. */
#include <string.h>
#include "p8.h"
#include "run.h"
#include "tc.h"
#include "blit.h"
#include "pic.h"
#include "cols.h"
#include "arena.h"
#include "tc_state.h"
#include "gray.h"
#include "tones.h"

void p8_c_pset(int x, int y, int c) { p8_set_pen(c); p8_c_psetc(x, y, c); }
void p8_c_psetc(int x, int y, int c) { p8_tc_color(c); tc_pset(x, y, tc.color); }
int p8_c_pget(int x, int y) { const int v = tc_pget(x, y); return tc_on_gray() ? P8_SHADE + 2 * v + (v > 63) : v ? 7 : 0; }
void p8_c_hline(int x0, int x1, int y) { p8_solid(); tc_hline(x0, x1, y); }
void p8_c_line(int x0, int y0, int x1, int y1, int w) { p8_solid(); tc_line_wide(x0, y0, x1, y1, w); }
void p8_c_rect_wh(int x, int y, int w, int h) { p8_solid(); tc_rect(x, y, w, h); }
void p8_c_rectfill_wh(int x, int y, int w, int h) { p8_dither(); tc_rectfill(x, y, w, h); }
void p8_c_circ(int x, int y, int r) { p8_solid(); tc_circ(x, y, r); }
void p8_c_circfill(int x, int y, int r) { p8_dither(); tc_circfill(x, y, r); }

static void box(int x0, int y0, int x1, int y1, int *x, int *y, int *w, int *h) {
    *x = x0 < x1 ? x0 : x1; *y = y0 < y1 ? y0 : y1;
    *w = (x0 < x1 ? x1 - x0 : x0 - x1) + 1; *h = (y0 < y1 ? y1 - y0 : y0 - y1) + 1;
}

void p8_c_rect(int x0, int y0, int x1, int y1) { int x, y, w, h; box(x0, y0, x1, y1, &x, &y, &w, &h); p8_c_rect_wh(x, y, w, h); }
void p8_c_rectfill(int x0, int y0, int x1, int y1) { int x, y, w, h; box(x0, y0, x1, y1, &x, &y, &w, &h); p8_c_rectfill_wh(x, y, w, h); }

int p8_c_print(const char *s, int x, int y, int align) { p8_solid(); return align ? tc_text_align(s, x, y, align) : x + tc_text(s, x, y); }
int p8_c_text_scaled(const char *s, int x, int y, int sx, int sy) { p8_solid(); return tc_text_scaled(s, x, y, sx, sy); }
void p8_c_blit(const uint8_t *bits, int w, int h, int x, int y, int flags) { p8_solid(); tc_api_blit(bits, w, h, x, y, flags); }
int p8_c_realcolors(void) { return tc_tones_ask(); }
int p8_c_blit_pal(const uint8_t *pix, int pix_len, int w, int h, int stride, int x, int y, const uint8_t *pal, int pal_len, int flags) { p8_solid(); return tc_blit_pal(pix, pix_len, w, h, stride, x, y, pal, pal_len, flags); }

/* The view is int32 x, y, w, h, stride, scale. Without a view, the whole screen is used. */
static int seven(int v) { return v < 0 ? 0 : v > 255 ? 127 : v >> 1; }
int p8_c_gray(uint8_t *g, int len, const uint8_t *view, int vl, int mode, int lo, int hi) {
    tc_gray_show();
    int32_t v[6] = { 0, 0, tc_width(), tc_height(), (tc_width() + 3) & ~3, 1 };
    if (vl >= (int)sizeof v) memcpy(v, view, sizeof v); else if (vl) return -1;
    if (v[4] < 1 || v[3] < 1 || v[2] < 1 || (int64_t)v[4] * (v[3] - 1) + v[2] > len) return -1;
    return tc_gray_begin(g, v[4], v[0], v[1], v[2], v[3], v[5], mode, seven(lo), seven(hi));
}
int p8_c_shade(int v) { return P8_SHADE + (v < 0 ? 0 : v > 255 ? 255 : v); }
void p8_c_mark(int on) { if (tc.gp) tc.mark = on ? 128 : 0; }
void p8_c_glow(int x, int y, int rx, int ry, int amount) { tc_glow(x, y, rx, ry, amount < -255 ? -255 : amount > 255 ? 255 : amount); }
void p8_c_light(int ambient, const uint8_t *lamps, int len) { int32_t p[4 * TC_LIGHTS]; const int n = len / 16 > TC_LIGHTS ? TC_LIGHTS : len / 16; memcpy(p, lamps, (size_t)n * 16); tc_light(ambient, p, n); }
int p8_c_reflect(int row, int wet, const uint8_t *map, int ml, const uint8_t *args, int al) {
    float v[5] = { 0 }; memcpy(v, args, (size_t)(al > (int)sizeof v ? (int)sizeof v : al) & ~(size_t)3);
    return ml && ml < 4096 ? -1 : tc_reflect(row, wet < 0 ? 0 : wet > 3 ? 3 : wet, ml ? map : NULL, v);
}
int p8_c_smear(uint8_t *tmp, int len, const uint8_t *args, int al) { float v[3]; if (al < (int)sizeof v) return -1; memcpy(v, args, sizeof v); return v[2] >= 0 && v[2] <= 1 ? tc_smear(tmp, len, v[0], v[1], v[2]) : -1; }

static uint32_t bit_of(int i) { return i >= 0 && i < TC_BTN_COUNT ? p8_btn_bit[i] : 0; }
int p8_c_btn(int i) { return tc_btn(bit_of(i)); }
int p8_c_btnr(int i) { return tc_btnr(bit_of(i)); }
int p8_c_btnp(int i, int delay, int rate) { return delay <= 0 ? tc_btnp(bit_of(i)) : tc_btnrep(bit_of(i), delay, rate); }

void p8_c_tri(int x0, int y0, int x1, int y1, int x2, int y2) { p8_solid(); tc_tri(x0, y0, x1, y1, x2, y2); }
void p8_c_trifill(int x0, int y0, int x1, int y1, int x2, int y2) { p8_dither(); tc_trifill(x0, y0, x1, y1, x2, y2); }

static int points(const uint8_t *b, int len, int32_t out[2 * TC_POLY_MAX]) {      /* The WASM buffer may be unaligned, so its little-endian int32 pairs are copied byte by byte. */
    int n = len / 8 > TC_POLY_MAX ? TC_POLY_MAX : len / 8;
    for (int i = 0; i < 2 * n; i++) out[i] = (int32_t)((uint32_t)b[4 * i] | (uint32_t)b[4 * i + 1] << 8 | (uint32_t)b[4 * i + 2] << 16 | (uint32_t)b[4 * i + 3] << 24);
    return n;
}
void p8_c_poly(const uint8_t *pts, int len, int closed) { int32_t p[2 * TC_POLY_MAX]; int n = points(pts, len, p); p8_solid(); tc_poly(p, n, closed); }
void p8_c_polyfill(const uint8_t *pts, int len) { int32_t p[2 * TC_POLY_MAX]; int n = points(pts, len, p); p8_dither(); tc_polyfill(p, n); }

static int scale(int v) { return v > 1 << 20 ? 1 << 20 : v < -(1 << 20) ? -(1 << 20) : v; }      /* Scale is in 1/256 units. A scale above the limit overflows the bounding box in tc_rspr, and nothing is drawn. */
void p8_c_rspr(const uint8_t *bits, int w, int h, int x, int y, int angle, int scale_x, int scale_y, int flags) {
    tc_image im = {bits, NULL, (w + 7) / 8, 0, 0, w, h};
    tc_color(1);
    tc_rspr(&im, x, y, angle, scale(scale_x), scale(scale_y), flags & TC_OPAQUE ? TC_BLIT_SKIP_CLEAR : TC_BLIT_SKIP_CLEAR | TC_BLIT_SKIP_PAPER, 1);
}

static int text_box(const uint8_t *s, int len, int x, int y, int w, int align, int draw) {
    _Static_assert(TC_TEXTBUF_BYTES == 4096, "arena.h sizes the text buffer's lease by TC_TEXTBUF_BYTES");
#ifdef TC_ARENA_HOST
    if (!tc_ondemand(TC_LEASE_TEXTBUF)) return -1;
    char *const buf = (char *)tc_arena_leased(TC_LEASE_TEXTBUF);
    enum { BUF = TC_TEXTBUF_BYTES };
#else
    static char buf[4096];
    enum { BUF = 4096 };
#endif
    len = len < BUF - 1 ? len : BUF - 1;
    memcpy(buf, s, (size_t)len);
    buf[len] = 0;
    if (draw) p8_solid();
    return tc_textbox(buf, len, x, y, w, align, draw);
}
int p8_c_textbox(const uint8_t *s, int len, int x, int y, int w, int align) { return text_box(s, len, x, y, w, align, 1); }
int p8_c_textbox_size(const uint8_t *s, int len, int w) { const int n = text_box(s, len, 0, 0, w, 0, 0); return n < 0 ? -1 : n * tc_font_h(); }
int p8_c_text_outline(const char *s, int x, int y, int sx, int sy) { p8_solid(); return x + tc_text_outline(s, x, y, sx, sy); }
int p8_c_button_icon(int b, int x, int y) { p8_solid(); return x + tc_button_icon(b, x, y); }

/* The buffers in WASM memory have the same byte layout as a Lua array(). */
int p8_c_terrain(const uint8_t *h, int hl, const uint8_t *p, int pl, int n, const uint8_t *pats, int patl, const uint8_t *cam, int caml, const uint8_t *det, int detl, int m) {
    tc_terrain_in in = {{h, (size_t)hl}, {p, (size_t)pl}, {pats, (size_t)patl}, {det, (size_t)detl}, n, m};
    tc_bytes raw = {cam, (size_t)caml};
    tc_cam c;
    const char *why;
    return tc_cam_parse(&raw, &c, &why) || tc_terrain(&in, &c, &why) ? -1 : 0;
}
int p8_c_planet(const uint8_t *h, int hl, const uint8_t *s, int sl, const uint8_t *pats, int patl, const uint8_t *cam, int caml) {
    tc_planet_in in = {{h, (size_t)hl}, {s, (size_t)sl}, {pats, (size_t)patl}};
    tc_bytes raw = {cam, (size_t)caml};
    tc_cam c;
    const char *why;
    return tc_cam_parse(&raw, &c, &why) || tc_planet(&in, &c, &why) ? -1 : 0;
}
int p8_c_terrain_dist(int x) { float d = tc_col_depth(x); return d < 0.0f ? -1 : d > 2.0e9f ? 2000000000 : (int)(d + 0.5f); }
