#include <math.h>
#include <stdlib.h>
#include "run_host.h"
#include "algo.h"
#include "algo_cost.h"
#include "p8_c.h"

static uint32_t rng_state = 7;
static uint32_t rnd_u(uint32_t n) { rng_state = rng_state * 1664525u + 1013904223u; return (rng_state >> 8) % n; }

#define AL8 _Alignas(8)
static const int KINDS[6] = {TC_AK_U8, TC_AK_I8, TC_AK_U16, TC_AK_I16, TC_AK_I32, TC_AK_F32};

static void put(const tc_view *v, uint32_t i, int32_t x) { if (v->kind == TC_AK_F32) tcv_st_f32(v->p, i, (float)x); else { tc_view w = *v; tcv_put_int(&w, i, x); } }
static double val(const tc_view *v, uint32_t i) { return v->kind == TC_AK_F32 ? (double)tcv_ld_f32(v->p, i) : (double)tcv_get(v, i); }

typedef struct { const tc_view *v; uint32_t stride, key; int desc; } ref_t;

static int ref_before(const ref_t *r, uint32_t a, uint32_t b) {
    const double x = val(r->v, a * r->stride + r->key), y = val(r->v, b * r->stride + r->key);
    if (x != x) return 0;
    if (y != y) return 1;
    return r->desc ? x > y : x < y;
}

static void ref_order(const ref_t *r, uint32_t n, uint32_t *order) {
    for (uint32_t i = 0; i < n; i++) {
        uint32_t j = i;
        while (j > 0 && ref_before(r, i, order[j - 1])) { order[j] = order[j - 1]; j--; }
        order[j] = i;
    }
}

static void test_sort_core(void) {
    static const uint32_t SIZES[] = {0, 1, 2, 3, 19, 20, 21, 39, 40, 41, 99, 400, 1000};
    static const uint32_t STRIDES[] = {1, 2, 3, 5};
    AL8 static uint8_t data[4 * 1000 * 5], keep[4 * 1000 * 5], ref[4 * 1000 * 5];
    uint32_t order[1000];
    int runs = 0;
    for (int kd = 0; kd < 6; kd++) {
        const int kind = KINDS[kd], es = tcv_size(kind);
        for (unsigned si = 0; si < sizeof SIZES / sizeof *SIZES; si++) {
            for (unsigned sd = 0; sd < sizeof STRIDES / sizeof *STRIDES; sd++) {
                const uint32_t n = SIZES[si], stride = STRIDES[sd];
                if (n > 99 && (kd % 5 != 0 || stride == 5)) continue;
                for (int desc = 0; desc < 2; desc++) {
                    const uint32_t key = stride - 1 - (uint32_t)rnd_u(stride > 1 ? 2 : 1);
                    const uint32_t total = n * stride + (n % 3);
                    tc_view v = {data, total, kind};
                    for (uint32_t i = 0; i < total; i++) {
                        int32_t x = (int32_t)rnd_u(100) - (kind == TC_AK_U8 || kind == TC_AK_U16 ? 0 : 50);
                        if (i % stride == key) x = (int32_t)rnd_u(10) - (kind == TC_AK_U8 || kind == TC_AK_U16 ? 0 : 3);
                        put(&v, i, x);
                    }
                    if (kind == TC_AK_F32)
                        for (uint32_t i = 0; i < n; i++) {
                            const uint32_t at = i * stride + key, r = rnd_u(12);
                            if (r == 0) tcv_st_f32(data, at, nanf(""));
                            else if (r == 1) tcv_st_f32(data, at, -0.0f);
                            else if (r == 2) tcv_st_f32(data, at, 0.0f);
                        }
                    memcpy(keep, data, (size_t)total * es);
                    const ref_t rf = {&v, stride, key, desc};
                    ref_order(&rf, n, order);
                    memcpy(ref, data, (size_t)total * es);
                    for (uint32_t j = 0; j < n; j++) memcpy(ref + (size_t)j * stride * es, keep + (size_t)order[j] * stride * es, (size_t)stride * es);
                    tc_sort_run(&v, n, stride, key, desc);
                    if (memcmp(data, ref, (size_t)total * es)) printf("test_sort: kind %d n %u stride %u key %u desc %d differs from the stable reference\n", kind, n, stride, key, desc);
                    CHECK(!memcmp(data, ref, (size_t)total * es));
                    runs++;
                }
            }
        }
    }
    CHECK(runs > 500);
    uint8_t one[1] = {5};
    tc_view v = {one, 1, TC_AK_U8};
    tc_sort_run(&v, 1, 1, 0, 0);
    CHECK_EQ(one[0], 5);
}

