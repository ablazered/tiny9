/* Positions are in 1/65536 of a pixel, in int64 so that no argument overflows. */
#include <math.h>
#include "algo.h"
#include "algo_cost.h"

static int64_t floor_div(int64_t a, int64_t b) {
    const int32_t x = (int32_t)a, y = (int32_t)b;
    if (x == a && y == b && y > 0) { const int32_t q = x / y; return q - (x % y != 0 && x < 0); }
    int64_t q = a / b;
    return q - (a % b != 0 && (a < 0) != (b < 0));
}

typedef struct { const tc_cellgrid *c; int64_t looked; } probe;

static int outside_solid(const tc_cellgrid *c) { return c->outside != 0; }

static int solid(void *ctx, int64_t cx, int64_t cy, int vertical, int dir) {
    probe *const p = ctx;
    const tc_cellgrid *c = p->c;
    if (cx < 0 || cy < 0 || cx >= c->w || cy >= c->h) return outside_solid(c);
    p->looked++;
    int32_t v = tcv_get(c->g, (uint32_t)((int32_t)cy * c->w + (int32_t)cx));
    if (c->oneway && (v & c->oneway)) return vertical && dir > 0;
    return (v & c->mask) != 0;
}

static int64_t slide(void *ctx, tc_solid_fn solid_at, const tc_slide_grid *g, int64_t x, int64_t y, int64_t bw, int64_t bh, int64_t d, int horiz, int *hit) {
    const int64_t cell = (int64_t)(horiz ? g->cw : g->ch) << TC_MOVE_BITS, ccell = (int64_t)(horiz ? g->ch : g->cw) << TC_MOVE_BITS;
    const int64_t size = horiz ? bw : bh, lo = horiz ? x : y, cross = horiz ? y : x, csize = horiz ? bh : bw, dim = horiz ? g->w : g->h, cdim = horiz ? g->h : g->w;
    const int dir = d > 0 ? 1 : -1, out = g->outside != 0;
    *hit = 0;
    if (!d) return 0;
    const int64_t edge = dir > 0 ? lo + size - 1 : lo;
    int64_t c0 = floor_div(cross, ccell), c1 = floor_div(cross + csize - 1, ccell), first = floor_div(edge, cell) + dir, last = floor_div(edge + d, cell);
    const int crosses_out = out && (c0 < 0 || c1 >= cdim);
    if (g->ring >> !horiz & 1) { if ((last - first) * dir >= dim) last = first + dir * (dim - 1); }
    else if (out) { if (dir > 0 ? (last > dim && first <= dim) : (last < -1 && first >= -1)) last = dir > 0 ? dim : -1; }
    else if (dir > 0) { if (first < 0) first = 0; if (last > dim - 1) last = dim - 1; }
    else { if (first > dim - 1) first = dim - 1; if (last < 0) last = 0; }
    if (!out && !(g->ring >> horiz & 1)) { if (c0 < 0) c0 = 0; if (c1 > cdim - 1) c1 = cdim - 1; }
    for (int64_t k = first; dir > 0 ? k <= last : k >= last; k += dir) {
        int blocked = crosses_out;
        for (int64_t m = c0; m <= c1 && !blocked; m++) blocked = horiz ? solid_at(ctx, k, m, 0, dir) : solid_at(ctx, m, k, 1, dir);
        if (!blocked) continue;
        *hit = dir;
        return (dir > 0 ? k * cell - 1 : (k + 1) * cell) - edge;
    }
    return d;
}

static int64_t fixed(float v) {
    if (!(v == v)) return 0;
    if (v > 1e9f) v = 1e9f;
    if (v < -1e9f) v = -1e9f;
    v *= (float)(1 << TC_MOVE_BITS);
    const int64_t t = (int64_t)v;
    return t - ((float)t > v);
}

void tc_move_box(void *ctx, tc_solid_fn solid_at, const tc_slide_grid *g, const float in[6], float out[4]) {
    int64_t v[6];
    int hx = 0, hy = 0;
    for (int i = 0; i < 6; i++) v[i] = fixed(in[i]);
    if (v[2] > 0 && v[3] > 0) {
        v[0] += slide(ctx, solid_at, g, v[0], v[1], v[2], v[3], v[4], 1, &hx);
        v[1] += slide(ctx, solid_at, g, v[0], v[1], v[2], v[3], v[5], 0, &hy);
    }
    for (int i = 0; i < 2; i++) out[i] = (float)v[i] / (float)(1 << TC_MOVE_BITS);
    out[2] = (float)hx; out[3] = (float)hy;
}

void tc_gridmove(const tc_cellgrid *c, const float in[6], float out[4]) {
    probe p = {c, 0};
    const tc_slide_grid g = {c->w, c->h, c->cell, c->cell, 0, c->outside};
    tc_move_box(&p, solid, &g, in, out);
    tc_algo_units(TC_ALGO_CELL_CALL + (uint64_t)p.looked * TC_ALGO_CELL_PROBE);
}

