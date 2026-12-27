#include "sheet.h"
#include "scene3.h"
#include <stdlib.h>
#include <string.h>
#include "arena.h"
#include "blit.h"
#include "tc.h"
#include "tc_state.h"
#include "gfx_cost.h"

static tc_sheet sheets[TC_SHEETS];
static int cur;

static int imax(int a, int b) { return a > b ? a : b; }
static int imin(int a, int b) { return a < b ? a : b; }

static size_t planes_cost(int stride, int h, int ntiles) { return 2 * (size_t)stride * (size_t)h + (size_t)ntiles; }

static void release(tc_sheet *s) {
    if (s->bits && tc.fbp == s->bits) tc_surface_end();
    if (s->bits) tc_arena_uncharge(planes_cost(s->stride, s->h, s->ntiles) + (s->anim ? (size_t)s->ntiles * sizeof *s->anim : 0));
    free(s->bits); free(s->mask); free(s->flags); free(s->anim);
    memset(s, 0, sizeof *s);
}

void tc_sheet_reset(void) {
    for (int i = 0; i < TC_SHEETS; i++) release(&sheets[i]);
    cur = 0;
    tc_font_custom(NULL, 0, 0);
    tc_map_reset();
    tc_scene3_reset();
    tc_sheet_palt_reset();
}

int tc_sheet_create(int i, int w, int h, int tw, int th) {
    tw = tw ? tw : imin(8, w); th = th ? th : imin(8, h);
    if (i < 0 || i >= TC_SHEETS || w < 1 || h < 1 || w > TC_SHEET_MAX_SIDE || h > TC_SHEET_MAX_SIDE || (long)w * h > TC_SHEET_MAX_PIXELS) return SHEET_BAD_ARGS;
    if (tw < 1 || th < 1 || tw > w || th > h || (long)(w / tw) * (h / th) > TC_SHEET_MAX_TILES) return SHEET_BAD_ARGS;
    tc_sheet n = {.w = w, .h = h, .tw = tw, .th = th, .stride = (w + 7) / 8, .tiles_per_row = w / tw, .ntiles = (w / tw) * (h / th)};
    size_t plane = (size_t)n.stride * (size_t)h;
    const size_t cost = planes_cost(n.stride, n.h, n.ntiles);
    if (!tc_arena_charge(cost)) return SHEET_NO_MEMORY;
    n.bits = calloc(plane, 1); n.mask = calloc(plane, 1); n.flags = calloc((size_t)n.ntiles, 1);
    if (!n.bits || !n.mask || !n.flags) { free(n.bits); free(n.mask); free(n.flags); tc_arena_uncharge(cost); return SHEET_NO_MEMORY; }
    release(&sheets[i]);
    sheets[i] = n;
    cur = i;
    return SHEET_OK;
}

int tc_sheet_load(int i, const uint8_t *src, size_t len, int w, int h, int tw, int th) {
    int r = tc_sheet_create(i, w, h, tw, th);
    if (r != SHEET_OK) return r;
    tc_sheet *s = &sheets[i];
    size_t plane = (size_t)s->stride * (size_t)h;
    memcpy(s->bits, src, len < plane ? len : plane);
    if (len >= 2 * plane) memcpy(s->mask, src + plane, plane); else memcpy(s->mask, s->bits, plane);
    uint8_t tail = (uint8_t)(0xFF << ((8 - (w & 7)) & 7));
    for (int y = 0; y < h; y++) {
        s->mask[(size_t)y * (size_t)s->stride + (size_t)s->stride - 1] &= tail;
        s->bits[(size_t)y * (size_t)s->stride + (size_t)s->stride - 1] &= tail;
    }
    for (size_t k = 0; k < plane; k++) s->bits[k] &= s->mask[k];
    return SHEET_OK;
}

const tc_sheet *tc_sheet_current(void) {
    if (!sheets[cur].bits && tc_sheet_create(cur, 128, 128, 8, 8) != SHEET_OK) return NULL;
    return &sheets[cur];
}

int tc_sheet_select(int i) {
    if (i < 0 || i >= TC_SHEETS) return SHEET_BAD_ARGS;
    cur = i;
    return tc_sheet_current() ? SHEET_OK : SHEET_NO_MEMORY;
}

int tc_sheet_index(void) { return cur; }

int tc_sheet_class(int color) { return color == 0 ? SHEET_CLEAR : color == 1 ? SHEET_PAPER : SHEET_INK; }

