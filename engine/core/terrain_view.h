/* State of one terrain() call, private to gfx_cols.c. Functions are static inline because calls are costly on Xtensa. float32 only, no libm. */
#ifndef TC_TERRAIN_VIEW_H
#define TC_TERRAIN_VIEW_H
#include <math.h>
#include <string.h>
#include "cols.h"
#include "cols_inl.h"

typedef struct { uint32_t cell; float shade; } lit_entry;   /* shade: 4 x (1 - cell light), the pattern index before the detail bias (4 or more: night) */
enum { LIT_CACHE = 512, MAX_SAMPLES = 4096, MIN_STEP_MM = 50 };

typedef struct {
    const tc_terrain_in *in; const tc_cam *c;
    float f, cx, cy, cell, inv_cell, camh, ys, yc, ts, tc, R, tmax, h0, damp, gtex, bscale;   /* gtex: detail texels per grid unit. bscale: shades per texel value. */
    int x0, x1, ytop, ybot, nearest, haze, ridge, detail;
    float ystep, half_inv_R;
    const uint8_t *det, *mat;
    int n, m;
    float night;
    const float *btab;
    int aligned, plain, mmask;
    float ftc, fts, rhazen, ybotf, hit_k, lo, rel; /* ftc, fts: focal x tilt cosine and sine. ybotf: last clip row. Ground of height h reaches that row at t = h x hit_k. lo: shortest step. */
    lit_entry *cache;
    uint32_t *units;
    uint16_t *solid;
} view;

/* Aligned heights are read directly because memcpy is slow on the S3. Unaligned heights (WASM memory) are read through memcpy. */
static inline void corners(const tc_terrain_in *in, size_t k, size_t n, int nearest, float *h00, float *h10, float *h01, float *h11) {
    const uint8_t *p = in->h.p;
    if (((uintptr_t)p & 3) == 0) {
        const float *f = (const float *)(const void *)p;
        *h00 = f[k];
        if (nearest) return;
        *h10 = f[k + 1]; *h01 = f[k + n]; *h11 = f[k + n + 1];
        return;
    }
    memcpy(h00, p + 4 * k, 4);
    if (nearest) return;
    memcpy(h10, p + 4 * (k + 1), 4); memcpy(h01, p + 4 * (k + n), 4); memcpy(h11, p + 4 * (k + n + 1), 4);
}

static inline int ifloor(float v) { int i = (int)v; return i - (v < (float)i); }
static inline int iceil(float v) { int i = (int)v; return i + (v > (float)i); }
static inline float shortest(const tc_cam *c) { return c->v[CAM_STEP] > MIN_STEP_MM * 0.001f ? c->v[CAM_STEP] : MIN_STEP_MM * 0.001f; }

static inline float height_at(const view *v, const float *hf, size_t k, size_t n, float fx, float fz) {
    float h00, h10, h01, h11;
    if (v->aligned) {
        h00 = hf[k];
        if (v->nearest) return h00;
        h10 = hf[k + 1]; h01 = hf[k + n]; h11 = hf[k + n + 1];
    } else {
        corners(v->in, k, n, v->nearest, &h00, &h10, &h01, &h11);
        if (v->nearest) return h00;
    }
    float a = h00 + (h10 - h00) * fx, b = h01 + (h11 - h01) * fx;
    return a + (b - a) * fz;
}

static float cell_shade(const view *v, size_t k, size_t n, int ix, int iz) {
    const tc_cam *c = v->c;
    float h00, h10, h01, h11;
    corners(v->in, k, n, v->nearest, &h00, &h10, &h01, &h11);
    if (v->nearest) h10 = h01 = h11 = h00;
    float Hx = 0.5f * ((h10 - h00) + (h11 - h01)) * v->inv_cell, Hz = 0.5f * ((h01 - h00) + (h11 - h10)) * v->inv_cell;
    if (v->R > 0.0f) { float iR = 2.0f * v->half_inv_R; Hx -= ((float)ix + 0.5f - c->v[CAM_EX]) * v->cell * iR; Hz -= ((float)iz + 0.5f - c->v[CAM_EZ]) * v->cell * iR; }
    float lit = (c->sun[2] - Hx * c->sun[0] - Hz * c->sun[1]) * tc_col_rsqrt(1.0f + Hx * Hx + Hz * Hz);
    return (1.0f - lit) * 4.0f;
}

static inline float detail_keep(float t, float tend, float rtend) {
    float k = (tend - t) * 2.0f * rtend;
    return k >= 1.0f ? 1.0f : k <= 0.0f ? 0.0f : k;
}

static inline uint16_t shade(const view *v, size_t k, int ix, int iz, float gx, float gz, float keep) {
    const size_t n = (size_t)v->n;
    uint32_t key = (uint32_t)k + 1u;                       /* 0 marks an empty entry */
    lit_entry *e = &v->cache[(key * 0x9E3779B1u) >> 23];
    if (e->cell != key) { e->cell = key; e->shade = cell_shade(v, k, n, ix, iz); }
    float s = e->shade;
    if (s >= 4.0f && v->night >= 0.0f) return (uint16_t)v->night;
    if (v->detail) {
        int u = (int)(gx * v->gtex), w = (int)(gz * v->gtex), m = v->m;
        if (v->mmask >= 0) { u &= v->mmask; w &= v->mmask; } else { u %= m; w %= m; }
        s += v->btab[v->det[(size_t)w * (size_t)m + (size_t)u]] * keep;
    }
    int sh = s < 0.0f ? 0 : s >= 3.0f ? 3 : (int)s, mat = v->mat[(size_t)(int)(gz + 0.5f) * n + (size_t)(int)(gx + 0.5f)] - 1;
    mat = mat < 0 ? 0 : mat >= tc_col_pk ? tc_col_pk - 1 : mat;
    return tc_col_ptab[mat][sh];
}

/* Step that moves the ground ystep rows, from CAM_STEP to max(CAM_STEP, t * CAM_REL). Below the screen: half the way to the bottom row. */
static inline float step_for(const view *v, float t, float ryp, float lasty) {
    float lo = v->lo, hi = v->rel * t, a = ryp < 0.0f ? -ryp : ryp, zc = t * v->tc - ryp * v->ts, N = ryp * v->tc + t * v->ts;
    float dt = a > 1e-3f ? v->ystep * zc * zc * tc_col_rcp1(v->f * a) : hi;
    if (hi < lo) hi = lo;
    if (lasty >= v->ybotf && ryp < 0.0f && -v->f * N > (v->ybotf - v->cy) * zc) {
        float hit = ryp * v->hit_k;
        if (hit > t) return 0.5f * (hit - t) > lo ? 0.5f * (hit - t) : lo;
    }
    return dt < lo ? lo : dt > hi ? hi : dt;
}
#endif
