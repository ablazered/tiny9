#pragma STDC FP_CONTRACT OFF
#include <float.h>
#include <math.h>
#include "algo.h"
#include "algo_cost.h"

#define TAU 6.283185307179586

static int cell_matches(const tc_view *v, uint32_t i, const uint8_t *want) {
    if (!want) return tcv_nonzero(v, i);
    const size_t es = (size_t)tcv_size(v->kind);
    return memcmp(v->p + es * i, want, es) == 0;
}

static int overlap(const tc_view *a, const tc_view *b) {
    const uintptr_t a0 = (uintptr_t)a->p, a1 = a0 + (size_t)a->n * (size_t)tcv_size(a->kind), b0 = (uintptr_t)b->p, b1 = b0 + (size_t)b->n * (size_t)tcv_size(b->kind);
    return a0 < b1 && b0 < a1;
}

enum { NB_U8_NONZERO, NB_U8_VALUE, NB_ANY };
static inline __attribute__((always_inline)) int nb_hit(const tc_view *v, uint32_t i, const uint8_t *pat, int mode) {
    return mode == NB_U8_NONZERO ? v->p[i] != 0 : mode == NB_U8_VALUE ? v->p[i] == pat[0] : cell_matches(v, i, pat);
}

static inline __attribute__((always_inline)) void nb_run(tc_view *dst, const tc_view *src, int w, int h, int reach, const uint8_t *pat, int diag, uint32_t cells, int mode) {
    uint32_t i = 0;
    for (int y = 0; y < h && i < cells; y++) {
        const int y0 = y - reach < 0 ? 0 : y - reach, y1 = y + reach >= h ? h - 1 : y + reach;
        for (int x = 0; x < w && i < cells; x++, i++) {
            const int x0 = x - reach < 0 ? 0 : x - reach, x1 = x + reach >= w ? w - 1 : x + reach;
            int count = 0;
            if (diag) {
                for (int yy = y0; yy <= y1; yy++)
                    for (int xx = x0; xx <= x1; xx++) count += nb_hit(src, (uint32_t)(yy * w + xx), pat, mode);
                count -= nb_hit(src, i, pat, mode);
            } else {
                for (int xx = x0; xx <= x1; xx++) count += nb_hit(src, (uint32_t)(y * w + xx), pat, mode);
                for (int yy = y0; yy <= y1; yy++) count += nb_hit(src, (uint32_t)(yy * w + x), pat, mode);
                count -= 2 * nb_hit(src, i, pat, mode);
            }
            tcv_put_int(dst, i, count);
        }
    }
}

int tc_neighbors(tc_view *dst, const tc_view *src, int w, int r, const tc_cell *v, int diag) {
    if (w < 1 || r < 1) return 0;
    const uint32_t h = src->n / (uint32_t)w, total = (uint32_t)w * h, cells = dst->n < total ? dst->n : total;
    const int reach = r < (w > (int)h ? w : (int)h) ? r : (w > (int)h ? w : (int)h);
    uint8_t want[4];
    if (overlap(dst, src)) return -1;
    if (v) tcv_encode(src->kind, v, want);
    const uint8_t *pat = v ? want : NULL;
    if (src->kind == TC_AK_U8) {
        if (pat) nb_run(dst, src, w, (int)h, reach, pat, diag, cells, NB_U8_VALUE);
        else nb_run(dst, src, w, (int)h, reach, pat, diag, cells, NB_U8_NONZERO);
    } else nb_run(dst, src, w, (int)h, reach, pat, diag, cells, NB_ANY);
    const uint64_t probes = diag ? (uint64_t)(2 * reach + 1) * (uint64_t)(2 * reach + 1) - 1 : 4 * (uint64_t)reach;
    tc_algo_units(TC_ALGO_NEIGHBORS_CALL + (uint64_t)cells * (TC_ALGO_NEIGHBORS_CELL + probes * TC_ALGO_NEIGHBORS_PROBE));
    return (int)cells;
}

