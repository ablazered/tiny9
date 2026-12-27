/* cols_inl.h - the small functions terrain() and planet() call for every sample or ray, as static inline: on the Xtensa cores a call nests a register window and costs far more than the body
 * float32 only, no libm, the same bits on every target (include after #pragma STDC FP_CONTRACT OFF). */
#ifndef TC_COLS_INL_H
#define TC_COLS_INL_H
#include <math.h>
#include "cols.h"
#include "tc_state.h"

extern uint16_t tc_col_ptab[256][4];
extern int tc_col_pk;

/* Bit j of the result: row j of every 4 in column x is ink. A 1 bit in pat is paper. haze: 16 = none. */
static inline unsigned tc_col_ink(uint16_t pat, int x, int haze) {
    const int cx = x & 3;
    unsigned ink = 0;
    for (int j = 0; j < 4; j++) {
        int on = !((pat >> (15 - (j * 4 + cx))) & 1);
        if (haze < 16) on = on && tc_bayer4[j][cx] < haze;
        ink |= (unsigned)on << j;
    }
    return ink;
}

static inline int tc_col_haze(float zc, float haze0, float rhazen) {
    float k = (zc - haze0) * rhazen;
    return k <= 0.0f ? 16 : k >= 1.0f ? 0 : (int)(16.0f * (1.0f - k));
}

static inline uint16_t tc_col_pattern(const tc_cam *c, int mat, float lit, float bias) {
    if (lit <= 0.0f && c->v[CAM_NIGHT] >= 0.0f) return (uint16_t)c->v[CAM_NIGHT];
    float s = (1.0f - lit) * 4.0f + bias;
    int sh = s < 0.0f ? 0 : s >= 3.0f ? 3 : (int)s, m = mat - 1;
    m = m < 0 ? 0 : m >= tc_col_pk ? tc_col_pk - 1 : m;
    return tc_col_ptab[m][sh];
}

static inline float tc_col_rsqrt(float x) {
    union { float f; uint32_t u; } v = { x };
    v.u = 0x5f375a86u - (v.u >> 1);
    float h = 0.5f * x, y = v.f;
    y = y * (1.5f - h * y * y);
    return y * (1.5f - h * y * y);
}

/* 1 / x for x > 0 without the slow division on the S3. Relative error under 7e-6, same bits on every target. */
static inline float tc_col_rcp(float x) {
    union { float f; uint32_t u; } v = { x };
    v.u = 0x7EF311C3u - v.u;
    float y = v.f;
    y = y * (2.0f - x * y);
    return y * (2.0f - x * y);
}

/* Rough 1 / x, relative error under 1.5 %. Only for a step length, where smoothness matters more than accuracy. */
static inline float tc_col_rcp1(float x) {
    union { float f; uint32_t u; } v = { x };
    v.u = 0x7EF311C3u - v.u;
    return v.f * (2.0f - x * v.f);
}

static inline float tc_col_atan2(float y, float x) {
    float ax = fabsf(x), ay = fabsf(y), mx = ax > ay ? ax : ay, mn = ax > ay ? ay : ax;
    if (mx == 0.0f) return 0.0f;
    float a = mn / mx, s = a * a;
    float r = a * (0.9998660f + s * (-0.3302995f + s * (0.1801410f + s * (-0.0851330f + s * 0.0208351f))));
    if (ay > ax) r = 1.57079633f - r;
    if (x < 0.0f) r = 3.14159265f - r;
    return y < 0.0f ? -r : r;
}

static inline float tc_col_sin(float a) {
    a -= 6.28318531f * (float)(int)(a * 0.159154943f + (a < 0.0f ? -0.5f : 0.5f));
    if (a > 1.57079633f) a = 3.14159265f - a; else if (a < -1.57079633f) a = -3.14159265f - a;
    float s = a * a;
    return a * (1.0f + s * (-0.16666667f + s * (0.00833333f + s * (-0.000198412f + s * 2.7557e-6f))));
}

static inline float tc_col_sqrt(float x) { return x > 0.0f ? x * tc_col_rsqrt(x) : 0.0f; }

static inline float tc_col_asin(float x) {
    float a = x < 0.0f ? -x : x, r = 1.57079633f - tc_col_sqrt(1.0f - a) * (1.5707288f + a * (-0.2121144f + a * (0.0742610f - a * 0.0187293f)));
    return x < 0.0f ? -r : r;
}

#endif
