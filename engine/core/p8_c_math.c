/* WASM side of neighbors, array_op and sample. Array kinds: 0 u8, 1 i8, 2 u16, 3 i16, 4 i32, 5 f32. Lengths are in bytes. */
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

/* a holds the value v (f32). An empty a means "not 0". Returns the number of cells written, or -1. */
int p8_c_neighbors(const uint8_t *dst, int dl, int dkind, const uint8_t *src, int sl, int skind, int w, int r, int diag, const uint8_t *a, int al) {
    tc_view d, s;
    float f;
    tc_cell v;
    if (view_of(&d, dst, dl, dkind) || view_of(&s, src, sl, skind) || w < 1 || r < 1) return -1;
    f = arg_f(a, al, 0, 0.0f);
    v = (tc_cell){tcv_floor_i32(f), f};
    return tc_neighbors(&d, &s, w, r, al >= 4 ? &v : NULL, diag != 0);
}

/* op: 0 sqrt, 1 abs, 2 floor, 3 sin, 4 cos, 5 div, 6 min, 7 max, 8 atan2. If b is empty, the number args[0] is used instead of b. */
int p8_c_array_op(const uint8_t *a_, int al, int kind, int op, const uint8_t *b_, int bl, int bkind, const uint8_t *args, int argl, int i, int n, int step) {
    tc_view av, bv;
    if (view_of(&av, a_, al, kind) || op < 0 || op >= TC_OP_COUNT || step < 1 || i < 0) return -1;
    const uint32_t start = (uint32_t)i, fit = start >= av.n ? 0 : (av.n - start + (uint32_t)step - 1) / (uint32_t)step;
    const tc_span a = {av, start, n < 0 ? 0 : (uint32_t)n > fit ? fit : (uint32_t)n, (uint32_t)step};
    if (tc_op_binary(op) && bl > 0) {
        if (view_of(&bv, b_, bl, bkind)) return -1;
        const uint32_t bfit = start >= bv.n ? 0 : (bv.n - start + (uint32_t)step - 1) / (uint32_t)step;
        const tc_span b = {bv, start, bfit, (uint32_t)step};
        tc_bulk_op(a, op, &b, 0.0f);
    } else tc_bulk_op(a, op, NULL, arg_f(args, argl, 0, 0.0f));
    return (int)a.n;
}

int p8_c_sample(const uint8_t *grid, int gl, int kind, int w, const uint8_t *xs_, int xl, const uint8_t *ys_, int yl, const uint8_t *out_, int ol, int mode, int wrap) {
    tc_view g, xs, ys, out;
    if (view_of(&g, grid, gl, kind) || view_of(&xs, xs_, xl, TC_AK_F32) || view_of(&ys, ys_, yl, TC_AK_F32) || view_of(&out, out_, ol, TC_AK_F32)) return -1;
    if (w < 1 || (mode != TC_SAMPLE_BILINEAR && mode != TC_SAMPLE_NEAREST)) return -1;
    return (int)tc_sample_many(&g, w, &xs, &ys, &out, UINT32_MAX, mode, wrap);
}