static float sin_k(float a) {
    const float u = a * a;
    return a * (6.28318548f + (-1.74845553e-7f + u * (-41.3416748f + u * (81.5939407f + u * -75.4533997f))));
}

static float cos_k(float a) {
    const float u = a * a;
    return 1.0f + u * (-19.7392082f + u * (64.9393234f + u * (-85.4437408f + u * 59.2459641f)));
}

static float flush_turn(float v) { return fabsf(v) < 1e-9f ? 0.0f : v; }

float tc_turn_sin(float x) {   /* Returns -sin(2*pi*x), with x in turns: tc_turn_sin(0.25) is -1. */
    const float r = x - rintf(x);
    float a = fabsf(r);
    if (a > 0.25f) a = 0.5f - a;
    const float v = a > 0.125f ? cos_k(0.25f - a) : sin_k(a);
    return flush_turn(r < 0 ? v : -v);
}

float tc_turn_cos(float x) {
    float a = fabsf(x - rintf(x));
    int neg = 0;
    if (a > 0.25f) { a = 0.5f - a; neg = 1; }
    const float v = a > 0.125f ? sin_k(0.25f - a) : cos_k(a);
    return flush_turn(neg ? -v : v);
}

float tc_turn_atan2(float dx, float dy) {   /* The angle of (dx, dy) in turns [0, 1), y down: (1, 0) gives 0 and (0, -1) gives 0.25. */
    const float ax = fabsf(dx), ay = fabsf(dy), mx = ax > ay ? ax : ay, mn = ax > ay ? ay : ax;
    if (!(mx <= FLT_MAX)) {
        const double a = atan2(-(double)dy, (double)dx) / TAU;
        return flush_turn((float)(a < 0 ? a + 1 : a));
    }
    if (mx == 0.0f) return signbit(dx) ? 0.5f : 0.0f;
    const float z = mn / mx, u = z * z;
    float t = z * (0.159154937f + (6.42063824e-9f + u * (-0.0530513823f + u * (0.031821657f + u * (-0.022622617f + u * (0.0169960614f + u * (-0.0120648649f + u * (0.00693176128f + u * (-0.00263897749f + u * 0.000473420776f)))))))));
    if (ay > ax) t = 0.25f - t;
    if (dx < 0) t = 0.5f - t;
    return flush_turn(dy > 0 ? 1.0f - t : t);
}

static float apply(int op, float x, float y) {
    switch (op) {
    case TC_OP_SQRT: return x > 0 ? sqrtf(x) : 0.0f;
    case TC_OP_ABS: return fabsf(x);
    case TC_OP_FLOOR: return floorf(x);
    case TC_OP_SIN: return tc_turn_sin(x);
    case TC_OP_COS: return tc_turn_cos(x);
    case TC_OP_DIV: return x / y;
    case TC_OP_MIN: return x < y ? x : y;
    case TC_OP_MAX: return x > y ? x : y;
    default: return tc_turn_atan2(x, y);
    }
}

int tc_op_binary(int op) { return op == TC_OP_DIV || op == TC_OP_MIN || op == TC_OP_MAX || op == TC_OP_ATAN2; }

int tc_op_by_name(const char *name) {
    static const char *const names[TC_OP_COUNT] = {"sqrt", "abs", "floor", "sin", "cos", "div", "min", "max", "atan2"};
    for (int op = 0; op < TC_OP_COUNT; op++)
        if (!strcmp(name, names[op])) return op;
    return -1;
}

static uint32_t op_extra(int op) {
    switch (op) {
    case TC_OP_SQRT: return TC_ALGO_SQRT_UNITS;
    case TC_OP_DIV: return TC_ALGO_OP_DIV_UNITS;
    case TC_OP_SIN: case TC_OP_COS: return TC_ALGO_OP_SIN_UNITS;
    case TC_OP_ATAN2: return TC_ALGO_OP_ATAN2_UNITS;
    case TC_OP_FLOOR: return TC_ALGO_OP_FLOOR_UNITS;
    case TC_OP_ABS: return TC_ALGO_OP_ABS_UNITS;
    case TC_OP_MIN: case TC_OP_MAX: return TC_ALGO_OP_MINMAX_UNITS;
    default: return 0;
    }
}

