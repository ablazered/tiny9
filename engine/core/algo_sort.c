/* Stable in-place sort: insertion-sorted blocks, then symmetric merges (Kim and Kutzner), O(n log^2 n) comparisons. Integer kinds compare as integers, not as f32. */
#include "algo.h"
#include "algo_cost.h"

typedef struct { tc_view v; uint32_t stride, key; int desc; } sortc;

static inline int key_lt(const sortc *c, uint32_t i, uint32_t j) {
    const uint32_t a = i * c->stride + c->key, b = j * c->stride + c->key;
    if (c->v.kind == TC_AK_F32) {
        const float x = tcv_ld_f32(c->v.p, a), y = tcv_ld_f32(c->v.p, b);
        if (x != x) return 0;
        if (y != y) return 1;
        return c->desc ? x > y : x < y;
    }
    const int32_t x = tcv_get(&c->v, a), y = tcv_get(&c->v, b);
    return c->desc ? x > y : x < y;
}

#define SWAP_LOOP(T) { T *x = (T *)__builtin_assume_aligned(c->v.p, sizeof(T)) + (size_t)i * c->stride, *y = (T *)__builtin_assume_aligned(c->v.p, sizeof(T)) + (size_t)j * c->stride; \
                       for (uint32_t k = 0; k < c->stride; k++) { T t = x[k]; x[k] = y[k]; y[k] = t; } }
static void swap_rec(const sortc *c, uint32_t i, uint32_t j) {
    switch (tcv_size(c->v.kind)) {
    case 1: SWAP_LOOP(uint8_t) break;
    case 2: SWAP_LOOP(uint16_t) break;
    default: SWAP_LOOP(uint32_t) break;
    }
}

static void swap_range(const sortc *c, uint32_t a, uint32_t b, uint32_t n) { for (uint32_t k = 0; k < n; k++) swap_rec(c, a + k, b + k); }

static void rotate(const sortc *c, uint32_t a, uint32_t m, uint32_t b) {
    uint32_t i = m - a, j = b - m;
    while (i != j) {
        if (i > j) { swap_range(c, m - i, m, j); i -= j; }
        else { swap_range(c, m - i, m + j - i, i); j -= i; }
    }
    swap_range(c, m - i, m, i);
}

static void insertion(const sortc *c, uint32_t a, uint32_t b) {
    for (uint32_t i = a + 1; i < b; i++)
        for (uint32_t j = i; j > a && key_lt(c, j, j - 1); j--) swap_rec(c, j, j - 1);
}

static void sym_merge(const sortc *c, uint32_t a, uint32_t m, uint32_t b) {
    if (m - a == 1) {
        uint32_t i = m, j = b;
        while (i < j) { uint32_t h = i + (j - i) / 2; if (key_lt(c, h, a)) i = h + 1; else j = h; }
        for (uint32_t k = a; k + 1 < i; k++) swap_rec(c, k, k + 1);
        return;
    }
    if (b - m == 1) {
        uint32_t i = a, j = m;
        while (i < j) { uint32_t h = i + (j - i) / 2; if (!key_lt(c, m, h)) i = h + 1; else j = h; }
        for (uint32_t k = m; k > i; k--) swap_rec(c, k, k - 1);
        return;
    }
    const uint32_t mid = a + (b - a) / 2, n = mid + m;
    uint32_t start, r;
    if (m > mid) { start = n - b; r = mid; } else { start = a; r = m; }
    const uint32_t p = n - 1;
    while (start < r) { uint32_t cc = start + (r - start) / 2; if (!key_lt(c, p - cc, cc)) start = cc + 1; else r = cc; }
    const uint32_t end = n - start;
    if (start < m && m < end) rotate(c, start, m, end);
    if (a < start && start < mid) sym_merge(c, a, start, mid);
    if (mid < end && end < b) sym_merge(c, mid, end, b);
}

static uint32_t ceil_log2(uint32_t n) { return n > 1 ? 32 - (uint32_t)__builtin_clz(n - 1) : 0; }

void tc_sort_run(tc_view *a, uint32_t n, uint32_t stride, uint32_t key, int desc) {
    const sortc c = {*a, stride, key, desc};
    enum { BLOCK = 20 };
    uint32_t lo = 0, hi = BLOCK;
    for (; hi <= n; lo = hi, hi += BLOCK) insertion(&c, lo, hi);
    insertion(&c, lo, n);
    for (uint32_t block = BLOCK; block < n; block *= 2) {
        lo = 0;
        for (hi = 2 * block; hi <= n; lo = hi, hi += 2 * block) sym_merge(&c, lo, lo + block, hi);
        if (lo + block < n) sym_merge(&c, lo, lo + block, n);
    }
    tc_algo_units((uint64_t)n * ceil_log2(n) * TC_ALGO_SORT_LOG2 + (uint64_t)n * stride * TC_ALGO_SORT_MOVE);
}

static inline void copy_same(tc_view *dst, uint32_t di, const tc_view *src, uint32_t si) {
    switch (tcv_size(dst->kind)) {
    case 4: tcv_st_i32(dst->p, di, tcv_ld_i32(src->p, si)); break;
    case 2: tcv_st_u16(dst->p, di, (uint16_t)tcv_ld_u16(src->p, si)); break;
    default: dst->p[di] = src->p[si];
    }
}

static inline void copy_elem(tc_view *dst, uint32_t di, const tc_view *src, uint32_t si) {
    if (dst->kind == src->kind) copy_same(dst, di, src, si);
    else if (dst->kind == TC_AK_F32) tcv_st_f32(dst->p, di, src->kind == TC_AK_F32 ? tcv_ld_f32(src->p, si) : (float)tcv_get(src, si));
    else tcv_put_int(dst, di, tcv_get(src, si));
}