static void test_sort_big(void) {
    static int32_t r[10000 * 2];
    for (int n = 4000; n <= 10000; n += 6000) {
        for (int i = 0; i < n; i++) { r[2 * i] = (int32_t)rnd_u(7); r[2 * i + 1] = i; }
        tc_view v = {(uint8_t *)r, (uint32_t)n * 2, TC_AK_I32};
        tc_sort_run(&v, (uint32_t)n, 2, 0, 0);
        int good = 1;
        for (int i = 1; i < n; i++) good &= r[2 * i - 2] < r[2 * i] || (r[2 * i - 2] == r[2 * i] && r[2 * i - 1] < r[2 * i + 1]);
        CHECK(good);
    }
}

static void test_gather_scatter_core(void) {
    for (int round = 0; round < 60; round++) {
        const int sk = KINDS[rnd_u(6)], dk = KINDS[rnd_u(6)], ik = KINDS[rnd_u(5)];
        const uint32_t w = 1 + rnd_u(3), ns = 5 + rnd_u(20), nd = 3 + rnd_u(20), ni = 1 + rnd_u(12);
        const int32_t mask = rnd_u(3) == 0 ? (int32_t)rnd_u(16) : -1;
        AL8 uint8_t sb[40 * 4], db[40 * 4], rb[40 * 4], ib[40 * 4];
        tc_view src = {sb, ns, sk}, dst = {db, nd, dk}, idx = {ib, ni, ik};
        for (uint32_t i = 0; i < ns; i++) { if (sk == TC_AK_F32) tcv_st_f32(sb, i, (float)rnd_u(300) * 0.75f - 40.5f); else put(&src, i, (int32_t)rnd_u(300)); }
        for (uint32_t i = 0; i < nd; i++) put(&dst, i, (int32_t)rnd_u(100));
        for (uint32_t i = 0; i < ni; i++) put(&idx, i, ik == TC_AK_U8 || ik == TC_AK_U16 ? (int32_t)rnd_u(30) : (int32_t)rnd_u(36) - 4);
        memcpy(rb, db, (size_t)nd * (size_t)tcv_size(dk));
        tc_view ref = {rb, nd, dk};
        const uint32_t n = ni < nd / w ? ni : nd / w;
        for (uint32_t j = 0; j < n; j++)
            for (uint32_t k = 0; k < w; k++) {
                const int64_t at = (int64_t)(tcv_get(&idx, j) & mask) * w + k;
                if (at < 0 || at >= (int64_t)ns) { put(&ref, j * w + k, 0); continue; }
                if (dk == TC_AK_F32) tcv_st_f32(rb, j * w + k, sk == TC_AK_F32 ? tcv_ld_f32(sb, (uint32_t)at) : (float)tcv_get(&src, (uint32_t)at));
                else put(&ref, j * w + k, tcv_get(&src, (uint32_t)at));   /* an f32 source is floored by tcv_get */
            }
        CHECK_EQ(tc_sort_gather(&dst, &src, &idx, w, mask), n);
        CHECK(!memcmp(db, rb, (size_t)nd * (size_t)tcv_size(dk)));
    }
    for (int round = 0; round < 60; round++) {
        const uint32_t w = 1 + rnd_u(3), nd = 4 + rnd_u(20), ni = 1 + rnd_u(12), ns = ni * w + rnd_u(3);
        const int32_t mask = rnd_u(3) == 0 ? 7 : -1;
        int32_t d[40], r[40], id[40], s[40];
        for (uint32_t i = 0; i < nd; i++) d[i] = r[i] = (int32_t)rnd_u(50);
        for (uint32_t i = 0; i < ni; i++) id[i] = (int32_t)rnd_u(24) - 3;
        for (uint32_t i = 0; i < ns; i++) s[i] = 100 + (int32_t)i;
        tc_view dst = {(uint8_t *)d, nd, TC_AK_I32}, idx = {(uint8_t *)id, ni, TC_AK_I32}, src = {(uint8_t *)s, ns, TC_AK_I32};
        const uint32_t n = ni < ns / w ? ni : ns / w;
        for (uint32_t j = 0; j < n; j++)
            for (uint32_t k = 0; k < w; k++) {
                const int64_t at = (int64_t)(id[j] & mask) * w + k;
                if (at >= 0 && at < (int64_t)nd) r[at] = s[j * w + k];
            }
        CHECK_EQ(tc_sort_scatter(&dst, &idx, &src, w, mask), n);
        CHECK(!memcmp(d, r, nd * 4));
    }
}

