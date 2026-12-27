/* Array lengths are in bytes. kind: 0 u8, 1 i8, 2 u16, 3 i16, 4 i32, 5 f32. */
#include <math.h>
#include "p8_c.h"
#include "algo.h"

static int view_of(tc_view *v, const uint8_t *p, int len, int kind) {
    if (kind < TC_AK_U8 || kind > TC_AK_F32 || len < 0 || ((uintptr_t)p & (uintptr_t)(tcv_size(kind) - 1))) return -1;
    *v = (tc_view){(uint8_t *)p, (uint32_t)len / (uint32_t)tcv_size(kind), kind};
    return 0;
}

static float arg_f(const uint8_t *a, int al, int i, float dflt) {
    float f;
    if (al < 4 * (i + 1)) return dflt;
    memcpy(&f, a + 4 * i, 4);
    return f;
}

static uint32_t fit_count(int n, uint32_t fit) { return n < 0 ? 0 : (uint32_t)n > fit ? fit : (uint32_t)n; }

int p8_c_array_sort(const uint8_t *a_, int al, int kind, int key, int desc, int stride, int n) {
    tc_view a;
    if (view_of(&a, a_, al, kind) || stride < 1 || key < 0 || key >= stride) return -1;
    const uint32_t cnt = fit_count(n, a.n / (uint32_t)stride);
    tc_sort_run(&a, cnt, (uint32_t)stride, (uint32_t)key, desc != 0);
    return (int)cnt;
}

int p8_c_array_gather(const uint8_t *a_, int al, int kind, const uint8_t *src_, int sl, int skind, const uint8_t *idx_, int il, int ikind, int w, int mask) {
    tc_view a, src, idx;
    if (view_of(&a, a_, al, kind) || view_of(&src, src_, sl, skind) || view_of(&idx, idx_, il, ikind) || w < 1) return -1;
    return (int)tc_sort_gather(&a, &src, &idx, (uint32_t)w, mask);
}

int p8_c_array_scatter(const uint8_t *a_, int al, int kind, const uint8_t *idx_, int il, int ikind, const uint8_t *src_, int sl, int skind, int w, int mask) {
    tc_view a, src, idx;
    if (view_of(&a, a_, al, kind) || view_of(&src, src_, sl, skind) || view_of(&idx, idx_, il, ikind) || w < 1) return -1;
    return (int)tc_sort_scatter(&a, &idx, &src, (uint32_t)w, mask);
}

int p8_c_array_select(const uint8_t *a_, int al, int kind, const uint8_t *out_, int ol, const uint8_t *args, int argl, int mask, int i, int n) {
    tc_view a, out;
    if (view_of(&a, a_, al, kind) || view_of(&out, out_, ol, TC_AK_I32) || argl < 8) return -1;
    const uint32_t start = i < 0 || (uint32_t)i > a.n ? a.n : (uint32_t)i;
    return (int)tc_sort_select(&a, &out, arg_f(args, argl, 0, 0.0f), arg_f(args, argl, 1, 0.0f), mask, start, fit_count(n, a.n - start));
}

/* args: f32 lo, hi. An old array of length 0 means no old array. */
int p8_c_cull(const uint8_t *a_, int al, int kind, int n, int stride, int field, const uint8_t *old_, int ol, const uint8_t *args, int argl) {
    tc_view a, old;
    if (view_of(&a, a_, al, kind) || view_of(&old, old_, ol, TC_AK_I32) || stride < 1 || field < 0 || field >= stride) return -1;
    return (int)tc_sort_cull(&a, fit_count(n, a.n / (uint32_t)stride), (uint32_t)stride, (uint32_t)field, ol > 0 ? &old : NULL, arg_f(args, argl, 0, 1.0f), arg_f(args, argl, 1, INFINITY));
}