static inline void zero_elem(tc_view *dst, uint32_t di) {
    switch (tcv_size(dst->kind)) {
    case 4: tcv_st_i32(dst->p, di, 0); break;
    case 2: tcv_st_u16(dst->p, di, 0); break;
    default: dst->p[di] = 0;
    }
}

static inline int row_base(int32_t m, uint32_t w, uint32_t limit, int narrow, uint64_t *base) {
    if (m < 0 || (uint32_t)m >= limit) return 0;
    *base = narrow ? (uint64_t)((uint32_t)m * w) : (uint64_t)(uint32_t)m * w;
    return 1;
}

uint32_t tc_sort_gather(tc_view *dst, const tc_view *src, const tc_view *idx, uint32_t w, int32_t mask) {
    const uint32_t n = idx->n < dst->n / w ? idx->n : dst->n / w;
    const int narrow = (uint64_t)src->n * w <= UINT32_MAX;
    for (uint32_t j = 0; j < n; j++) {
        uint64_t base = 0;
        const int row = row_base(tcv_get(idx, j) & mask, w, src->n, narrow, &base);
        for (uint32_t k = 0; k < w; k++) {
            const uint64_t at = base + k;
            if (!row || at >= src->n) zero_elem(dst, j * w + k);
            else copy_elem(dst, j * w + k, src, (uint32_t)at);
        }
    }
    tc_algo_units(TC_ALGO_GATHER_CALL + (uint64_t)n * (TC_ALGO_GATHER_INDEX + (uint64_t)w * TC_ALGO_GATHER_UNITS));
    return n;
}

uint32_t tc_sort_scatter(tc_view *dst, const tc_view *idx, const tc_view *src, uint32_t w, int32_t mask) {
    const uint32_t n = idx->n < src->n / w ? idx->n : src->n / w;
    const int narrow = (uint64_t)dst->n * w <= UINT32_MAX;
    for (uint32_t j = 0; j < n; j++) {
        uint64_t base = 0;
        if (!row_base(tcv_get(idx, j) & mask, w, dst->n, narrow, &base)) continue;
        for (uint32_t k = 0; k < w; k++) {
            const uint64_t at = base + k;
            if (at < dst->n) copy_elem(dst, (uint32_t)at, src, j * w + k);
        }
    }
    tc_algo_units(TC_ALGO_GATHER_CALL + (uint64_t)n * (TC_ALGO_GATHER_INDEX + (uint64_t)w * TC_ALGO_GATHER_UNITS));
    return n;
}

/* Range test lo <= (v[k] & mask) <= hi. Mask -1 compares the value itself. Other masks floor an f32 value first. A NaN never matches. */
typedef struct { double lo, hi; float flo, fhi; int32_t ilo, ihi; int exact_f32, int_ok; } range;

static range make_range(double lo, double hi) {
    range r = {lo, hi, (float)lo, (float)hi, 0, 0, 0, lo <= 2147483647.0 && hi >= -2147483648.0};
    r.exact_f32 = (double)r.flo == lo && (double)r.fhi == hi;
    r.ilo = !(lo > -2147483648.0) ? INT32_MIN : lo > 2147483647.0 ? INT32_MAX : ((int32_t)lo + ((double)(int32_t)lo < lo));
    r.ihi = hi < -2147483648.0 ? INT32_MIN : !(hi < 2147483647.0) ? INT32_MAX : ((int32_t)hi - ((double)(int32_t)hi > hi));
    return r;
}

static inline int in_range(const tc_view *v, uint32_t k, int32_t mask, const range *r) {
    if (v->kind == TC_AK_F32) {
        const float f = tcv_ld_f32(v->p, k);
        if (f != f) return 0;
        if (mask == -1) return r->exact_f32 ? f >= r->flo && f <= r->fhi : f >= r->lo && f <= r->hi;
    }
    const int32_t x = tcv_get(v, k) & mask;
    return r->int_ok && x >= r->ilo && x <= r->ihi;
}

uint32_t tc_sort_select(const tc_view *a, tc_view *out, double lo, double hi, int32_t mask, uint32_t i, uint32_t n) {
    uint32_t found = 0, scanned = 0;
    const range r = make_range(lo, hi);
    const uint32_t end = i >= a->n ? i : n > a->n - i ? a->n : i + n;
    for (uint32_t j = i; j < end && found < out->n; j++) {
        scanned++;
        if (in_range(a, j, mask, &r)) tcv_st_i32(out->p, found++, (int32_t)j);
    }
    tc_algo_units(TC_ALGO_SELECT_CALL + (uint64_t)scanned * TC_ALGO_SELECT_UNITS);
    return found;
}

uint32_t tc_sort_cull(tc_view *a, uint32_t n, uint32_t stride, uint32_t field, tc_view *oldidx, float lo, float hi) {
    uint32_t kept = 0;
    const range r = make_range(lo, hi);
    for (uint32_t j = 0; j < n; j++) {
        if (!in_range(a, j * stride + field, -1, &r)) continue;
        if (oldidx && kept < oldidx->n) tcv_st_i32(oldidx->p, kept, (int32_t)j);
        if (kept != j) {
            for (uint32_t k = 0; k < stride; k++) copy_elem(a, kept * stride + k, a, j * stride + k);
        }
        kept++;
    }
    memset(a->p + (size_t)kept * stride * tcv_size(a->kind), 0, (size_t)(n - kept) * stride * tcv_size(a->kind));
    tc_algo_units(TC_ALGO_CULL_CALL + (uint64_t)n * stride * TC_ALGO_CULL_UNITS);
    return kept;
}