static void test_select_cull_core(void) {
    for (int round = 0; round < 100; round++) {
        const int kind = KINDS[rnd_u(6)];
        const uint32_t n = 1 + rnd_u(60), i0 = rnd_u(n + 3), cnt = rnd_u(70);
        AL8 uint8_t ab[64 * 4];
        int32_t outb[64];
        tc_view a = {ab, n, kind}, out = {(uint8_t *)outb, 1 + rnd_u(64), TC_AK_I32};
        for (uint32_t i = 0; i < n; i++) { if (kind == TC_AK_F32) tcv_st_f32(ab, i, (float)((int)rnd_u(40) - 10) * 0.5f); else put(&a, i, (int32_t)rnd_u(40) - (kind == TC_AK_U8 || kind == TC_AK_U16 ? 0 : 10)); }
        const double lo = (double)((int)rnd_u(20)) - 5, hi = lo + rnd_u(12);
        const int32_t mask = rnd_u(3) == 0 ? 6 : -1;
        uint32_t want = 0, want_idx[64];
        for (uint32_t j = i0; j < i0 + cnt && j < n && want < out.n; j++) {
            double x = val(&a, j);
            if (mask != -1) x = (double)(tcv_get(&a, j) & mask);
            if (x >= lo && x <= hi) want_idx[want++] = j;
        }
        CHECK_EQ(tc_sort_select(&a, &out, lo, hi, mask, i0 > n ? n : i0, cnt), want);
        for (uint32_t k = 0; k < want; k++) CHECK_EQ(outb[k], want_idx[k]);
    }
    for (int round = 0; round < 100; round++) {
        const int kind = KINDS[rnd_u(6)];
        const uint32_t stride = 1 + rnd_u(4), n = rnd_u(30), field = rnd_u(stride), total = n * stride + rnd_u(3);
        AL8 uint8_t ab[40 * 4 * 4], rb[40 * 4 * 4];
        int32_t oi[40], roi[40];
        tc_view a = {ab, total, kind}, old = {(uint8_t *)oi, rnd_u(n + 2), TC_AK_I32};
        for (uint32_t i = 0; i < total; i++) { if (kind == TC_AK_F32) tcv_st_f32(ab, i, (float)((int)rnd_u(5)) * 0.5f); else put(&a, i, (int32_t)rnd_u(4)); }
        memcpy(rb, ab, (size_t)total * (size_t)tcv_size(kind));
        uint32_t kept = 0;
        for (uint32_t j = 0; j < n; j++) {
            if (!(val(&a, j * stride + field) >= 1)) continue;
            if (kept < old.n) roi[kept] = (int32_t)j;
            for (uint32_t k = 0; k < stride; k++) memcpy(rb + (size_t)(kept * stride + k) * tcv_size(kind), ab + (size_t)(j * stride + k) * tcv_size(kind), (size_t)tcv_size(kind));
            kept++;
        }
        memset(rb + (size_t)kept * stride * tcv_size(kind), 0, (size_t)(n - kept) * stride * tcv_size(kind));
        CHECK_EQ(tc_sort_cull(&a, n, stride, field, &old, 1.0f, INFINITY), kept);
        CHECK(!memcmp(ab, rb, (size_t)total * (size_t)tcv_size(kind)));
        for (uint32_t k = 0; k < kept && k < old.n; k++) CHECK_EQ(oi[k], roi[k]);
    }
}

