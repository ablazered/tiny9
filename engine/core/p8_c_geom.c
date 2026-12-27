/* Buffers hold f32 values. Arguments follow the Lua order. Lengths are in bytes. -1 means that a buffer is too short. */
#include "p8_c.h"
#include "algo.h"

static int load(const uint8_t *a, int al, int n, float *f) { if (al < 4 * n) return -1; memcpy(f, a, (size_t)n * 4); return 0; }

int p8_c_rect_hit(const uint8_t *a, int al, const uint8_t *res, int rl) {
    float f[8], r[3];
    if (load(a, al, 8, f) || rl < 12) return -1;
    r[0] = (float)tc_rect_hit(f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7], &r[1], &r[2]);
    memcpy((uint8_t *)res, r, sizeof r);
    return (int)r[0];
}

int p8_c_circ_hit(const uint8_t *a, int al, const uint8_t *res, int rl) {
    float f[6], r[3];
    if (load(a, al, 6, f) || rl < 12) return -1;
    r[0] = (float)tc_circ_hit(f[0], f[1], f[2], f[3], f[4], f[5], &r[1], &r[2]);
    memcpy((uint8_t *)res, r, sizeof r);
    return (int)r[0];
}

int p8_c_circ_rect(const uint8_t *a, int al, const uint8_t *res, int rl) {
    float f[7], r[3];
    if (load(a, al, 7, f) || rl < 12) return -1;
    r[0] = (float)tc_circ_rect(f[0], f[1], f[2], f[3], f[4], f[5], f[6], &r[1], &r[2]);
    memcpy((uint8_t *)res, r, sizeof r);
    return (int)r[0];
}

int p8_c_seg_hit(const uint8_t *a, int al, const uint8_t *res, int rl) {
    float f[8], r[4];
    if (load(a, al, 8, f) || rl < 16) return -1;
    r[0] = (float)tc_geom_seg_hit(f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7], &r[1], &r[2], &r[3]);
    memcpy((uint8_t *)res, r, sizeof r);
    return (int)r[0];
}

/* pts holds n points as f32 x, y pairs. a holds x, y. */
int p8_c_in_poly(const uint8_t *pts, int pl, int n, const uint8_t *a, int al) {
    float f[2];
    if (load(a, al, 2, f)) return -1;
    int fit = pl / 8;
    n = n < 0 ? 0 : n > fit ? fit : n;
    tc_in_poly_charge((uint32_t)n);
    if (n < 3) return 0;
    float p[2], c[2];
    int inside = 0;
    memcpy(p, pts + 8 * (size_t)(n - 1), 8);
    for (int i = 0; i < n; i++) {
        memcpy(c, pts + 8 * (size_t)i, 8);
        inside ^= tc_poly_cross(f[0], f[1], p[0], p[1], c[0], c[1]);
        p[0] = c[0]; p[1] = c[1];
    }
    return inside;
}
