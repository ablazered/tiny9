#include <math.h>
#include <stdint.h>
#include <string.h>
#include "blit.h"
#include "gfx_cost.h"
#include "sheet.h"
#include "tc.h"
#include "tc_state.h"

static int transparent[3];
static TC_STATE float tline_unit = 1.0f;  /* tline coordinates per tile unit: 1 = tiles (the default), 8 = pixels (tline(16)) */

static int slot_of(int cls) { return cls == SHEET_CLEAR ? 0 : cls == SHEET_PAPER ? 1 : 2; }
void tc_sheet_palt_reset(void) { transparent[0] = 1; transparent[1] = transparent[2] = 0; tline_unit = 1.0f; }
void tc_sheet_palt(int cls, int t) { transparent[slot_of(cls)] = t != 0; }
int tc_sheet_is_clear(int cls) { return transparent[slot_of(cls)]; }

static int skip_flags(void) {
    return (transparent[0] ? TC_BLIT_SKIP_CLEAR : 0) | (transparent[1] ? TC_BLIT_SKIP_PAPER : 0) | (transparent[2] ? TC_BLIT_SKIP_INK : 0);
}

static int imax(int a, int b) { return a > b ? a : b; }
static int imin(int a, int b) { return a < b ? a : b; }

static void region(const tc_sheet *s, int sx, int sy, int w, int h, int x, int y, int fx, int fy) {
    int a = imax(sx, 0), b = imin(sx + w, s->w), c = imax(sy, 0), d = imin(sy + h, s->h);
    if (a >= b || c >= d) return;
    int dx = fx ? x + (sx + w - b) : x + (a - sx), dy = fy ? y + (sy + h - d) : y + (c - sy);
    tc_blit_rows(s->bits, s->mask, s->stride, a, c, b - a, d - c, dx - tc.cam_x, dy - tc.cam_y,
                 (fx ? TC_FLIP_X : 0) | (fy ? TC_FLIP_Y : 0) | skip_flags(), 1);
}

static void tile(const tc_sheet *s, int n, int x, int y, int fx, int fy) {
    region(s, n % s->tiles_per_row * s->tw, n / s->tiles_per_row * s->th, s->tw, s->th, x, y, fx, fy);
}

void tc_sheet_spr(int n, int x, int y, float wt, float ht, int fx, int fy) {
    const tc_sheet *s = tc_sheet_current();
    if (!s || n < 0 || n >= s->ntiles || wt <= 0 || ht <= 0) return;
    TC_OUTLINE_RING(tc_sheet_spr(n, x, y, wt, ht, fx, fy));
    region(s, n % s->tiles_per_row * s->tw, n / s->tiles_per_row * s->th, (int)(wt * (float)s->tw), (int)(ht * (float)s->th), x, y, fx, fy);
}

void tc_sheet_rspr(int n, float wt, float ht, int x, int y, int angle, int scale_x, int scale_y) {
    const tc_sheet *s = tc_sheet_current();
    if (!s || n < 0 || n >= s->ntiles || wt <= 0 || ht <= 0) return;
    tc_image im = {s->bits, s->mask, s->stride, n % s->tiles_per_row * s->tw, n / s->tiles_per_row * s->th, (int)(wt * (float)s->tw), (int)(ht * (float)s->th)};
    im.w = imin(im.w, s->w - im.x); im.h = imin(im.h, s->h - im.y);
    tc_rspr(&im, x, y, angle, scale_x, scale_y, skip_flags(), 1);
}

static int pixel_class(const tc_sheet *s, int x, int y) {
    size_t k = (size_t)y * (size_t)s->stride + (size_t)(x >> 3);
    int sh = 7 - (x & 7);
    return (s->bits[k] >> sh) & 1 ? SHEET_INK : (s->mask[k] >> sh) & 1 ? SHEET_PAPER : SHEET_CLEAR;
}

/* 64-bit division is slow on the chip, so floor(i * a / b), 0 <= i < b, uses 32 bits when the product fits. */
static int scaled(int i, int a, int b, int narrow) { return narrow ? i * a / b : (int)((int64_t)i * a / b); }

