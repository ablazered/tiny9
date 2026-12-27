/* Algorithms on typed views of array() memory. Results are identical on every target: integer math or float32 with no fused multiply-add. */
#ifndef TC_ALGO_H
#define TC_ALGO_H
#include <stdint.h>
#include <string.h>

enum { TC_AK_U8, TC_AK_I8, TC_AK_U16, TC_AK_I16, TC_AK_I32, TC_AK_F32 };   /* Element kinds of array(), in the same order as in lua_array.c. */

typedef struct { uint8_t *p; uint32_t n; int kind; } tc_view;
typedef struct { int32_t i; float f; } tc_cell;                  /* A value as integer and float. For f32, i is the floor of f. For integer kinds, f equals i. */

/* Array data is aligned to its element size, so elements are accessed through a typed pointer. memcpy on an unknown alignment is a library call on Xtensa. */
#define TCV_AL(p, bytes) __builtin_assume_aligned((p), (bytes))
static inline float tcv_ld_f32(const uint8_t *p, uint32_t i) { return ((const float *)TCV_AL(p, 4))[i]; }
static inline int32_t tcv_ld_i32(const uint8_t *p, uint32_t i) { return ((const int32_t *)TCV_AL(p, 4))[i]; }
static inline int32_t tcv_ld_i16(const uint8_t *p, uint32_t i) { return ((const int16_t *)TCV_AL(p, 2))[i]; }
static inline int32_t tcv_ld_u16(const uint8_t *p, uint32_t i) { return ((const uint16_t *)TCV_AL(p, 2))[i]; }
static inline void tcv_st_f32(uint8_t *p, uint32_t i, float f) { ((float *)TCV_AL(p, 4))[i] = f; }
static inline void tcv_st_i32(uint8_t *p, uint32_t i, int32_t x) { ((int32_t *)TCV_AL(p, 4))[i] = x; }
static inline void tcv_st_u16(uint8_t *p, uint32_t i, uint16_t x) { ((uint16_t *)TCV_AL(p, 2))[i] = x; }

static inline int tcv_size(int kind) { return kind <= TC_AK_I8 ? 1 : kind <= TC_AK_I16 ? 2 : 4; }

static inline int32_t tcv_get(const tc_view *v, uint32_t i) {
    const uint8_t *p = v->p;
    switch (v->kind) {
    case TC_AK_U8: return p[i];
    case TC_AK_I8: return (int8_t)p[i];
    case TC_AK_U16: return tcv_ld_u16(p, i);
    case TC_AK_I16: return tcv_ld_i16(p, i);
    case TC_AK_I32: return tcv_ld_i32(p, i);
    default: {
        const float f = tcv_ld_f32(p, i);
        if (!(f > -2147483648.0f)) return f != f ? 0 : INT32_MIN;
        if (f >= 2147483648.0f) return INT32_MAX;
        int32_t t = (int32_t)f;
        return (float)t > f ? t - 1 : t;
    }
    }
}

static inline int tcv_nonzero(const tc_view *v, uint32_t i) {
    if (v->kind == TC_AK_U8) return v->p[i] != 0;
    if (v->kind == TC_AK_F32) return tcv_ld_f32(v->p, i) != 0.0f;
    return tcv_get(v, i) != 0;
}

static inline void tcv_encode(int kind, const tc_cell *c, uint8_t out[4]) {
    switch (kind) {
    case TC_AK_U8: case TC_AK_I8: out[0] = (uint8_t)c->i; break;
    case TC_AK_U16: case TC_AK_I16: tcv_st_u16(out, 0, (uint16_t)c->i); break;
    case TC_AK_I32: tcv_st_i32(out, 0, c->i); break;
    default: tcv_st_f32(out, 0, c->f); break;
    }
}

static inline void tcv_put_int(tc_view *v, uint32_t i, int32_t x) {
    tc_cell c = {x, (float)x};
    tcv_encode(v->kind, &c, v->p + (size_t)tcv_size(v->kind) * i);
}

/* In the birth and survive masks of a rule, bit k means k live neighbors (k = 0..8). */
int tc_life_rule(const char *text, uint16_t *birth, uint16_t *survive);
int tc_life_step(const tc_view *src, tc_view *dst, int w, int h, uint16_t birth, uint16_t survive, int wrap);
int tc_life_step_sheet(int src, int dst, uint16_t birth, uint16_t survive, int wrap);   /* Works on sheets (ink = live). Returns -1 when a sheet is unusable. */

/* noise.c is p5.js noise() in Q16 integers. */
void tc_noise_reset(void);
void tc_noise_seed(uint32_t seed);
void tc_noise_detail(int octaves, int64_t falloff_q16);
int tc_noise_q16(int64_t x, int64_t y, int64_t z, uint32_t *out);   /* x, y, z: non-negative Q16 cells. *out: noise * 65536 (0..65536). Returns -1 on a chip without PSRAM when no memory is left for the table. */