static void test_wasm_entries(void) {
    AL8 uint8_t a[16] = {5, 3, 9, 1, 7, 2, 8, 4, 0, 0, 0, 0, 0, 0, 0, 0};
    CHECK_EQ(p8_c_array_sort(a, 8, TC_AK_U8, 0, 0, 1, -1), 0);
    CHECK(a[0] == 5 && a[1] == 3);
    CHECK_EQ(p8_c_array_sort(a, 8, TC_AK_U8, 0, 0, 1, INT32_MAX), 8);
    CHECK(a[0] == 1 && a[1] == 2 && a[7] == 9);
    CHECK_EQ(p8_c_array_sort(a, 8, TC_AK_U8, 0, 1, 1, 4), 4);
    CHECK(a[0] == 4 && a[3] == 1);
    CHECK_EQ(p8_c_array_sort(a, 8, TC_AK_U8, 1, 0, 1, -1), -1);
    CHECK_EQ(p8_c_array_sort(a, 8, TC_AK_U8, 0, 0, 0, -1), -1);
    CHECK_EQ(p8_c_array_sort(a, 8, 9, 0, 0, 1, -1), -1);
    CHECK_EQ(p8_c_array_sort(a + 1, 8, TC_AK_I32, 0, 0, 1, -1), -1);
    CHECK_EQ(p8_c_array_sort(a, 8, TC_AK_U8, 0, 0, 3, 100), 2);
    int32_t idx[4] = {2, 0, 7, 1};
    uint8_t src[4] = {10, 20, 30, 40}, dst[4] = {1, 1, 1, 1};
    CHECK_EQ(p8_c_array_gather(dst, 4, TC_AK_U8, src, 4, TC_AK_U8, (uint8_t *)idx, 16, TC_AK_I32, 1, -1), 4);
    CHECK(dst[0] == 30 && dst[1] == 10 && dst[2] == 0 && dst[3] == 20);
    CHECK_EQ(p8_c_array_gather(dst, 4, TC_AK_U8, src, 4, TC_AK_U8, (uint8_t *)idx, 16, TC_AK_I32, 0, -1), -1);
    uint8_t d2[4] = {0, 0, 0, 0};
    CHECK_EQ(p8_c_array_scatter(d2, 4, TC_AK_U8, (uint8_t *)idx, 16, TC_AK_I32, src, 4, TC_AK_U8, 1, -1), 4);
    CHECK(d2[2] == 10 && d2[0] == 20 && d2[1] == 40 && d2[3] == 0);
    float lh[2] = {2, 8};
    int32_t out[3] = {-1, -1, -1};
    uint8_t v[6] = {1, 3, 9, 2, 8, 20};
    CHECK_EQ(p8_c_array_select(v, 6, TC_AK_U8, (uint8_t *)out, 12, (uint8_t *)lh, 8, -1, 0, -1), 0);
    CHECK_EQ(p8_c_array_select(v, 6, TC_AK_U8, (uint8_t *)out, 12, (uint8_t *)lh, 8, -1, 0, INT32_MAX), 3);
    CHECK(out[0] == 1 && out[1] == 3 && out[2] == 4);
    CHECK_EQ(p8_c_array_select(v, 6, TC_AK_U8, (uint8_t *)out, 12, (uint8_t *)lh, 4, -1, 0, -1), -1);
    CHECK_EQ(p8_c_array_select(v, 6, TC_AK_U8, (uint8_t *)out, 10, (uint8_t *)lh, 8, -1, 0, INT32_MAX), 2);
    CHECK_EQ(p8_c_array_select(v, 6, TC_AK_U8, (uint8_t *)out, 12, (uint8_t *)lh, 8, -1, 2, 2), 1);
    uint8_t pool[6] = {1, 5, 0, 6, 1, 7};
    int32_t old[3];
    CHECK_EQ(p8_c_cull(pool, 6, TC_AK_U8, 3, 2, 0, (uint8_t *)old, 12, NULL, 0), 2);
    CHECK(pool[0] == 1 && pool[1] == 5 && pool[2] == 1 && pool[3] == 7 && pool[4] == 0 && pool[5] == 0 && old[0] == 0 && old[1] == 2);
    CHECK_EQ(p8_c_cull(pool, 6, TC_AK_U8, 3, 2, 2, NULL, 0, NULL, 0), -1);
    CHECK_EQ(p8_c_cull(pool, 6, TC_AK_U8, 3, 0, 0, NULL, 0, NULL, 0), -1);
    float limits[2] = {5, 5};
    uint8_t p2[3] = {4, 5, 6};
    CHECK_EQ(p8_c_cull(p2, 3, TC_AK_U8, -1, 1, 0, NULL, 0, (uint8_t *)limits, 8), 0);
    CHECK(p2[0] == 4 && p2[1] == 5 && p2[2] == 6);
    CHECK_EQ(p8_c_cull(p2, 3, TC_AK_U8, INT32_MAX, 1, 0, NULL, 0, (uint8_t *)limits, 8), 1);
    CHECK(p2[0] == 5 && p2[1] == 0 && p2[2] == 0);
}