static void stretch(const tc_sheet *s, int sx, int sy, int sw, int sh, int x, int y, int dw, int dh, int fx, int fy) {
    int X0 = x - tc.cam_x, Y0 = y - tc.cam_y;
    int xa = imax(X0, tc.clip_x0), xb = imin(X0 + dw, tc.clip_x1), ya = imax(Y0, tc.clip_y0), yb = imin(Y0 + dh, tc.clip_y1);
    if (xa >= xb || ya >= yb) return;
    tc_chip_acc.pixels += (uint32_t)(yb - ya) * (TC_COST_STRETCH_ROW + (uint32_t)(xb - xa) * TC_COST_STRETCH_PIXEL);
    const int skip[3] = {transparent[0], transparent[1], transparent[2]};
    const int narrow_x = (int64_t)dw * sw <= INT32_MAX, narrow_y = (int64_t)dh * sh <= INT32_MAX;
    enum { SRC_CHUNK = 128 };
    static int32_t src_col[SRC_CHUNK];
    for (int xc = xa; xc < xb; xc += SRC_CHUNK) {
        const int xe = imin(xc + SRC_CHUNK, xb);
        for (int X = xc; X < xe; X++) {
            int col = sx + (fx ? sw - 1 - scaled(X - X0, sw, dw, narrow_x) : scaled(X - X0, sw, dw, narrow_x));
            src_col[X - xc] = col < 0 || col >= s->w ? -1 : col;
        }
        for (int Y = ya; Y < yb; Y++) {
            int r = scaled(Y - Y0, sh, dh, narrow_y), row = sy + (fy ? sh - 1 - r : r);
            if (row < 0 || row >= s->h) continue;
            int run_start = xc, run_cls = -1;
            for (int X = xc; X <= xe; X++) {
                int cls = X < xe && src_col[X - xc] >= 0 ? pixel_class(s, src_col[X - xc], row) : -1;
                if (cls == run_cls && X < xe) continue;
                if (run_cls >= 0 && !skip[slot_of(run_cls)]) {
                    tc_chip_acc.pixels += TC_COST_STRETCH_SPAN + (uint32_t)(X - run_start) * TC_COST_STRETCH_SPAN_PX;
                    tc_blit_span(Y, run_start, X, run_cls == SHEET_INK);
                }
                run_start = X; run_cls = cls;
            }
        }
    }
}

/* Integer enlargement uses a scratch image and the row blit, so draw state applies as for spr. Bit i of nibble n becomes k bits at i * k. */
#define NIB_BIT(k, n, i) ((((n) >> (i)) & 1u) * (((1u << (k)) - 1u) << ((i) * (k))))
#define NIB(k, n) (NIB_BIT(k, n, 0) | NIB_BIT(k, n, 1) | NIB_BIT(k, n, 2) | NIB_BIT(k, n, 3))
#define NIB_ROW(k) {NIB(k, 0), NIB(k, 1), NIB(k, 2), NIB(k, 3), NIB(k, 4), NIB(k, 5), NIB(k, 6), NIB(k, 7), NIB(k, 8), NIB(k, 9), NIB(k, 10), NIB(k, 11), NIB(k, 12), NIB(k, 13), NIB(k, 14), NIB(k, 15)}
static const uint32_t NIBBLE[7][16] = {NIB_ROW(2), NIB_ROW(3), NIB_ROW(4), NIB_ROW(5), NIB_ROW(6), NIB_ROW(7), NIB_ROW(8)};

enum { SCRATCH_BYTES = 2048 };
static uint8_t scratch_bits[SCRATCH_BYTES], scratch_mask[SCRATCH_BYTES];

static void expand_row(const uint8_t *src, int n, int k, uint8_t *out) {
    const uint32_t *nib = NIBBLE[k - 2];
    for (int i = 0; i < n; i++) {
        uint64_t v = (uint64_t)nib[src[i] >> 4] << (4 * k) | nib[src[i] & 15];
        for (int j = k - 1; j >= 0; j--) *out++ = (uint8_t)(v >> (8 * j));
    }
}

int tc_sheet_sspr_general;

