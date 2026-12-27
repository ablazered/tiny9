/* No fused multiply-add: every product is stored before it is added. A call whose two spans overlap sees its own writes. */
#include <math.h>
#include "algo.h"
#include "algo_cost.h"

static uint64_t per_element(const tc_span *a, uint32_t base) { return TC_ALGO_BULK_CALL + (uint64_t)a->n * (base + (a->v.kind == TC_AK_F32 ? 0 : TC_ALGO_BULK_INT_EXTRA)); }

void tc_bulk_add(tc_span a, tc_span b, float k) {
    uint32_t n = a.n < b.n ? a.n : b.n;
    for (uint32_t j = 0; j < n; j++) {
        uint32_t ia = a.i + j * a.step, ib = b.i + j * b.step;
        float t = k * tcv_rd(&b.v, ib);
        tcv_wr(&a.v, ia, tcv_rd(&a.v, ia) + t);
    }
    tc_algo_units(per_element(&a, TC_ALGO_BULK_UNITS));
}

void tc_bulk_mul(tc_span a, const tc_span *b, float k) {
    uint32_t n = b && b->n < a.n ? b->n : a.n;
    for (uint32_t j = 0; j < n; j++) {
        uint32_t ia = a.i + j * a.step;
        tcv_wr(&a.v, ia, tcv_rd(&a.v, ia) * (b ? tcv_rd(&b->v, b->i + j * b->step) : k));
    }
    tc_algo_units(per_element(&a, b ? TC_ALGO_BULK_UNITS : TC_ALGO_BULK_UNARY_UNITS));
}

void tc_bulk_clamp(tc_span a, float lo, float hi) {
    for (uint32_t j = 0; j < a.n; j++) {
        uint32_t ia = a.i + j * a.step;
        float x = tcv_rd(&a.v, ia);
        tcv_wr(&a.v, ia, x < lo ? lo : x > hi ? hi : x);
    }
    tc_algo_units(per_element(&a, TC_ALGO_BULK_UNARY_UNITS));
}

void tc_bulk_wrap(tc_span a, float lo, float hi) {
    float len = hi - lo;
    if (!(len > 0)) return;
    for (uint32_t j = 0; j < a.n; j++) {
        uint32_t ia = a.i + j * a.step;
        float x = tcv_rd(&a.v, ia);
        if (x >= lo && x < hi) continue;
        float turns = floorf((x - lo) / len), cut = turns * len;
        float y = x - cut;
        tcv_wr(&a.v, ia, y < hi ? y : lo);   /* Float rounding can give hi, which wraps to lo. */
    }
    tc_algo_units(per_element(&a, TC_ALGO_BULK_WRAP_UNITS));
}

void tc_bulk_lerp(tc_span a, tc_span b, float t) {
    uint32_t n = a.n < b.n ? a.n : b.n;
    for (uint32_t j = 0; j < n; j++) {
        uint32_t ia = a.i + j * a.step;
        float x = tcv_rd(&a.v, ia), d = tcv_rd(&b.v, b.i + j * b.step) - x, s = d * t;
        tcv_wr(&a.v, ia, x + s);
    }
    tc_algo_units(per_element(&a, TC_ALGO_BULK_UNITS));
}

void tc_vec_step(tc_view *px, tc_view *py, tc_view *vx, tc_view *vy, uint32_t n, float drag, float maxspeed) {
    uint32_t capped = 0;
    float keep = 1.0f - drag, cap2 = maxspeed * maxspeed;
    for (uint32_t j = 0; j < n; j++) {
        float ux = tcv_rd(vx, j), uy = tcv_rd(vy, j);
        if (drag != 0.0f) { ux = ux * keep; uy = uy * keep; }
        if (maxspeed > 0.0f) {
            float s2 = ux * ux + uy * uy;
            if (s2 > cap2) { float k = maxspeed / sqrtf(s2); ux = ux * k; uy = uy * k; capped++; }
        }
        if (drag != 0.0f || maxspeed > 0.0f) { tcv_wr(vx, j, ux); tcv_wr(vy, j, uy); ux = tcv_rd(vx, j); uy = tcv_rd(vy, j); }   /* Read the velocity back, so the body moves by the stored (converted) value. */
        tcv_wr(px, j, tcv_rd(px, j) + ux);
        tcv_wr(py, j, tcv_rd(py, j) + uy);
    }
    tc_algo_units(TC_ALGO_VEC_CALL + (uint64_t)n * (TC_ALGO_VEC_STEP_UNITS + (drag != 0.0f ? TC_ALGO_VEC_DRAG_UNITS : 0) + (maxspeed > 0.0f ? TC_ALGO_VEC_CAP_UNITS : 0)) + (uint64_t)capped * TC_ALGO_SQRT_UNITS);
}