static void test_lua(void) {
    uint32_t n;
    const char *src = (const char *)slurp("tests/sort_checks.lua", &n);
    run(src);
    if (tc_run_error()) printf("test_sort: %s\n", tc_run_error());
    CHECK(tc_run_error() == NULL);
    step(0, 2);
    CHECK(tc_run_error() == NULL);
    CHECK_EQ((int)slot(1), 1);
    printf("test_sort: %d checks of tests/sort_checks.lua passed\n", (int)slot(0));
    CHECK((int)slot(0) > 100);
}

static long call_units(const char *setup, const char *call) {
    char src[1200];
    snprintf(src, sizeof src, "%s\nfunction _update() %s end function _draw() end", setup, call);
    run(src);
    CHECK(tc_run_error() == NULL);
    step(0, 3);
    return (long)tc_chip_frame_counts().pixels;
}

static long ceil_log2_l(long n) { long l = 0; while ((1L << l) < n) l++; return l; }

static void test_cost(void) {
    static const int sizes[2] = {99, 400};
    for (int s = 0; s < 2; s++) {
        const long n = sizes[s];
        char setup[400];
        snprintf(setup, sizeof setup, "local N = %ld local a, r, idx, o = array(N * 3, 'i32'), array(N, 'u8'), array(N, 'i32'), array(N, 'i32') srand(3) for i = 0, N * 3 - 1 do a[i] = rnd(1000) end for i = 0, N - 1 do r[i] = rnd(200) idx[i] = rnd(N) end", n);
        const long base = call_units(setup, "");
        CHECK_EQ(call_units(setup, "r:sort()") - base, n * ceil_log2_l(n) * TC_ALGO_SORT_LOG2 + n * TC_ALGO_SORT_MOVE);
        CHECK_EQ(call_units(setup, "a:sort(1, true, 3)") - base, n * ceil_log2_l(n) * TC_ALGO_SORT_LOG2 + n * 3 * TC_ALGO_SORT_MOVE);
        CHECK_EQ(call_units(setup, "o:gather(r, idx)") - base, TC_ALGO_GATHER_CALL + n * (TC_ALGO_GATHER_INDEX + TC_ALGO_GATHER_UNITS));
        CHECK_EQ(call_units(setup, "a:gather(a, idx, 3)") - base, TC_ALGO_GATHER_CALL + n * (TC_ALGO_GATHER_INDEX + 3 * TC_ALGO_GATHER_UNITS));
        CHECK_EQ(call_units(setup, "o:scatter(idx, r)") - base, TC_ALGO_GATHER_CALL + n * (TC_ALGO_GATHER_INDEX + TC_ALGO_GATHER_UNITS));
        CHECK_EQ(call_units(setup, "r:select(o, 10, 20)") - base, TC_ALGO_SELECT_CALL + n * TC_ALGO_SELECT_UNITS);
        CHECK_EQ(call_units(setup, "r:select(o, 0, 255, -1, 0, 10)") - base, TC_ALGO_SELECT_CALL + 10 * TC_ALGO_SELECT_UNITS);
        CHECK_EQ(call_units(setup, "cull(a, N, 3, 0)") - base, TC_ALGO_CULL_CALL + n * 3 * TC_ALGO_CULL_UNITS);
        CHECK_EQ(call_units(setup, "cull(r, N, 1, 0, o)") - base, TC_ALGO_CULL_CALL + n * TC_ALGO_CULL_UNITS);
    }
    CHECK_EQ(call_units("local a = array(1, 'u8')", "a:sort()") - call_units("local a = array(1, 'u8')", ""), TC_ALGO_SORT_MOVE);
    const long units99 = 99 * ceil_log2_l(99) * TC_ALGO_SORT_LOG2 + 99 * TC_ALGO_SORT_MOVE;
    CHECK(units99 * 4 <= 500000);
    printf("sort cost: a:sort of 99 records %ld units (%ld us), of 400 %ld units, gather %d units an element, select %d a cell, cull %d + %d an element\n", units99, units99 * 4 / 1000,
           400 * ceil_log2_l(400) * (long)TC_ALGO_SORT_LOG2 + 400L * TC_ALGO_SORT_MOVE, TC_ALGO_GATHER_UNITS, TC_ALGO_MATCH_UNITS, TC_ALGO_CULL_CALL, TC_ALGO_CULL_UNITS);
}

void test_sort(void) {
    test_sort_core();
    test_sort_big();
    test_gather_scatter_core();
    test_select_cull_core();
    test_wasm_entries();
    test_lua();
    test_cost();
}