/* grid.c: searches on a w * (n / w) grid. A nonzero grid cell blocks. Cells are numbered y * w + x. */
int tc_flood(tc_view *a, int w, int x, int y, const tc_cell *v, int diag, int32_t *stack);   /* Returns the number of changed cells. stack has w * h entries. */
int tc_distmap(tc_view *out, const tc_view *grid, const tc_view *cost, int w, int tx, int ty, int diag, int32_t *scratch);   /* Returns the number of reached cells. scratch has 4 * w * h entries. */
int tc_astar(const tc_view *grid, const tc_view *cost, int w, int sx, int sy, int gx, int gy, int diag, int32_t *scratch);   /* Returns the path length in cells, or 0. The path (start to goal) is at scratch + 3 * w * h. scratch has 4 * w * h entries. */

typedef struct { float dist, u; int cx, cy, side; } tc_ray_hit;
int tc_raycast(const tc_view *grid, int w, float x, float y, float dx, float dy, float maxd, tc_ray_hit *hit);
enum { TC_FOV_MAX_RADIUS = 64 };
int tc_fov(const tc_view *opaque, tc_view *out, int w, int ox, int oy, int radius);   /* Returns the number of visible cells. out is 1 at visible cells and 0 elsewhere. */

typedef struct { tc_view v; uint32_t i, n, step; } tc_span;
void tc_bulk_add(tc_span a, tc_span b, float k);                 /* a += k * b, over min(a.n, b.n) elements */
void tc_bulk_mul(tc_span a, const tc_span *b, float k);          /* a *= b (b NULL: a *= k) */
void tc_bulk_clamp(tc_span a, float lo, float hi);
void tc_bulk_wrap(tc_span a, float lo, float hi);                /* into [lo, hi) */
void tc_bulk_lerp(tc_span a, tc_span b, float t);
void tc_vec_step(tc_view *px, tc_view *py, tc_view *vx, tc_view *vy, uint32_t n, float drag, float maxspeed);   /* v *= 1 - drag, then v is limited to maxspeed (when maxspeed > 0), then p += v. */

typedef struct { float x, y, w, h; } tc_box;
enum { TC_OVERLAP_MAX_PAIRS = 4096 };
/* Sorted pairs (a << 32) | (b - split). split < 0: all i < j, else [0, split) against [split, n). NULL out only counts. Returns the count (<= max). */
uint32_t tc_overlaps(const tc_box *r, uint32_t n, int64_t split, uint64_t *out, uint32_t max, void *scratch);
size_t tc_overlaps_scratch(uint32_t n);
/* Segment: x0,y0,x1,y1 (SEG_DELTA: x0,y0,dx,dy). Circle: x,y,r. Hit t is in [0,1], 0 for a start inside. Hits are ordered by segment, nearest only unless SEG_ALL. */
enum { TC_SEG_ALL = 1, TC_SEG_DELTA = 2 };
typedef struct { uint32_t seg, circle; float t; } tc_seg_hit;
size_t tc_segs_circles_scratch(uint32_t nc);
/* order: NULL, or nc + 1 numbers kept between calls (zeroed at first) to speed up sorting. Returns the hit count (<= cap). *full is set when cap stops hits. */
uint32_t tc_segs_circles(const tc_view *segs, uint32_t ns, uint32_t sstride, const tc_view *circles, uint32_t nc, uint32_t cstride, int mode, tc_seg_hit *out, uint32_t cap, void *scratch, int *full, uint32_t *order);