int tc_sheet_get(int x, int y) {
    const tc_sheet *s = tc_sheet_current();
    if (!s) return SHEET_CLEAR;
    if (x < 0 || y < 0 || x >= s->w || y >= s->h) return s->edge;
    size_t k = (size_t)y * (size_t)s->stride + (size_t)(x >> 3);
    int sh = 7 - (x & 7);
    return (s->bits[k] >> sh) & 1 ? SHEET_INK : (s->mask[k] >> sh) & 1 ? SHEET_PAPER : SHEET_CLEAR;
}

void tc_sheet_set(int x, int y, int v) {
    const tc_sheet *s = tc_sheet_current();
    if (!s || x < 0 || y < 0 || x >= s->w || y >= s->h) return;
    size_t k = (size_t)y * (size_t)s->stride + (size_t)(x >> 3);
    uint8_t m = (uint8_t)(0x80 >> (x & 7));
    int c = tc_sheet_class(v);
    s->bits[k] = c == SHEET_INK ? (uint8_t)(s->bits[k] | m) : (uint8_t)(s->bits[k] & ~m);
    s->mask[k] = c == SHEET_CLEAR ? (uint8_t)(s->mask[k] & ~m) : (uint8_t)(s->mask[k] | m);
}

void tc_sheet_set_edge(int v) { tc_sheet *s = (tc_sheet *)tc_sheet_current(); if (s) s->edge = tc_sheet_class(v); }

int tc_sheet_flags(int n) {
    const tc_sheet *s = tc_sheet_current();
    return s && n >= 0 && n < s->ntiles ? s->flags[n] : 0;
}

void tc_sheet_set_flags(int n, int v) {
    const tc_sheet *s = tc_sheet_current();
    if (s && n >= 0 && n < s->ntiles) s->flags[n] = (uint8_t)v;
}

void tc_sheet_animtile(int n, int as) {
    tc_sheet *s = (tc_sheet *)tc_sheet_current();
    if (!s || !s->anim) {
        if (!s || n < 0) return;
        const size_t cost = (size_t)s->ntiles * sizeof *s->anim;
        if (!tc_arena_charge(cost)) return;
        s->anim = malloc(cost);
        if (!s->anim) { tc_arena_uncharge(cost); return; }
        for (int k = 0; k < s->ntiles; k++) s->anim[k] = (uint16_t)k;
    }
    if (n < 0) for (int k = 0; k < s->ntiles; k++) s->anim[k] = (uint16_t)k;
    else if (n < s->ntiles) s->anim[n] = (uint16_t)(as >= 0 && as < s->ntiles ? as : n);
}

static inline void row_byte(int op, uint8_t *drow, int bx, unsigned v, unsigned valid) {
    unsigned d = drow[bx];
    switch (op) {
    case SHEET_OP_AND: d &= v | ~valid; break;
    case SHEET_OP_OR: d |= v & valid; break;
    case SHEET_OP_ANDNOT: d &= ~(v & valid); break;
    case SHEET_OP_XOR: d ^= v & valid; break;
    default: d = (d & ~valid) | (v & valid); break;
    }
    drow[bx] = (uint8_t)d;
}

/* The source row may overlap the destination, so each source byte is read before it is overwritten. */
static void row_op_aligned(int op, uint8_t *drow, const uint8_t *srow, int sstride, int off, int dx, int w) {
    const int b0 = dx >> 3, b1 = (dx + w - 1) >> 3, up = off < 0;
#define SRC(bx) ((unsigned)((bx) + off) < (unsigned)sstride ? srow[(bx) + off] : 0u)
    row_byte(op, drow, up ? b1 : b0, SRC(up ? b1 : b0), tc_edge_mask(dx, dx + w, up ? b1 : b0));
    if (b1 > b0) {
        if (b1 - b0 > 1) {
            if (op == SHEET_OP_COPY && b0 + 1 + off >= 0 && b1 - 1 + off < sstride) memmove(drow + b0 + 1, srow + b0 + 1 + off, (size_t)(b1 - b0 - 1));
            else if (up) for (int bx = b1 - 1; bx > b0; bx--) row_byte(op, drow, bx, SRC(bx), 0xFFu);
            else for (int bx = b0 + 1; bx < b1; bx++) row_byte(op, drow, bx, SRC(bx), 0xFFu);
        }
        row_byte(op, drow, up ? b0 : b1, SRC(up ? b0 : b1), tc_edge_mask(dx, dx + w, up ? b0 : b1));
    }
#undef SRC
}

