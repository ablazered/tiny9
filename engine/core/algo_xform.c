/* No fused multiply-add, so the results are the same on every target. */
#pragma STDC FP_CONTRACT OFF
#include <math.h>
#include "algo.h"
#include "algo_cost.h"

static uint32_t fit(const tc_xform_pts *p, uint32_t n, uint32_t stride) {
    uint32_t a = p->src_len / stride, b = p->dst_len / stride;
    return n < a ? (n < b ? n : b) : (a < b ? a : b);
}

uint32_t tc_xform(tc_xform_pts p, uint32_t n, uint32_t stride, const tc_xform_args *t) {
    if (stride < 2) return 0;
    n = fit(&p, n, stride);
    const float s = tc_turn_sin(t->turns), c = tc_turn_cos(t->turns);
    for (uint32_t i = 0; i < n; i++) {
        const float *a = p.src + (size_t)i * stride;
        float *o = p.dst + (size_t)i * stride;
        const float x = a[0], y = a[1];
        if (o != a) for (uint32_t k = 2; k < stride; k++) o[k] = a[k];
        o[0] = (x * c - y * s) * t->scale + t->tx;
        o[1] = (x * s + y * c) * t->scale + t->ty;
    }
    tc_algo_units(TC_ALGO_XFORM_CALL + TC_LIB_SIN + (uint64_t)n * TC_ALGO_XFORM_UNITS);
    return n;
}

uint32_t tc_xform3(tc_xform_pts p, uint32_t n, const float m[12]) {
    n = fit(&p, n, 3);
    for (uint32_t i = 0; i < n; i++) {
        const float *a = p.src + (size_t)i * 3;
        float *o = p.dst + (size_t)i * 3;
        const float x = a[0], y = a[1], z = a[2];
        o[0] = m[0] * x + m[1] * y + m[2] * z + m[9];
        o[1] = m[3] * x + m[4] * y + m[5] * z + m[10];
        o[2] = m[6] * x + m[7] * y + m[8] * z + m[11];
    }
    tc_algo_units(TC_ALGO_XFORM_CALL + (uint64_t)n * TC_ALGO_XFORM3_UNITS);
    return n;
}

uint32_t tc_xform_project(tc_xform_pts p, uint32_t n, const tc_xform_project_args *c) {
    n = fit(&p, n, 3);
    for (uint32_t i = 0; i < n; i++) {
        const float *a = p.src + (size_t)i * 3;
        float *o = p.dst + (size_t)i * 3;
        const float x = a[0], y = a[1], z = a[2];
        if (z >= c->near && z > 0.0f) {
            o[0] = c->cx + c->focal * x / z;
            o[1] = c->cy + c->focal * y / z;
            o[2] = z;
        } else {
            o[0] = 0.0f; o[1] = 0.0f; o[2] = -1.0f;
        }
    }
    tc_algo_units(TC_ALGO_XFORM_CALL + (uint64_t)n * TC_ALGO_XFORM_PROJECT_UNITS);
    return n;
}