void tc_bulk_op(tc_span a, int op, const tc_span *b, float k) {
    uint32_t n = b && b->n < a.n ? b->n : a.n;
    for (uint32_t j = 0; j < n; j++) {
        const uint32_t ia = a.i + j * a.step;
        const float y = b ? tcv_rd(&b->v, b->i + j * b->step) : k;
        tcv_wr(&a.v, ia, apply(op, tcv_rd(&a.v, ia), y));
    }
    tc_algo_units(TC_ALGO_BULK_CALL + (uint64_t)a.n * (TC_ALGO_BULK_UNITS + op_extra(op) + (a.v.kind == TC_AK_F32 ? 0 : TC_ALGO_BULK_INT_EXTRA)));
}

/* Coordinates are limited to +-1e9 so that a cell index fits int32. 64-bit divisions and products are library calls. */
static int32_t floor_cell(float f) { return (int32_t)floorf(f); }

static int32_t edge(int32_t i, int32_t n, int wrap) {
    if (wrap) { const int32_t m = i % n; return m < 0 ? m + n : m; }
    return i < 0 ? 0 : i >= n ? n - 1 : i;
}

static float sample_at(const tc_view *g, int w, float x, float y, int mode, int wrap) {
    const int h = w > 0 ? (int)(g->n / (uint32_t)w) : 0;
    if (h < 1 || x != x || y != y) return 0.0f;
    x = x < -1e9f ? -1e9f : x > 1e9f ? 1e9f : x;
    y = y < -1e9f ? -1e9f : y > 1e9f ? 1e9f : y;
    const int wx = wrap & TC_SAMPLE_WRAP_X, wy = wrap & TC_SAMPLE_WRAP_Y;
    if (mode == TC_SAMPLE_NEAREST) return tcv_rd(g, (uint32_t)(edge(floor_cell(y), h, wy) * w + edge(floor_cell(x), w, wx)));
    const float u = x - 0.5f, v = y - 0.5f;
    const float fx = u - floorf(u), fy = v - floorf(v);
    const int32_t cx = floor_cell(u), cy = floor_cell(v);
    const int32_t xa = edge(cx, w, wx), xb = edge(cx + 1, w, wx), ya = edge(cy, h, wy), yb = edge(cy + 1, h, wy);
    const float c00 = tcv_rd(g, (uint32_t)(ya * w + xa)), c10 = tcv_rd(g, (uint32_t)(ya * w + xb)), c01 = tcv_rd(g, (uint32_t)(yb * w + xa)), c11 = tcv_rd(g, (uint32_t)(yb * w + xb));
    const float ax = 1.0f - fx, ay = 1.0f - fy;
    float p = c00 * ax, q = c10 * fx;
    const float top = p + q;
    p = c01 * ax; q = c11 * fx;
    const float bottom = p + q;
    p = top * ay; q = bottom * fy;
    return p + q;
}

float tc_sample(const tc_view *g, int w, float x, float y, int mode, int wrap) {
    tc_algo_units(TC_ALGO_SAMPLE_UNITS);
    return sample_at(g, w, x, y, mode, wrap);
}

uint32_t tc_sample_many(const tc_view *g, int w, const tc_view *xs, const tc_view *ys, tc_view *out, uint32_t n, int mode, int wrap) {
    uint32_t m = n < xs->n ? n : xs->n;
    m = m < ys->n ? m : ys->n;
    m = m < out->n ? m : out->n;
    for (uint32_t j = 0; j < m; j++) tcv_wr(out, j, sample_at(g, w, tcv_rd(xs, j), tcv_rd(ys, j), mode, wrap));
    tc_algo_units(TC_ALGO_SAMPLE_CALL + (uint64_t)m * TC_ALGO_SAMPLE_UNITS);
    return m;
}