static void row_op(int op, uint8_t *drow, const uint8_t *srow, int sstride, int sx, int dx, int w) {
    uint8_t tmp[TC_SHEET_MAX_SIDE / 8 + 2];
    int b0 = dx >> 3, b1 = (dx + w - 1) >> 3;
    if (!((sx - dx) & 7)) { row_op_aligned(op, drow, srow, sstride, (sx - dx) >> 3, dx, w); return; }
    for (int bx = b0; bx <= b1; bx++) tmp[bx - b0] = tc_fetch8(srow, sstride, sx + bx * 8 - dx);
    for (int bx = b0; bx <= b1; bx++) row_byte(op, drow, bx, tmp[bx - b0], tc_edge_mask(dx, dx + w, bx));
}

static int trim(int *s, int *n, int delta, int srcn, int dstn) {
    int a = imax(imax(*s, 0), -delta), b = imin(imin(*s + *n, srcn), dstn - delta);
    if (b <= a) return 0;
    *s = a; *n = b - a;
    return 1;
}

int tc_sheet_op(int op, int sx, int sy, int w, int h, int dx, int dy, int src) {
    tc_sheet *d = (tc_sheet *)tc_sheet_current();
    if (src < 0) src = cur;
    if (!d || src >= TC_SHEETS || op < SHEET_OP_AND || op > SHEET_OP_COPY) return 0;
    tc_sheet *s = src == cur ? d : &sheets[src];
    int mx = dx - sx, my = dy - sy;
    if (!s->bits || w < 1 || h < 1 || !trim(&sx, &w, mx, s->w, d->w) || !trim(&sy, &h, my, s->h, d->h)) return 0;
    dx = sx + mx; dy = sy + my;
    int up = s == d && dy > sy;
    for (int k = 0; k < h; k++) {
        int r = up ? h - 1 - k : k;
        size_t so = (size_t)(sy + r) * (size_t)s->stride, dof = (size_t)(dy + r) * (size_t)d->stride;
        row_op(op, d->bits + dof, s->bits + so, s->stride, sx, dx, w);
        row_op(op == SHEET_OP_XOR ? SHEET_OP_OR : op, d->mask + dof, s->mask + so, s->stride, sx, dx, w);
        for (int bx = dx >> 3; bx <= (dx + w - 1) >> 3; bx++) d->bits[dof + (size_t)bx] &= d->mask[dof + (size_t)bx];
    }
    return w * h;
}

int tc_sheet_count(int x, int y, int w, int h) {
    const tc_sheet *s = tc_sheet_current();
    int n = 0;
    if (!s || w < 1 || h < 1 || !trim(&x, &w, 0, s->w, s->w) || !trim(&y, &h, 0, s->h, s->h)) return 0;
    for (int r = y; r < y + h; r++)
        for (int bx = x >> 3; bx <= (x + w - 1) >> 3; bx++)
            n += __builtin_popcount(s->bits[(size_t)r * (size_t)s->stride + (size_t)bx] & tc_edge_mask(x, x + w, bx));
    return n;
}

static void row_fill_byte(uint8_t *drow, int dx, int w, int set, int bx) {
    uint8_t m = (uint8_t)tc_edge_mask(dx, dx + w, bx);
    drow[bx] = set ? (uint8_t)(drow[bx] | m) : (uint8_t)(drow[bx] & ~m);
}

static void row_fill(uint8_t *drow, int dx, int w, int set) {
    const int b0 = dx >> 3, b1 = (dx + w - 1) >> 3;
    row_fill_byte(drow, dx, w, set, b0);
    if (b1 == b0) return;
    if (b1 - b0 > 1) memset(drow + b0 + 1, set ? 0xFF : 0, (size_t)(b1 - b0 - 1));
    row_fill_byte(drow, dx, w, set, b1);
}

int tc_sheet_fill(int x, int y, int w, int h, int v) {
    tc_sheet *s = (tc_sheet *)tc_sheet_current();
    int c = tc_sheet_class(v);
    if (!s || w < 1 || h < 1 || !trim(&x, &w, 0, s->w, s->w) || !trim(&y, &h, 0, s->h, s->h)) return 0;
    for (int r = y; r < y + h; r++) {
        row_fill(s->bits + (size_t)r * (size_t)s->stride, x, w, c == SHEET_INK);
        row_fill(s->mask + (size_t)r * (size_t)s->stride, x, w, c != SHEET_CLEAR);
    }
    return w * h;
}