typedef struct { int64_t count, fx, fy; } tally;

static void outside_run(tally *t, const tc_cellgrid *c, int64_t n, int64_t x, int64_t y) {
    if (!outside_solid(c) || n <= 0) return;
    if (!t->count) { t->fx = x; t->fy = y; }
    t->count += n;
}

int64_t tc_gridbox(const tc_cellgrid *c, int64_t x, int64_t y, int64_t bw, int64_t bh, int64_t *cx, int64_t *cy) {
    tc_cellgrid q = *c;
    probe p = {&q, 0};
    tally t = {0, -1, -1};
    q.oneway = 0;
    if (bw > 0 && bh > 0) {
        int64_t c0 = floor_div(x, c->cell), c1 = floor_div(x + bw - 1, c->cell), r0 = floor_div(y, c->cell), r1 = floor_div(y + bh - 1, c->cell), cols = c1 - c0 + 1;
        int64_t ra = r0 > 0 ? r0 : 0, rb = r1 < c->h - 1 ? r1 : c->h - 1, ca = c0 > 0 ? c0 : 0, cb = c1 < c->w - 1 ? c1 : c->w - 1;
        outside_run(&t, c, (r0 < 0 ? (r1 < -1 ? r1 : -1) - r0 + 1 : 0) * cols, c0, r0);
        for (int64_t r = ra; r <= rb; r++) {
            outside_run(&t, c, c0 < 0 ? (c1 < -1 ? c1 : -1) - c0 + 1 : 0, c0, r);
            for (int64_t k = ca; k <= cb; k++) if (solid(&p, k, r, 0, 0)) { if (!t.count) { t.fx = k; t.fy = r; } t.count++; }
            outside_run(&t, c, c1 >= c->w ? c1 - (c0 > c->w ? c0 : c->w) + 1 : 0, c0 > c->w ? c0 : c->w, r);
        }
        outside_run(&t, c, (r1 >= c->h ? r1 - (r0 > c->h ? r0 : c->h) + 1 : 0) * cols, c0, r0 > c->h ? r0 : c->h);
    }
    *cx = t.fx; *cy = t.fy;
    tc_algo_units(TC_ALGO_CELL_CALL + (uint64_t)p.looked * TC_ALGO_CELL_PROBE);
    return t.count;
}

static int is_float(const tc_view *v) { return v->kind == TC_AK_F32; }

static int64_t cell_of(const tc_view *p, const tc_view *v, uint32_t j, int back, int32_t cell, float inv) {   /* inv is 1 / cell when cell is a power of two, else 0. Multiplying by inv gives the same result and avoids a software float divide. */
    if (is_float(p)) { const float a = tcv_rd(p, j) - (back ? tcv_rd(v, j) : 0.0f); return tcv_floor_i32(inv != 0.0f ? a * inv : a / (float)cell); }
    return floor_div((int64_t)tcv_get(p, j) - (back ? (int64_t)tcv_get(v, j) : 0), cell);
}

static void undo(tc_view *p, const tc_view *v, uint32_t j) {
    if (is_float(p)) tcv_wr(p, j, tcv_rd(p, j) - tcv_rd(v, j));
    else tcv_put_int(p, j, (int32_t)((int64_t)tcv_get(p, j) - tcv_get(v, j)));
}

uint32_t tc_vec_collide(tc_view *px, tc_view *py, tc_view *vx, tc_view *vy, uint32_t n, const tc_cellgrid *c, float bounce, float friction) {
    probe p = {c, 0};
    uint32_t blocked = 0;
    const float inv = c->cell > 0 && (c->cell & (c->cell - 1)) == 0 ? 1.0f / (float)c->cell : 0.0f;
    for (uint32_t j = 0; j < n; j++) {
        int64_t x1 = cell_of(px, vx, j, 0, c->cell, inv), x0 = cell_of(px, vx, j, 1, c->cell, inv), y1 = cell_of(py, vy, j, 0, c->cell, inv);
        int bx = solid(&p, x1, cell_of(py, vy, j, 1, c->cell, inv), 0, 0), by = solid(&p, bx ? x0 : x1, y1, 0, 0);
        if (!bx && !by) continue;
        blocked++;
        if (bx) undo(px, vx, j);
        if (by) undo(py, vy, j);
        tcv_wr(vx, j, tcv_rd(vx, j) * (bx ? -bounce : friction));
        tcv_wr(vy, j, tcv_rd(vy, j) * (by ? -bounce : friction));
    }
    tc_algo_units(TC_ALGO_VCOL_CALL + (uint64_t)n * (TC_ALGO_VCOL_BODY + 2 * TC_ALGO_VCOL_PROBE));
    return blocked;
}
