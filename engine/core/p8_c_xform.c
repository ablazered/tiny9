/* Lengths are in bytes, arrays are 4-byte aligned. Returns the number of points done (0 if n<0), or -1 on a bad argument. */
#include "p8_c.h"
#include "algo.h"

static int unaligned(const uint8_t *p) { return (uintptr_t)p & 3u; }

static int run(const uint8_t *src, int sl, const uint8_t *out, int ol, const uint8_t *a, int al, int nargs, int stride, float *f, tc_xform_pts *p) {
    if (stride < 2 || al < 4 * nargs || sl < 0 || ol < 0 || unaligned(src) || unaligned(out)) return -1;
    memcpy(f, a, (size_t)nargs * 4);
    *p = (tc_xform_pts){(const float *)src, (float *)out, (uint32_t)sl / 4, (uint32_t)ol / 4};
    return 0;
}

int p8_c_xform(const uint8_t *src, int sl, int n, const uint8_t *a, int al, const uint8_t *out, int ol, int stride) {
    float f[4];
    tc_xform_pts p;
    if (run(src, sl, out, ol, a, al, 4, stride, f, &p)) return -1;
    return (int)tc_xform(p, (uint32_t)(n < 0 ? 0 : n), (uint32_t)stride, &(tc_xform_args){f[0], f[1], f[2], f[3]});
}

/* args: the matrix m (9, row-major), tx, ty, tz */
int p8_c_xform3(const uint8_t *src, int sl, int n, const uint8_t *a, int al, const uint8_t *out, int ol) {
    float f[12];
    tc_xform_pts p;
    if (run(src, sl, out, ol, a, al, 12, 3, f, &p)) return -1;
    return (int)tc_xform3(p, (uint32_t)(n < 0 ? 0 : n), f);
}

int p8_c_xform_project(const uint8_t *src, int sl, int n, const uint8_t *a, int al, const uint8_t *out, int ol) {
    float f[4];
    tc_xform_pts p;
    if (run(src, sl, out, ol, a, al, 4, 3, f, &p)) return -1;
    return (int)tc_xform_project(p, (uint32_t)(n < 0 ? 0 : n), &(tc_xform_project_args){f[0], f[1], f[2], f[3]});
}