/* Returns 0 when the clipped region is too wide for the scratch image. */
static int stretch_integer(const tc_sheet *s, int sx, int sy, int sw, int sh, int x, int y, int k) {
    const int X0 = x - tc.cam_x, Y0 = y - tc.cam_y, dw = sw * k, dh = sh * k;
    int xa = imax(X0, tc.clip_x0), xb = imin(X0 + dw, tc.clip_x1), ya = imax(Y0, tc.clip_y0), yb = imin(Y0 + dh, tc.clip_y1);
    if (xa >= xb || ya >= yb) return 1;
    const int c0 = imax((xa - X0) / k, -sx), c1 = imin((xb - 1 - X0) / k + 1, s->w - sx);
    const int r0 = imax((ya - Y0) / k, -sy), r1 = imin((yb - 1 - Y0) / k + 1, s->h - sy);
    if (c0 >= c1 || r0 >= r1) return 1;
    const int a = sx + c0, b = sx + c1, byte0 = a >> 3, nb = ((b - 1) >> 3) - byte0 + 1, stride = nb * k;
    if (stride * k > SCRATCH_BYTES) return 0;
    const int band = SCRATCH_BYTES / (stride * k);
    const uint32_t acc = tc_chip_acc.pixels;
    for (int r = r0; r < r1; r += band) {
        const int n = imin(band, r1 - r);
        for (int i = 0; i < n; i++) {
            const size_t at = (size_t)(sy + r + i) * (size_t)s->stride + (size_t)byte0;
            uint8_t *bits = scratch_bits + (size_t)i * k * stride, *mask = scratch_mask + (size_t)i * k * stride;
            expand_row(s->bits + at, nb, k, bits);
            expand_row(s->mask + at, nb, k, mask);
            for (int j = 1; j < k; j++) { memcpy(bits + j * stride, bits, (size_t)stride); memcpy(mask + j * stride, mask, (size_t)stride); }
        }
        tc_blit_rows(scratch_bits, scratch_mask, stride, (a & 7) * k, 0, (b - a) * k, n * k, X0 + c0 * k, Y0 + r * k, skip_flags(), 1);
    }
    const uint32_t rows = (uint32_t)(imin(yb, Y0 + r1 * k) - imax(ya, Y0 + r0 * k)), row_bytes = (uint32_t)((xb - 1) / 8 - xa / 8 + 1);
    tc_chip_acc.pixels = acc + TC_COST_EXPAND_CALL + (uint32_t)(r1 - r0) * (TC_COST_EXPAND_ROW + (uint32_t)nb * TC_COST_EXPAND_BYTE)
                         + rows * (TC_COST_EXPAND_DEST_ROW + row_bytes * TC_COST_EXPAND_DEST_BYTE) + tc_blit_mode_units(rows, rows * row_bytes, 0);
    return 1;
}

void tc_sheet_sspr(int sx, int sy, int sw, int sh, int x, int y, int dw, int dh, int fx, int fy) {
    const tc_sheet *s = tc_sheet_current();
    if (!s || sw < 1 || sh < 1 || dw < 1 || dh < 1) return;
    TC_OUTLINE_RING(tc_sheet_sspr(sx, sy, sw, sh, x, y, dw, dh, fx, fy));
    if (dw == sw && dh == sh) { region(s, sx, sy, sw, sh, x, y, fx, fy); return; }
    const int k = dw / sw;
    if (!tc_sheet_sspr_general && !fx && !fy && k >= 2 && k <= 8 && dw == sw * k && dh == sh * k && stretch_integer(s, sx, sy, sw, sh, x, y, k)) return;
    stretch(s, sx, sy, sw, sh, x, y, dw, dh, fx, fy);
}

/* Nearest pixel. A half rounds up for sources and down for boxes (pixel center rule). The value is limited so that sums fit in int. */
static int field(float v, int center) {
    if (!(v == v)) return 0;
    v = v < -1048576.0f ? -1048576.0f : v > 1048576.0f ? 1048576.0f : v;
    return (int)(center ? ceilf(v - 0.5f) : floorf(v + 0.5f));
}

void tc_sheet_sprlist(const float *rec, int n) {
    int saved = tc_sheet_index();
    tc_chip_acc.pixels += TC_COST_SPRLIST_CALL;
    for (int k = 0; k < n; k++, rec += TC_SPRLIST_FIELDS) {
        tc_chip_acc.pixels += TC_COST_SPRLIST_ITEM;
        int flags = field(rec[1], 0);
        float sy = rec[3], sh = rec[5], dy = rec[7], dh = rec[9];
        if (flags & 12) {
            float cut = (flags & 4) ? (dy + dh) - rec[10] : rec[10] - dy;
            if (cut < 0) cut = 0;
            if (!(cut < dh)) continue;
            float part = sh * cut / dh;
            if (flags & 4) sh -= part; else { sy += part; sh -= part; dy += cut; }
            dh -= cut;
        }
        int x0 = field(rec[6], 1), x1 = field(rec[6] + rec[8], 1), y0 = field(dy, 1), y1 = field(dy + dh, 1);
        if (x1 <= x0 || y1 <= y0) continue;
        int sheet = field(rec[0], 0);
        if (sheet >= 0 && sheet != tc_sheet_index() && tc_sheet_select(sheet) != SHEET_OK) continue;
        tc_sheet_sspr(field(rec[2], 0), field(sy, 0), imax(1, field(rec[4], 0)), imax(1, field(sh, 0)), x0, y0, x1 - x0, y1 - y0, flags & 1, (flags >> 1) & 1);
    }
    tc_sheet_select(saved);
}

