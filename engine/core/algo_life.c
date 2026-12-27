/* With wrap, a neighbor can be counted twice on a grid 1 or 2 cells wide. Without wrap, cells outside the grid are dead. Rules use Golly / LifeWiki notation (B = birth counts, S = survival counts), and rule "B3/S23" is Conway's. */
#include <ctype.h>
#include "algo.h"
#include "algo_cost.h"
#include "sheet.h"
#include "tc.h"

int tc_life_rule(const char *s, uint16_t *birth, uint16_t *survive) {
    uint16_t m[2] = {0, 0}, seen = 0;
    int cur = -1;
    for (; *s; s++) {
        int c = toupper((unsigned char)*s);
        if (c == 'B' || c == 'S') {
            cur = c == 'S';
            if (seen >> cur & 1) return -1;
            seen |= 1u << cur;
        } else if (c >= '0' && c <= '8' && cur >= 0) m[cur] |= (uint16_t)(1u << (c - '0'));
        else if (c != '/' && c != ' ') return -1;
    }
    if (!seen) return -1;
    *birth = m[0];
    *survive = m[1];
    return 0;
}

typedef struct { int (*on)(const void *, int, int); void (*set)(void *, int, int, int); } life_ops;

static int next_cell(const life_ops *ops, const void *src, int w, int h, int x, int y, int wrap, uint16_t birth, uint16_t survive) {
    int n = 0;
    for (int dy = -1; dy <= 1; dy++) {
        int yy = y + dy;
        if (yy < 0 || yy >= h) { if (!wrap) continue; yy = (yy + h) % h; }
        for (int dx = -1; dx <= 1; dx++) {
            if (!dx && !dy) continue;
            int xx = x + dx;
            if (xx < 0 || xx >= w) { if (!wrap) continue; xx = (xx + w) % w; }
            n += ops->on(src, xx, yy);
        }
    }
    return ((ops->on(src, x, y) ? survive : birth) >> n & 1) != 0;
}

static int run(const life_ops *ops, const void *src, void *dst, int w, int h, uint16_t birth, uint16_t survive, int wrap) {
    int live = 0;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int v = next_cell(ops, src, w, h, x, y, wrap, birth, survive);
            ops->set(dst, x, y, v);
            live += v;
        }
    return live;
}

typedef struct { const tc_view *v; int w; } grid_ref;
static int grid_on(const void *g, int x, int y) { const grid_ref *r = g; return tcv_nonzero(r->v, (uint32_t)(y * r->w + x)); }
static void grid_set(void *g, int x, int y, int v) { grid_ref *r = g; tcv_put_int((tc_view *)r->v, (uint32_t)(y * r->w + x), v); }

static int near_row(const uint8_t *r, int xl, int x, int xr) { return r ? (xl >= 0 && r[xl] != 0) + (r[x] != 0) + (xr >= 0 && r[xr] != 0) : 0; }

static int step_u8(const uint8_t *s, uint8_t *d, int w, int h, uint16_t birth, uint16_t survive, int wrap) {
    int live = 0;
    for (int y = 0; y < h; y++) {
        const uint8_t *above = y > 0 ? s + (size_t)(y - 1) * w : wrap ? s + (size_t)(h - 1) * w : NULL, *row = s + (size_t)y * w;
        const uint8_t *below = y < h - 1 ? s + (size_t)(y + 1) * w : wrap ? s : NULL;
        for (int x = 0; x < w; x++) {
            int xl = x > 0 ? x - 1 : wrap ? w - 1 : -1, xr = x < w - 1 ? x + 1 : wrap ? 0 : -1;
            int n = near_row(above, xl, x, xr) + near_row(below, xl, x, xr) + (xl >= 0 && row[xl] != 0) + (xr >= 0 && row[xr] != 0);
            int v = ((row[x] ? survive : birth) >> n) & 1;
            d[(size_t)y * w + x] = (uint8_t)v;
            live += v;
        }
    }
    return live;
}

int tc_life_step(const tc_view *src, tc_view *dst, int w, int h, uint16_t birth, uint16_t survive, int wrap) {
    static const life_ops ops = {grid_on, grid_set};
    if (src->kind == TC_AK_U8 && dst->kind == TC_AK_U8) return step_u8(src->p, dst->p, w, h, birth, survive, wrap);
    grid_ref s = {src, w}, d = {dst, w};
    return run(&ops, &s, &d, w, h, birth, survive, wrap);
}

static int sheet_on(const void *s, int x, int y) { const tc_sheet *t = s; return t->bits[y * t->stride + (x >> 3)] >> (7 - (x & 7)) & 1; }
static void sheet_set(void *s, int x, int y, int v) {
    tc_sheet *t = s;
    uint8_t bit = (uint8_t)(0x80 >> (x & 7));
    uint8_t *b = &t->bits[y * t->stride + (x >> 3)], *m = &t->mask[y * t->stride + (x >> 3)];
    if (v) { *b |= bit; *m |= bit; } else { *b &= (uint8_t)~bit; *m &= (uint8_t)~bit; }
}

int tc_life_step_sheet(int src, int dst, uint16_t birth, uint16_t survive, int wrap) {
    static const life_ops ops = {sheet_on, sheet_set};
    int keep = tc_sheet_index();
    tc_sheet_select(src);
    const tc_sheet *a = tc_sheet_current();
    tc_sheet_select(dst);
    const tc_sheet *b = tc_sheet_current();
    int live = -1;
    if (a && b && a != b && a->w == b->w && a->h == b->h) {
        live = run(&ops, a, (tc_sheet *)b, a->w, a->h, birth, survive, wrap);
        tc_algo_units((uint64_t)(uint32_t)(a->w * a->h) * TC_ALGO_LIFE_SHEET_CELL);
    }
    tc_sheet_select(keep);
    return live;
}