/* A contact test returns 1 on a hit and writes the push of the first shape out of the second (0, 0 without a hit). Touching is not overlap, an empty shape overlaps nothing, NaN gives no hit. */
float tc_turn_sin(float turns);                                                 /* The engine's sin(turns) is inverted: sin(0.25) = -1. */
float tc_turn_cos(float turns);
float tc_turn_atan2(float dx, float dy);                                        /* The engine's atan2. Returns turns in [0, 1), y down. */
void tc_turn_cs(float turns, float *c, float *s);
void tc_rot(float x, float y, float turns, float *ox, float *oy);               /* counter-clockwise on the screen (y down): (1, 0) by a quarter turn is (0, -1) */
void tc_polar(float len, float turns, float *ox, float *oy);
float tc_hypot(float x, float y);
float tc_dist2(float x0, float y0, float x1, float y1);
void tc_unit(float x, float y, float *ox, float *oy);                           /* 0, 0 for a zero or non-finite vector */
float tc_approach(float v, float target, float step);
float tc_round(float x, float step);
int tc_intercept(float dx, float dy, float vx, float vy, float speed, float *t);   /* t: the smallest time >= 0 at which a shot meets the target. Returns 0 when there is no such time. */
int tc_rect_hit(float ax, float ay, float aw, float ah, float bx, float by, float bw, float bh, float *px, float *py);   /* px, py: the push of a along the axis of smaller penetration. On a tie, the axis is x and the direction is +. */
int tc_circ_hit(float ax, float ay, float ar, float bx, float by, float br, float *px, float *py);                        /* The push is along the line of centers, or along +x for concentric circles. */
int tc_circ_rect(float cx, float cy, float r, float bx, float by, float bw, float bh, float *px, float *py);
int tc_geom_seg_hit(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3, float *x, float *y, float *t);   /* Segments include their end points. Parallel segments give no hit. */
int tc_poly_cross(float x, float y, float ax, float ay, float bx, float by);   /* Returns 1 when the edge a-b crosses the ray from (x, y) toward +x. */
void tc_in_poly_charge(uint32_t n);
/* Records of f32 points. src and dst may be the same array. Lengths count floats. n is limited to the records that fit whole in both arrays. */
typedef struct { const float *src; float *dst; uint32_t src_len, dst_len; } tc_xform_pts;
typedef struct { float turns, scale, tx, ty; } tc_xform_args;
typedef struct { float focal, cx, cy, near; } tc_xform_project_args;
uint32_t tc_xform(tc_xform_pts p, uint32_t n, uint32_t stride, const tc_xform_args *t);   /* Rotates (x, y) by `turns` as tc_rot does, scales, then adds (tx, ty). Other fields are copied. Returns the number of records done. */
uint32_t tc_xform3(tc_xform_pts p, uint32_t n, const float m[12]);                         /* m: 3 x 3 row-major, then tx, ty, tz */
uint32_t tc_xform_project(tc_xform_pts p, uint32_t n, const tc_xform_project_args *c);                 /* Output: (sx, sy, depth). A point with z below near gives (0, 0, -1). */
void tc_sort_run(tc_view *a, uint32_t n, uint32_t stride, uint32_t key, int desc);   /* Stable in-place sort of the first n records by element key (key < stride, n * stride <= a->n). NaN is last in both directions. */
/* dst record j = src record (idx[j] & mask), w elements each. A position outside src gives 0. Returns the number of records written. */
uint32_t tc_sort_gather(tc_view *dst, const tc_view *src, const tc_view *idx, uint32_t w, int32_t mask);
/* dst record (idx[j] & mask) = src record j, w elements each. The last write wins. Writes outside dst are dropped. Returns the records read. */
uint32_t tc_sort_scatter(tc_view *dst, const tc_view *idx, const tc_view *src, uint32_t w, int32_t mask);
/* out (i32) gets the j in [i, i + n) with lo <= (a[j] & mask) <= hi (mask -1: the value itself) until out is full. Returns the count. */
uint32_t tc_sort_select(const tc_view *a, tc_view *out, double lo, double hi, int32_t mask, uint32_t i, uint32_t n);
/* Records with field in [lo, hi] move to the front in order, the rest are zeroed. oldidx (may be NULL) gets old indices. Returns the kept count. */
uint32_t tc_sort_cull(tc_view *a, uint32_t n, uint32_t stride, uint32_t field, tc_view *oldidx, float lo, float hi);
/* A store to an integer kind floors the float, then wraps like a C cast. */
static inline float tcv_rd(const tc_view *v, uint32_t i) { return v->kind == TC_AK_F32 ? tcv_ld_f32(v->p, i) : (float)tcv_get(v, i); }
static inline int32_t tcv_floor_i32(float f) {
    if (!(f > -2147483648.0f)) return f != f ? 0 : INT32_MIN;
    if (f >= 2147483648.0f) return INT32_MAX;
    int32_t t = (int32_t)f;
    return (float)t > f ? t - 1 : t;
}
static inline void tcv_wr(tc_view *v, uint32_t i, float f) {
    if (v->kind == TC_AK_F32) { tcv_st_f32(v->p, i, f); return; }
    tc_cell c = {tcv_floor_i32(f), f};
    tcv_encode(v->kind, &c, v->p + (size_t)tcv_size(v->kind) * i);
}

