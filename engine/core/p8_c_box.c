/* WASM side of the box and grid calls. f32 arrays must be 4-byte aligned. Lengths are in bytes. -1 means an unusable argument. */
#include "p8_c.h"
#include "algo.h"

static int unaligned(const uint8_t *p) { return (uintptr_t)p & 3u; }

static tc_view f32_view(const uint8_t *p, int len) { return (tc_view){(uint8_t *)p, (uint32_t)len / 4, TC_AK_F32}; }

static int64_t whole(float f) {
    if (!(f == f)) return 0;
    if (f > 1e9f) return 1000000000;
    if (f < -1e9f) return -1000000000;
    int64_t t = (int64_t)f;
    return t - (f < (float)t);
}

static int boxes_of(const tc_view *v, int n, int mask, int stride, tc_box_list *b, uint32_t *fit) {
    if (stride < 4 || stride == 5) return -1;
    uint32_t need = stride >= 6 ? 6 : 4;
    *fit = v->n < need ? 0 : (v->n - need) / (uint32_t)stride + 1;
    *b = (tc_box_list){v, n < 0 ? 0 : (uint32_t)n < *fit ? (uint32_t)n : *fit, (uint32_t)stride, mask};
    return 0;
}

static int cells_of(const tc_view *g, int w, int cell, int mask, int oneway, int outside, tc_cellgrid *c) {
    if (w < 1 || cell < 1) return -1;
    *c = (tc_cellgrid){g, w, (int32_t)(g->n / (uint32_t)w), cell, mask, oneway, outside != 0};
    return 0;
}

/* args: gx, gy. res: x, y, hits. A mask of -1 skips the layer test. With an out length of 0, the hits are only counted. */
int p8_c_boxes_move(const uint8_t *boxes, int bl, int n, int i, const uint8_t *a, int al, int mask, int stride, const uint8_t *out, int ol, const uint8_t *res, int rl) {
    tc_view v = f32_view(boxes, bl);
    tc_box_list b;
    uint32_t fit;
    float g[2], pos[2], r[3];
    if (bl < 0 || ol < 0 || al < 8 || rl < 12 || unaligned(boxes) || unaligned(out) || unaligned(res) || boxes_of(&v, n, mask, stride, &b, &fit) || i < 0 || (uint32_t)i >= fit || b.n > TC_BOX_MAX) return -1;
    memcpy(g, a, 8);
    tc_box_hits h = {ol > 0 ? (float *)out : NULL, (uint32_t)ol / 4 / TC_HIT_W, 0, 0};
    tc_boxes_move(&b, (uint32_t)i, g[0], g[1], &h, pos);
    r[0] = pos[0]; r[1] = pos[1]; r[2] = (float)h.n;
    memcpy((uint8_t *)res, r, sizeof r);
    return 0;
}

/* args: x, y, w, h. */
int p8_c_box_query(const uint8_t *boxes, int bl, int n, const uint8_t *a, int al, int mask, int stride, const uint8_t *out, int ol) {
    tc_view v = f32_view(boxes, bl);
    tc_box_list b;
    uint32_t fit;
    float q[4];
    if (bl < 0 || ol < 0 || al < 16 || unaligned(boxes) || unaligned(out) || boxes_of(&v, n, mask, stride, &b, &fit)) return -1;
    memcpy(q, a, 16);
    tc_box_hits h = {ol > 0 ? (float *)out : NULL, (uint32_t)ol / 4 / TC_HIT_W, 0, 0};
    tc_box_query(&b, q[0], q[1], q[2], q[3], &h);
    return (int)h.n;
}

/* args: x, y (floored), bw, bh, dx, dy (truncated toward zero). res: x, y, hx, hy. A nonzero outside makes outer cells solid. */
int p8_c_gridmove(const uint8_t *grid, int gl, int w, const uint8_t *a, int al, int cell, int mask, int oneway, int outside, const uint8_t *res, int rl) {
    tc_view g = {(uint8_t *)grid, (uint32_t)gl, TC_AK_U8};
    tc_cellgrid c;
    float f[6], r[4];
    if (gl < 0 || al < 24 || rl < 16 || unaligned(res) || cells_of(&g, w, cell, mask, oneway, outside, &c)) return -1;
    memcpy(f, a, 24);
    tc_gridmove(&c, f, r);
    memcpy((uint8_t *)res, r, sizeof r);
    return 0;
}

/* args: x, y, bw, bh. res: count, cx, cy. */
int p8_c_gridbox(const uint8_t *grid, int gl, int w, const uint8_t *a, int al, int cell, int mask, int outside, const uint8_t *res, int rl) {
    tc_view g = {(uint8_t *)grid, (uint32_t)gl, TC_AK_U8};
    tc_cellgrid c;
    float f[4], r[3];
    int64_t cx, cy;
    if (gl < 0 || al < 16 || rl < 12 || unaligned(res) || cells_of(&g, w, cell, mask, 0, outside, &c)) return -1;
    memcpy(f, a, 16);
    r[0] = (float)tc_gridbox(&c, whole(f[0]), whole(f[1]), whole(f[2]), whole(f[3]), &cx, &cy);
    r[1] = (float)cx; r[2] = (float)cy;
    memcpy((uint8_t *)res, r, sizeof r);
    return 0;
}

/* args: bounce, friction. */
int p8_c_vec_collide(const uint8_t *px, int pxl, const uint8_t *py, int pyl, const uint8_t *vx, int vxl, const uint8_t *vy, int vyl, int n, const uint8_t *grid, int gl, int gw, int cell, int mask,
                     const uint8_t *a, int al) {
    tc_view p[4] = {f32_view(px, pxl), f32_view(py, pyl), f32_view(vx, vxl), f32_view(vy, vyl)}, g = {(uint8_t *)grid, (uint32_t)gl, TC_AK_U8};
    tc_cellgrid c;
    float f[2];
    uint32_t m = p[0].n;
    if (pxl < 0 || pyl < 0 || vxl < 0 || vyl < 0 || gl < 0 || al < 8 || unaligned(px) || unaligned(py) || unaligned(vx) || unaligned(vy) || cells_of(&g, gw, cell, mask, 0, 0, &c)) return -1;
    for (int k = 1; k < 4; k++) if (p[k].n < m) m = p[k].n;
    memcpy(f, a, 8);
    return (int)tc_vec_collide(&p[0], &p[1], &p[2], &p[3], n < 0 ? 0 : (uint32_t)n < m ? (uint32_t)n : m, &c, f[0], f[1]);
}