size_t tc_sheet_pack(uint8_t *out, int x, int y, int w, int h) {
    const tc_sheet *s = tc_sheet_current();
    const size_t rb = (size_t)(w + 7) / 8, plane = rb * (size_t)h;
    const int x0 = x, y0 = y;
    memset(out, 0, 2 * plane);
    tc_chip_acc.pixels += TC_COST_PACK_CALL + (uint32_t)h * TC_COST_PACK_ROW + (uint32_t)(2 * plane) * (x & 7 ? TC_COST_PACK_SHIFT_BYTE : TC_COST_PACK_BYTE);
    if (!s || !trim(&x, &w, -x0, s->w, w) || !trim(&y, &h, -y0, s->h, h)) return 2 * plane;
    for (int r = y; r < y + h; r++) {
        const size_t so = (size_t)r * (size_t)s->stride, o = (size_t)(r - y0) * rb;
        row_op(SHEET_OP_COPY, out + o, s->bits + so, s->stride, x, x - x0, w);
        row_op(SHEET_OP_COPY, out + plane + o, s->mask + so, s->stride, x, x - x0, w);
    }
    return 2 * plane;
}

int tc_sheet_grab(int i, int dx, int dy, int sx, int sy, int w, int h) {
    tc_sheet *d = i >= 0 && i < TC_SHEETS && sheets[i].bits ? &sheets[i] : NULL;
    tc_scale();
    if (!d || tc_on_gray() || d->bits == tc.fbp || w < 1 || h < 1) return -1;
    int mx = dx - sx, my = dy - sy;
    if (!trim(&sx, &w, mx, tc.w, d->w) || !trim(&sy, &h, my, tc.h, d->h)) return 0;
    dx = sx + mx; dy = sy + my;
    for (int r = 0; r < h; r++) {
        size_t dof = (size_t)(dy + r) * (size_t)d->stride;
        row_op(SHEET_OP_COPY, d->bits + dof, tc.fbp + (size_t)(sy + r) * (size_t)tc.stride, tc.stride, sx, dx, w);
        row_fill(d->mask + dof, dx, w, 1);
    }
    tc_chip_acc.pixels += TC_COST_GRAB_CALL + (uint32_t)(((long)w * h * TC_COST_GRAB_PIXEL_TENTHS + 9) / 10);
    return w * h;
}

int tc_sheet_target(int i) {
    tc_scale();
    if (i < 0) { tc_surface_end(); return SHEET_OK; }
    tc_sheet *s = i < TC_SHEETS && sheets[i].bits ? &sheets[i] : NULL;
    if (!s) return SHEET_BAD_ARGS;
    tc_surface_begin(s->bits, s->mask, s->w, s->h, s->stride);
    return SHEET_OK;
}

/* TC_FONT_SHEET: code point cp is tile cp - font_first (counted row by row) of sheet font_sheet_i. The tile's ink pixels are the glyph. */
static int font_sheet_i, font_first;

static const uint8_t *font_glyph(uint32_t cp) {
    static uint8_t rows[TC_FONT_SHEET_MAX_H];
    const tc_sheet *s = &sheets[font_sheet_i];
    long n = (long)cp - font_first;
    if (!s->bits || n < 0 || n >= s->ntiles) return NULL;
    int x0 = (int)(n % s->tiles_per_row) * s->tw, y0 = (int)(n / s->tiles_per_row) * s->th;
    memset(rows, 0, sizeof rows);
    for (int r = 0; r < s->th; r++) {
        unsigned v = 0;
        for (int c = 0; c < s->tw; c++) v |= (unsigned)((s->bits[(size_t)(y0 + r) * (size_t)s->stride + (size_t)((x0 + c) >> 3)] >> (7 - ((x0 + c) & 7))) & 1) << (7 - c);
        rows[r] = (uint8_t)v;
    }
    return rows;
}

int tc_sheet_font(int i, int first) {
    if (i < 0 || i >= TC_SHEETS || !sheets[i].bits || sheets[i].tw > TC_FONT_SHEET_MAX_W || sheets[i].th > TC_FONT_SHEET_MAX_H) return SHEET_BAD_ARGS;
    font_sheet_i = i;
    font_first = first;
    tc_font_custom(font_glyph, sheets[i].tw, sheets[i].th);
    return tc_font(TC_FONT_SHEET);
}