/* dst[i] = count of cells equal to v (NULL: not 0) in the (2r+1)^2 window without the center (diag 0: arms only). -1 if dst and src overlap. */
int tc_neighbors(tc_view *dst, const tc_view *src, int w, int r, const tc_cell *v, int diag);
/* a[j] = f(a[j], b[j]) (b NULL: k). sqrt of x <= 0 is 0. Angles are in turns: sin(0.25) = -1, atan2(dx, dy) with atan2(0, -1) = 0.25. */
enum { TC_OP_SQRT, TC_OP_ABS, TC_OP_FLOOR, TC_OP_SIN, TC_OP_COS, TC_OP_DIV, TC_OP_MIN, TC_OP_MAX, TC_OP_ATAN2, TC_OP_COUNT };
int tc_op_by_name(const char *name);
int tc_op_binary(int op);
void tc_bulk_op(tc_span a, int op, const tc_span *b, float k);
/* Cell (cx, cy) has its center at (cx + 0.5, cy + 0.5). Outside the grid the edge repeats, or the grid wraps (wrap bits). NaN gives 0. */
enum { TC_SAMPLE_BILINEAR = 0, TC_SAMPLE_NEAREST = 1, TC_SAMPLE_WRAP_X = 1, TC_SAMPLE_WRAP_Y = 2 };
float tc_sample(const tc_view *g, int w, float x, float y, int mode, int wrap);
uint32_t tc_sample_many(const tc_view *g, int w, const tc_view *xs, const tc_view *ys, tc_view *out, uint32_t n, int mode, int wrap);
/* A box is x, y, w, h (top left, y down), type at offset 4, layer at 5. w <= 0 or h <= 0 is empty. Touching edges are not overlap. */
enum { TC_HIT_W = 8, TC_BOX_MAX = 8192 };
enum { TC_HIT_A, TC_HIT_B, TC_HIT_T, TC_HIT_NX, TC_HIT_NY, TC_HIT_X, TC_HIT_Y, TC_HIT_AUX };
enum { TC_BOX_SLIDE, TC_BOX_TOUCH, TC_BOX_CROSS, TC_BOX_BOUNCE, TC_BOX_ONEWAY };
typedef struct { const tc_view *v; uint32_t n, stride; int32_t mask; } tc_box_list;   /* mask -1: no layer test. Otherwise a box needs (layer & mask) != 0, and stride is 6 or more. */
typedef struct { float *p; uint32_t cap, n; int full; } tc_box_hits;   /* p NULL: hits are only counted. full: a hit was dropped because cap was reached. */
/* b->n is at most TC_BOX_MAX. Box i is a record of b->v. */
void tc_boxes_move(const tc_box_list *b, uint32_t i, float gx, float gy, tc_box_hits *hits, float pos[2]);
void tc_box_query(const tc_box_list *b, float x, float y, float w, float h, tc_box_hits *hits);   /* w = h = 0 queries a point. A point on the edge of a box is not inside the box. */
size_t tc_segs_boxes_scratch(uint32_t nb);
/* Segment: x0, y0, x1, y1 (TC_SEG_DELTA: x0, y0, dx, dy). Hit: a segment, b box, t entry, aux exit. No TC_SEG_ALL: nearest box per segment. */
void tc_segs_boxes(const tc_view *segs, uint32_t ns, uint32_t sstride, const tc_box_list *boxes, int mode, tc_box_hits *hits, void *scratch, uint32_t *order);
/* A cell is solid when grid[c] & mask is not 0 (mask -1: the cell is not 0). Outside the grid is solid when `outside` is not 0. */
typedef struct { const tc_view *g; int32_t w, h, cell, mask, oneway, outside; } tc_cellgrid;   /* cell: pixels per side. A cell with (grid[c] & oneway) blocks only a body that moves down across the top edge of the cell. */
/* x moves first. in: x, y, w, h, dx, dy. out: x, y, hx, hy (-1, 0, 1: direction that stopped the box). ring bit 0 / 1: grid wraps in x / y. */
enum { TC_MOVE_BITS = 16 };
typedef struct { int32_t w, h, cw, ch; int ring, outside; } tc_slide_grid;
typedef int (*tc_solid_fn)(void *ctx, int64_t cx, int64_t cy, int vertical, int dir);
void tc_move_box(void *ctx, tc_solid_fn solid, const tc_slide_grid *g, const float in[6], float out[4]);
void tc_gridmove(const tc_cellgrid *c, const float in[6], float out[4]);
int64_t tc_gridbox(const tc_cellgrid *c, int64_t x, int64_t y, int64_t bw, int64_t bh, int64_t *cx, int64_t *cy);   /* Returns the number of solid cells that the box touches. *cx, *cy get the first cell in row-major order, or -1 for none. */
/* Call after tc_vec_step. A body in a solid cell moves back: blocked velocity *= -bounce, other *= friction. Returns the blocked body count. */
uint32_t tc_vec_collide(tc_view *px, tc_view *py, tc_view *vx, tc_view *vy, uint32_t n, const tc_cellgrid *c, float bounce, float friction);
#endif