static int floor_div(int a, int b) { return a / b - (a % b != 0 && (a < 0) != (b < 0)); }

void tc_sheet_map(int cx, int cy, int x, int y, int cw, int ch, int layer) {
    const tc_sheet *s = tc_sheet_current();
    const uint16_t *cells = tc_map_cells();
    int mw, mh;
    tc_map_dims(&mw, &mh);
    if (!s || !cells || cw < 1 || ch < 1) return;
    tc_scale();
    int i0 = imax(0, floor_div(tc.clip_x0 + tc.cam_x - x, s->tw)), i1 = imin(cw - 1, floor_div(tc.clip_x1 - 1 + tc.cam_x - x, s->tw));
    int j0 = imax(0, floor_div(tc.clip_y0 + tc.cam_y - y, s->th)), j1 = imin(ch - 1, floor_div(tc.clip_y1 - 1 + tc.cam_y - y, s->th));
    int ring = tc_map_wrap(), mask = tc_map_mask();                  /* map_wrap: the map repeats in x (bit 0) and y (bit 1). map_mask: the bits of a cell that give the tile number. */
    if (!(ring & 1)) { i0 = imax(i0, -cx); i1 = imin(i1, mw - 1 - cx); }
    if (!(ring & 2)) { j0 = imax(j0, -cy); j1 = imin(j1, mh - 1 - cy); }
    if (i1 >= i0 && j1 >= j0) tc_chip_acc.pixels += (uint32_t)(i1 - i0 + 1) * (uint32_t)(j1 - j0 + 1) * TC_COST_MAP_CELL;
    for (int j = j0; j <= j1; j++) {
        int my = cy + j;
        if (ring & 2) my = (my % mh + mh) % mh;
        const uint16_t *row = cells + (size_t)my * (size_t)mw;
        for (int i = i0; i <= i1; i++) {
            int mx = cx + i;
            if (ring & 1) mx = (mx % mw + mw) % mw;
            int n = row[mx] & mask;
            if (!n || n >= s->ntiles || (layer && (s->flags[n] & layer) != layer)) continue;
            tc_chip_acc.pixels += TC_COST_MAP_TILE;
            tile(s, s->anim ? s->anim[n] : n, x + i * s->tw, y + j * s->th, 0, 0);
        }
    }
}

/* tline draws both ends. Map position and step are in tiles (after tline(bits): 2^(13 - bits) tiles). The position repeats every 256 tiles. */
void tc_sheet_tline_bits(int bits) { tline_unit = bits >= 13 && bits <= 30 ? (float)(1 << (bits - 13)) : 1.0f; }

void tc_sheet_tline(int x0, int y0, int x1, int y1, float mx, float my, float mdx, float mdy, int has_md, int layer) {
    const tc_sheet *s = tc_sheet_current();
    if (!s) return;
    if (!has_md) mdx = 0.125f * tline_unit;
    int dx = x1 - x0, dy = y1 - y0, n = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) ? (dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy);
    float u = 1.0f / tline_unit;
    mx *= u; my *= u; mdx *= u; mdy *= u;
    tc_scale();
    tc_chip_acc.pixels += (uint32_t)n + 1;
    for (int i = 0; i <= n; i++, mx += mdx, my += mdy) {
        float tx = mx - 256.0f * floorf(mx / 256.0f), ty = my - 256.0f * floorf(my / 256.0f);
        int cx = (int)tx, cy = (int)ty, t = tc_map_get(cx, cy);
        if (!t || t >= s->ntiles || (layer && (s->flags[t] & layer) != layer)) continue;
        if (s->anim) t = s->anim[t];
        int px = (int)((tx - (float)cx) * (float)s->tw), py = (int)((ty - (float)cy) * (float)s->th);
        int cls = tc_sheet_get(t % s->tiles_per_row * s->tw + px, t / s->tiles_per_row * s->th + py);
        if (transparent[slot_of(cls)]) continue;
        tc_pset(n ? x0 + (int)((int64_t)dx * i / n) : x0, n ? y0 + (int)((int64_t)dy * i / n) : y0, cls == SHEET_INK);
    }
}
