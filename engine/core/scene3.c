/* Textured 3D. Exact integer edge walk: a pixel is in a face if its center is in the face. Left and upper edges are in, right and lower are out. */
#include "scene3.h"
#include <stdlib.h>
#include "tc_state.h"
#include "arena.h"
#include "algo.h"
#include "cols.h"
#include "cols_inl.h"
#include "gray.h"
#include "pic.h"
#include "gfx_cost.h"

#if defined(__GNUC__) && !defined(__clang__)
#define COLD __attribute__((noinline, optimize("Os")))        /* Code run once per call or for few faces is built for size, because the boards have a code page budget. */
#else
#define COLD __attribute__((noinline))
#endif
#define NEAR3 TC_NEAR3                           /* Near plane in meters: nothing nearer is drawn. The 16-bit depth of a pixel is NEAR3 / z. */
#define GUARD3 760.0f                            /* faces are cut this many pixels from the middle of the window, so that the products of the edge walk fit 32 bits */
enum { LEVELS = 9, VCACHE = 64, CALLS = 64, MESH_PAR = 48, POLY = 10, HIDE_GRID = 1, HIDE_GROUND = 2, BUCKETS = 64, DEPTH_BITS = 15, DEPTH_ONE = 1 << DEPTH_BITS };
#define DEPTH_SCALE (65534.0f * DEPTH_ONE)

typedef struct { const uint8_t *t; int lw, lh; } level;
typedef struct { uint8_t *t; int8_t lw, lh, levels; uint32_t bytes; level lv[LEVELS]; } tex3;
typedef struct {
    int16_t x[3], y[3];
    float w[3], u[3], v[3];                      /* w = NEAR3 / z, u * w, v * w: value at corner 0, then growth per pixel right and down. With FLAT3, u and v are not multiplied by w. */
    float near;
    int16_t light;
    int8_t tex; uint8_t flags;
} tri3;
typedef struct { int16_t y0, y2; uint16_t key; } brief3;   /* Sort data of a triangle, stored apart because the queue is too large for the cache. key is the place in the order, near first. */
enum { FLAT3 = 8 };                              /* A queue flag: the depth varies so little over the triangle that linear u and v are accurate to a quarter of a texel. */
typedef struct { float x, y, z, u, v; } corner;

static TC_STATE tex3 texs[TC_TEX3];
static struct {
    int live, low, high, lost;                   /* live: cam3 has run. low, high: triangles at the front and end of the queue (end: second core's half). lost: triangles left out for lack of room. */
    int calls; struct { uint16_t low, high; } call[CALLS];      /* Triangle counts of each mesh3 call. The drawing order is the call order, the first half before the second. */
    int cx0, cy0, cx1, cy1;
    float px, py, pz, s, c, ps, pc, f, mx, my;
    float l, r, b, t, gl, gr, gb, gt;
    int hide;
} S;

typedef struct { int32_t z, dz; } zline;         /* Depth of a 16-pixel piece in 16.15 fixed point: first pixel and step. If dz is PIXELS3, the band's z holds each depth, none farther than z. */
#define PIXELS3 INT32_MIN
_Static_assert(sizeof(tri3) == S3_TRI_BYTES && sizeof(brief3) == S3_BRIEF_BYTES && sizeof(zline) == S3_LINE_BYTES && (int)TC_PAR_MAX == 2, "scene3.h: tc_scene3_bytes");
static inline int cap_tris(const tc_board *b) { return tc_scene3_tris(b); }
static inline int cap_items(const tc_board *b) { return cap_tris(b) * 5; }
static inline tri3 *queue(void) { return (tri3 *)(void *)tc_arena_leased(TC_LEASE_SCENE3); }
static inline brief3 *briefs(void) { return (brief3 *)(void *)(queue() + cap_tris(tc_board_now())); }

static int log2_of(int v) { int l = 0; while (1 << l < v) l++; return 1 << l == v ? l : -1; }
static void tex_free(tex3 *t) { if (t->t) { free(t->t); tc_arena_uncharge(t->bytes); } *t = (tex3){0}; }
COLD void tc_scene3_reset(void) { for (int i = 0; i < TC_TEX3; i++) tex_free(&texs[i]); S.live = 0; }

COLD int tc_tex3(int id, int w, int h, const uint8_t *pix, size_t len) {
    const int lw = log2_of(w), lh = log2_of(h);
    if (id < 0 || id >= TC_TEX3 || lw < 3 || lh < 3 || lw > 8 || lh > 8 || len < (size_t)w * (size_t)h) return -1;
    tex3 t = { NULL, (int8_t)lw, (int8_t)lh, 0, 0, {{0}} };
    const int n = (lw > lh ? lw : lh) + 1;
    uint32_t total = 0, off[LEVELS];
    for (int l = 0; l < n; l++) { off[l] = total; total += 1u << ((lw > l ? lw - l : 0) + (lh > l ? lh - l : 0)); }
    t.levels = (int8_t)n; t.bytes = total;
    tex_free(&texs[id]);
    if (!tc_arena_charge(total)) return -2;
    t.t = malloc(total);
    if (!t.t) { tc_arena_uncharge(total); return -2; }
    memcpy(t.t, pix, (size_t)w * (size_t)h);
    for (int l = 1; l < n; l++) {
        const int pw = lw > l - 1 ? 1 << (lw - l + 1) : 1, ph = lh > l - 1 ? 1 << (lh - l + 1) : 1, dx = pw > 1, dy = ph > 1;
        const uint8_t *a = t.t + off[l - 1]; uint8_t *d = t.t + off[l];
        for (int y = 0; y < ph; y += 1 + dy) for (int x = 0; x < pw; x += 1 + dx) *d++ = (uint8_t)((a[y * pw + x] + a[y * pw + x + dx] + a[(y + dy) * pw + x] + a[(y + dy) * pw + x + dx] + 2) >> 2);
    }
    for (int l = 0; l < n; l++) t.lv[l] = (level){ t.t + off[l], lw > l ? lw - l : 0, lh > l ? lh - l : 0 };
    texs[id] = t;
    tc_chip_acc.pixels += (uint32_t)(w * h) * 4u;
    return 0;
}

static int begin3(void) {
    tc_scale();
    S.live = 0;
    if (!tc_arena_lease(TC_LEASE_SCENE3)) return -2;
    S.cx0 = tc.clip_x0; S.cy0 = tc.clip_y0; S.cx1 = tc.clip_x1; S.cy1 = tc.clip_y1;
    S.mx = 0.5f * (float)(S.cx0 + S.cx1); S.my = 0.5f * (float)(S.cy0 + S.cy1);
    S.low = S.high = S.lost = S.calls = S.hide = 0;
    S.live = 1;
    return 0;
}
static int look3(void) {
    const float wx = 0.5f * (float)(S.cx0 + S.cx1), wy = 0.5f * (float)(S.cy0 + S.cy1);
    S.l = S.mx - (float)S.cx0; S.r = (float)S.cx1 - S.mx; S.t = S.my - (float)S.cy0; S.b = (float)S.cy1 - S.my;
    S.gl = S.mx - wx + GUARD3; S.gr = wx - S.mx + GUARD3; S.gt = S.my - wy + GUARD3; S.gb = wy - S.my + GUARD3;
    return 0;
}
COLD int tc_cam3(const tc_view3 *c) {
    if (begin3()) return -2;
    S.px = c->x; S.py = c->y; S.pz = c->z;
    S.s = -tc_turn_sin(c->yaw); S.c = tc_turn_cos(c->yaw); S.ps = -tc_turn_sin(c->pitch); S.pc = tc_turn_cos(c->pitch);
    S.f = c->focal > 0.0f ? c->focal : 0.55f * (float)(S.cx1 - S.cx0);
    return look3();
}
COLD int tc_cam3_like(const float *v) {
    if (begin3()) return -2;
    S.px = v[CAM_EX] * v[CAM_CELL]; S.py = v[CAM_H]; S.pz = v[CAM_EZ] * v[CAM_CELL];
    S.s = v[CAM_YAW_S]; S.c = v[CAM_YAW_C]; S.f = v[CAM_FOCAL]; S.mx = v[CAM_CX]; S.my = v[CAM_CY];
    if (tc_gd_open(0, NULL) >= 0) {                                                         /* gridview walls stay upright, so a tilt only moves the horizon. */
        S.ps = 0.0f; S.pc = 1.0f; S.my -= v[CAM_FOCAL] * v[CAM_TILT_S] / v[CAM_TILT_C]; S.hide = HIDE_GRID;
    } else {
        S.ps = -v[CAM_TILT_S]; S.pc = v[CAM_TILT_C];
        S.hide = tc_ground_column(0) ? HIDE_GROUND : 0;
    }
    return look3();
}

static inline int snap(float v) { const float t = v * 16.0f + 32768.5f; return (int)t - 32768; }

static inline int bucket_of(float w) { union { float f; uint32_t u; } b = { w }; const int k = 127 * 4 - (int)(b.u >> 21); return k < 0 ? 0 : k >= BUCKETS ? BUCKETS - 1 : k; }
static inline float fabs3(float v) { return v < 0.0f ? -v : v; }
static inline float max3(float a, float b) { return a > b ? a : b; }
static inline float min3(float a, float b) { return a < b ? a : b; }

typedef struct { int x, y; float w; } spot;       /* A corner on the screen. x and y are in sixteenths of a pixel, w is NEAR3 / z. */
typedef struct { tri3 *at; brief3 *brief; int step, n, room, lost, queued, moved, bad; } heap3;
static void put_tri(heap3 *h, const spot *const p[3], const float *const uv[3], int tex, int flags, int light) {
    int area = (p[1]->x - p[0]->x) * (p[2]->y - p[0]->y) - (p[2]->x - p[0]->x) * (p[1]->y - p[0]->y);       /* sixteenths squared, positive clockwise on the screen (y down) */
    if (area == 0 || (area < 0 && !(flags & TC_FACE3_BOTH))) return;
    int o[3] = {0, 1, 2};
#define ORDER(i, j) if (p[o[j]]->y < p[o[i]]->y) { const int t_ = o[i]; o[i] = o[j]; o[j] = t_; area = -area; }
    ORDER(0, 1) ORDER(1, 2) ORDER(0, 1)
#undef ORDER
    const spot *A = p[o[0]], *B = p[o[1]], *C = p[o[2]];
    if ((A->y + 7) >> 4 == (C->y + 7) >> 4 && (A->y + 15) >> 5 == (C->y + 15) >> 5) return;
    if (h->n >= h->room) { h->lost++; return; }
    tri3 *t = h->at;
    brief3 *f = h->brief;
    h->at += h->step; h->brief += h->step; h->n++;
    t->x[0] = (int16_t)A->x; t->y[0] = (int16_t)A->y; t->x[1] = (int16_t)B->x; t->y[1] = (int16_t)B->y; t->x[2] = (int16_t)C->x; t->y[2] = (int16_t)C->y;
    const float inv = (area > 0 ? 16.0f : -16.0f) * tc_col_rcp((float)(area > 0 ? area : -area));
    const float ax = (float)(B->x - A->x) * inv, ay = (float)(B->y - A->y) * inv, bx = (float)(C->x - A->x) * inv, by = (float)(C->y - A->y) * inv;
#define PLANE(d, q0, q1, q2) { const float q_ = q0, p1 = (q1) - q_, p2 = (q2) - q_; d[0] = q_; d[1] = p1 * by - p2 * ay; d[2] = p2 * ax - p1 * bx; }
    PLANE(t->w, A->w, B->w, C->w)
    const float hi = max3(A->w, max3(B->w, C->w)), lo = min3(A->w, min3(B->w, C->w));
    if (tex >= 0) {
        const float u0 = uv[o[0]][0], u1 = uv[o[1]][0], u2 = uv[o[2]][0], v0 = uv[o[0]][1], v1 = uv[o[1]][1], v2 = uv[o[2]][1];
        const float reach = max3(max3(fabs3(u1 - u0), fabs3(u2 - u0)), max3(fabs3(v1 - v0), fabs3(v2 - v0)));
        if (reach * (hi - lo) < lo) { flags |= FLAT3; PLANE(t->u, u0, u1, u2) PLANE(t->v, v0, v1, v2) }
        else { flags &= ~FLAT3; PLANE(t->u, u0 * A->w, u1 * B->w, u2 * C->w) PLANE(t->v, v0 * A->w, v1 * B->w, v2 * C->w) }
    }
#undef PLANE
    t->near = hi; t->tex = (int8_t)tex; t->flags = (uint8_t)flags; t->light = (int16_t)light;
    *f = (brief3){ t->y[0], t->y[2], (uint16_t)(flags & TC_FACE3_ADD ? BUCKETS : bucket_of(hi)) };
}

static inline float side(const corner *p, int k) {
    switch (k) {
    case 0: return p->z - NEAR3;
    case 1: return p->x * S.f + S.gl * p->z;
    case 2: return S.gr * p->z - p->x * S.f;
    case 3: return p->y * S.f + S.gb * p->z;
    default: return S.gt * p->z - p->y * S.f;
    }
}
/* A cut edge is always computed from its inner end, so the two faces of the edge get the same point */
static COLD int cut(const corner *a, int n, corner *out, int k) {
    int m = 0;
    for (int i = 0; i < n; i++) {
        const corner *p = &a[i], *q = &a[i + 1 < n ? i + 1 : 0];
        const float dp = side(p, k), dq = side(q, k);
        if (dp >= 0.0f) out[m++] = *p;
        if ((dp >= 0.0f) != (dq >= 0.0f)) {
            const corner *in = dp >= 0.0f ? p : q, *ex = dp >= 0.0f ? q : p;
            const float di = dp >= 0.0f ? dp : dq, de = dp >= 0.0f ? dq : dp, r = di / (di - de);
            out[m++] = (corner){ in->x + (ex->x - in->x) * r, in->y + (ex->y - in->y) * r, in->z + (ex->z - in->z) * r, in->u + (ex->u - in->u) * r, in->v + (ex->v - in->v) * r };
        }
    }
    return m;
}

static inline uint8_t *bytes_at(const void *p, size_t off) { return (uint8_t *)(uintptr_t)p + off; }

struct moved { int id; unsigned out; float x, y, z; spot p; };
static COLD void clipped(heap3 *h, const struct moved *const e[4], const int16_t *f, int m, unsigned any, int tex) {
    corner poly[2][POLY];
    int np = m, cur = 0;
    for (int j = 0; j < m; j++) poly[0][j] = (corner){ e[j]->x, e[j]->y, e[j]->z, f[8 + 2 * j], f[9 + 2 * j] };
    for (int k = 0; k < 5 && np >= 3; k++) if (any >> k & 1) { np = cut(poly[cur], np, poly[cur ^ 1], k); cur ^= 1; }
    spot p[POLY];
    for (int j = 0; j < np; j++) {
        const corner *q = &poly[cur][j];
        const float r = tc_col_rcp(q->z), w = r * NEAR3;
        p[j] = (spot){ snap(S.mx + q->x * S.f * r), snap(S.my - q->y * S.f * r), w < 1.0f ? w : 1.0f };
    }
    for (int j = 1; j + 1 < np; j++) put_tri(h, (const spot *[3]){&p[0], &p[j], &p[j + 1]}, (const float *[3]){&poly[cur][0].u, &poly[cur][j].u, &poly[cur][j + 1].u}, tex, f[5] & 7, f[6]);
}

typedef struct { const float *verts; const int16_t *faces; int nv, first, n, parts; float a, b, tx, dy, tz; heap3 heap[TC_PAR_MAX]; } mesh_job;

static void mesh_part(void *ctx, int part) {
    const mesh_job *const J = ctx;
    heap3 *const h = &((mesh_job *)ctx)->heap[part];
    const float a = J->a, b = J->b, tx = J->tx, dy = J->dy, tz = J->tz;
    const int half = J->parts > 1 ? J->n / 2 : J->n, nv = J->nv, n = part ? J->n - half : half;
    struct moved vc[VCACHE], own[4];
    for (int i = 0; i < VCACHE; i++) vc[i].id = -1;
    const int16_t *F = (const int16_t *)(const void *)bytes_at(J->faces, (size_t)(J->first + (part ? half : 0)) * TC_FACE3_FIELDS * 2);
    for (int i = 0; i < n; i++, F += TC_FACE3_FIELDS) {
        int16_t copy[TC_FACE3_FIELDS];
        const int16_t *f = F;
        if ((uintptr_t)F & 1) { memcpy(copy, F, sizeof copy); f = copy; }
        const int m = f[3] < 0 ? 3 : 4;
        const struct moved *e[4];
        unsigned any = 0, all = ~0u;
        for (int j = 0; j < m; j++) {
            const int id = f[j];
            struct moved *k = &vc[id & (VCACHE - 1)];
            if (k->id != id) {
                if (id < 0 || id >= nv) { h->bad = 1; return; }
                for (int i2 = 0; i2 < j; i2++) if (e[i2] == k) { k = &own[j]; break; }
                float p[3];
                const uint8_t *at = bytes_at(J->verts, (size_t)id * sizeof p);
                if ((uintptr_t)at & 3) memcpy(p, at, sizeof p); else { const float *q = (const float *)(const void *)at; p[0] = q[0]; p[1] = q[1]; p[2] = q[2]; }
                const float x = p[0] * a + p[2] * b + tx, zz = p[2] * a - p[0] * b + tz, yy = p[1] + dy, y = yy * S.pc - zz * S.ps, z = zz * S.pc + yy * S.ps, fx = x * S.f, fy = y * S.f;
                unsigned out = z < NEAR3;
                if (fx < -S.l * z) out |= fx < -S.gl * z ? 2u | 32u : 32u;
                if (fx > S.r * z) out |= fx > S.gr * z ? 4u | 64u : 64u;
                if (fy < -S.b * z) out |= fy < -S.gb * z ? 8u | 128u : 128u;
                if (fy > S.t * z) out |= fy > S.gt * z ? 16u | 256u : 256u;
                k->id = id; k->x = x; k->y = y; k->z = z; k->out = out; h->moved++;
                if (!(out & 31)) { const float r = tc_col_rcp(z), w = r * NEAR3; k->p = (spot){ snap(S.mx + fx * r), snap(S.my - fy * r), w < 1.0f ? w : 1.0f }; }
            }
            e[j] = k; any |= k->out & 1 ? 31 : k->out; all &= k->out;       /* A face cut at the near plane can still cross the guard. */
        }
        if (all) continue;
        const int tex = f[4] >= 0 && f[4] < TC_TEX3 && texs[f[4]].t ? f[4] : -1, before = h->n + h->lost;
        if (!(any & 31)) {
            float uv[4][2];
            const spot *p[4];
            for (int j = 0; j < m; j++) { p[j] = &e[j]->p; uv[j][0] = f[8 + 2 * j]; uv[j][1] = f[9 + 2 * j]; }
            put_tri(h, (const spot *[3]){p[0], p[1], p[2]}, (const float *[3]){uv[0], uv[1], uv[2]}, tex, f[5] & 7, f[6]);
            if (m == 4) put_tri(h, (const spot *[3]){p[0], p[2], p[3]}, (const float *[3]){uv[0], uv[2], uv[3]}, tex, f[5] & 7, f[6]);
        } else {
            clipped(h, e, f, m, any, tex);
        }
        h->queued += h->n + h->lost > before;
    }
}

int tc_mesh3(const float *verts, int nv, const int16_t *faces, int nf, int first, int n, const float pose[4]) {
    if (!S.live) return -1;
    if (first < 0) { n += first; first = 0; }
    if (n > nf - first) n = nf - first;
    if (n <= 0) return 0;
    const float ms = -tc_turn_sin(pose[3]), mc = tc_turn_cos(pose[3]);                      /* Rotation order: model yaw, camera yaw, camera pitch. Result: x right, y up, z ahead. */
    const float dx = pose[0] - S.px, dz = pose[2] - S.pz;
    const int cap = cap_tris(tc_board_now()), left = cap - S.low - S.high;
    const int parts = n >= MESH_PAR && left >= n * 3 && S.calls < CALLS ? tc_par_parts() : 1;      /* Near the queue capacity only one core runs, so the set of triangles left out does not depend on the core count. */
    mesh_job J = { verts, faces, nv, first, n, parts, mc * S.c + ms * S.s, ms * S.c - mc * S.s, dx * S.c - dz * S.s, pose[1] - S.py, dx * S.s + dz * S.c,
                   { { queue() + S.low, briefs() + S.low, 1, 0, parts > 1 ? left - left / 2 : left, 0, 0, 0, 0 }, { queue() + cap - 1 - S.high, briefs() + cap - 1 - S.high, -1, 0, left / 2, 0, 0, 0, 0 } } };
    tc_par_run(mesh_part, &J, parts);
    uint32_t units[TC_PAR_MAX];
    int queued = 0;
    for (int i = 0; i < parts; i++) {
        const heap3 *h = &J.heap[i];
        if (h->bad) return -1;
        queued += h->queued; S.lost += h->lost;
        units[i] = (uint32_t)(n / parts) * TC_COST_MESH3_FACE + (uint32_t)h->moved * TC_COST_MESH3_VERTEX + (uint32_t)h->queued * TC_COST_MESH3_QUEUED;
    }
    const int low = J.heap[0].n, high = parts > 1 ? J.heap[1].n : 0;
    if (S.calls < CALLS) { S.call[S.calls].low = (uint16_t)low; S.call[S.calls++].high = (uint16_t)high; }
    else S.call[CALLS - 1].low = (uint16_t)(S.call[CALLS - 1].low + low);
    S.low += low; S.high += high;
    tc_par_charge(units, parts);
    return queued;
}
typedef struct { int call, i, low, high, cap; } walk3;
static inline int next_tri(walk3 *w) {
    while (w->call < S.calls) {
        const int l = S.call[w->call].low, h = S.call[w->call].high, i = w->i++;
        if (i < l) return w->low + i;
        if (i < l + h) return w->cap - 1 - w->high - (i - l);
        w->low += l; w->high += h; w->call++; w->i = 0;
    }
    return -1;
}

typedef struct { int x, step, err, estep, den; } edge;       /* the first pixel at or right of the edge in a row, exactly: x + err / den */

static inline int floor_div(int a, int b) { const int q = a / b; return q - (a % b < 0); }
/* size: sixteenths per pixel of the picture (16, or 32 at half size) */
static inline edge edge_at(const tri3 *t, int i, int j, int row, int size) {
    const int dy = t->y[j] - t->y[i], dx = t->x[j] - t->x[i], half = size >> 1;
    edge e;
    e.den = size * dy;
    const int m = (t->x[i] - half) * dy + dx * (row * size + half - t->y[i]) + e.den - 1;
    e.x = floor_div(m, e.den); e.err = m - e.x * e.den;
    e.step = floor_div(dx, dy); e.estep = (dx - e.step * dy) * size;
    return e;
}
static inline void edge_down(edge *e) { e->x += e->step; e->err += e->estep; if (e->err >= e->den) { e->err -= e->den; e->x++; } }
static inline int row_of(int y, int half) { return y < 0 ? 0 : (y + (8 << half) - 1) >> (4 + half); }

enum { BLOCKS = 64, SHOW_WORDS = BLOCKS / 2 + 1 };              /* the widest picture: 1024 pixels */
typedef struct { uint8_t *g; uint16_t *z; uint16_t *was; zline *l; int far[BLOCKS]; uint64_t stale; int stride, lines, x0, x1, row, rows, size, ox; uint32_t spans, seen, tested, plain, from; } band;

static inline int level_of(float d, int n) {
    union { float f; uint32_t u; } b = { d * 0.74f };
    const int l = (int)(b.u >> 23) - 126;
    return l < 0 ? 0 : l >= n ? n - 1 : l;
}
static const float inv_n[S3_SPAN + 1] = { 0, 1.0f, 1 / 2.0f, 1 / 3.0f, 1 / 4.0f, 1 / 5.0f, 1 / 6.0f, 1 / 7.0f, 1 / 8.0f, 1 / 9.0f, 1 / 10.0f, 1 / 11.0f, 1 / 12.0f, 1 / 13.0f, 1 / 14.0f, 1 / 15.0f, 1 / 16.0f };
static inline uint8_t lit(int g) { return (uint8_t)((unsigned)g > 255u ? (g < 0 ? 0 : 255) : g); }

/* U and V are 32-bit fractions of the texture sides, so integer overflow wraps them around the texture. */
#define TEXEL(k, U, V) (k).t[((k).lh ? (V) >> (32 - (k).lh) << (k).lw : 0) + ((k).lw ? (U) >> (32 - (k).lw) : 0)]

#if defined(__XTENSA__)
#define PIXELS4(BODY) __asm__ volatile("loopnez %[n], 1f\n srl %[a], %[v]\n src %[a], %[a], %[u]\n add %[u], %[u], %[du]\n add %[a], %[t], %[a]\n l8ui %[b], %[a], 0\n add %[v], %[v], %[dv]\n" BODY " s8i %[b], %[g], 0\n addi %[g], %[g], 1\n1:\n" \
    : [a] "=&r"(a), [b] "=&r"(c), [u] "+r"(U), [v] "+r"(V), [g] "+r"(g) : [n] "r"(n), [t] "r"(k.t), [du] "r"(dU), [dv] "r"(dV), [li] "r"(light), [no] "r"(0), [top] "r"(255) : "memory")
static __attribute__((noinline)) void texels(uint8_t *g, int n, level k, uint32_t U, uint32_t V, uint32_t dU, uint32_t dV, int light) {
    if (k.lw == k.lh && k.lw) {
        uint32_t a, c;
        __asm__ volatile("ssr %0" : : "r"(32 - k.lw));
        if (light) PIXELS4(" add %[b], %[b], %[li]\n max %[b], %[b], %[no]\n min %[b], %[b], %[top]\n"); else PIXELS4("");
        return;
    }
#else
static __attribute__((noinline)) void texels(uint8_t *g, int n, level k, uint32_t U, uint32_t V, uint32_t dU, uint32_t dV, int light) {
#endif
    if (light) for (; n > 0; n--, g++, U += dU, V += dV) *g = lit(TEXEL(k, U, V) + light);
    else for (; n > 0; n--, g++, U += dU, V += dV) *g = TEXEL(k, U, V);
}

static __attribute__((noinline)) void tested(int kind, uint8_t *g, uint16_t *zb, int n, int zi, int dz, level k, uint32_t U, uint32_t V, uint32_t dU, uint32_t dV, int light) {
    uint32_t Z = (uint32_t)zi;
#define EACH(BODY) for (; n > 0; n--, g++, zb++, Z += (uint32_t)dz, U += dU, V += dV) { const int d = (int)Z >> DEPTH_BITS; if (d > *zb) { BODY } }
    if (kind == 0) EACH(*zb = (uint16_t)d; *g = lit(TEXEL(k, U, V) + light);)
    else if (kind == 8) EACH(*zb = (uint16_t)d; *g = (uint8_t)light;)
else if (kind == TC_FACE3_KEY) EACH(const int c = TEXEL(k, U, V); if (c) { *zb = (uint16_t)d; *g = lit(c + light); })
    else if (kind == (8 | TC_FACE3_ADD)) EACH(*g = lit(*g + light); if (!*zb) *zb = 1;)
    else EACH(const int c = TEXEL(k, U, V) + light; if (c > 0) { *g = lit(*g + c); if (!*zb) *zb = 1; })
#undef EACH
}
static void pixels_of(const zline *l, uint16_t *z) {
    uint32_t Z = (uint32_t)l->z; const uint32_t dz = (uint32_t)l->dz;
    if (!(Z | dz)) { memset(z, 0, S3_SPAN * 2); return; }
    for (int i = 0; i < S3_SPAN; i++, Z += dz) z[i] = (uint16_t)((int)Z >> DEPTH_BITS);
}

static inline int far_of(const zline *l) { const int e = l->dz == PIXELS3 ? l->z : l->z + l->dz * (S3_SPAN - 1); return e < l->z ? e : l->z; }
/* A write to single pixels leaves the old farthest depth valid as a bound. Bit 0 marks the piece for a recount when a test needs it. */
static inline void refar(zline *l, const uint16_t *z) { unsigned m = z[0]; for (int i = 1; i < S3_SPAN; i++) if (z[i] < m) m = z[i]; l->z = (int)(m << DEPTH_BITS); }
/* Returns 1 if the triangle is hidden in this band. far[]: per 16 x 8 block, no pixel is behind this depth, and depths only get nearer. */
static __attribute__((noinline)) int hidden(band *b, const tri3 *t, float wx, float wy, float k) {
    int lo = t->x[0] < t->x[1] ? t->x[0] : t->x[1], hi = t->x[0] > t->x[1] ? t->x[0] : t->x[1];
    if (t->x[2] < lo) lo = t->x[2];
    if (t->x[2] > hi) hi = t->x[2];
    const int sh = b->size == 32 ? 5 : 4;
    lo >>= sh; hi >>= sh;
    if (lo < b->x0) lo = b->x0;
    if (hi >= b->x1) hi = b->x1 - 1;
    if (lo > hi) return 1;
    const int b0 = (lo - b->ox) >> 4, b1 = (hi - b->ox) >> 4;
    const float step = wx * k * S3_SPAN, tall = wy * k * (float)(b->rows - 1), wide = wx * k * (S3_SPAN - 1);
    float w = t->w[0] + wx * ((float)(b->ox + b0 * S3_SPAN) * k + 0.5f * k - (float)t->x[0] * 0.0625f) + wy * ((float)b->row * k + 0.5f * k - (float)t->y[0] * 0.0625f) + (tall > 0.0f ? tall : 0.0f) + (wide > 0.0f ? wide : 0.0f);
    for (int i = b0; i <= b1; i++, w += step) {
        const int z = (int)((w < t->near ? w > 0.0f ? w : 0.0f : t->near) * DEPTH_SCALE) + DEPTH_ONE - 1 + 256;
        if (z < b->far[i]) continue;
        if (!(b->stale >> i & 1)) return 0;
        int f = INT32_MAX;
        zline *l = b->l + i;
        for (int y = 0; y < b->rows; y++, l += b->lines) {
            if (l->dz == PIXELS3 && l->z & 1 && z >= l->z) refar(l, b->z + y * b->stride + i * S3_SPAN);
            const int e = far_of(l);
            if (z >= e) return 0;
            if (e < f) f = e;
        }
        b->far[i] = f; b->stale &= ~(1ull << i);
    }
    return 1;
}

static __attribute__((noinline)) void draw_tri(band *b, const tri3 *t) {
    const int size = b->size, half = size >> 5, y0 = row_of(t->y[0], half), ym = row_of(t->y[1], half), y1 = row_of(t->y[2], half);
    int y = y0 > b->row ? y0 : b->row;
    const int end = y1 < b->row + b->rows ? y1 : b->row + b->rows;
    if (y >= end) return;
    const float k = (float)size * (1.0f / 16.0f), ox = 0.5f * k - (float)t->x[0] * (1.0f / 16.0f), oy = 0.5f * k - (float)t->y[0] * (1.0f / 16.0f);
    const float wx = t->w[1], wy = t->w[2];
    const tex3 *tx = t->tex >= 0 ? &texs[t->tex] : NULL;
    const int kind = tx ? t->flags & (TC_FACE3_KEY | TC_FACE3_ADD) : 8 | (t->flags & TC_FACE3_ADD), light = tx || (t->flags & TC_FACE3_ADD) ? t->light : lit(t->light), flat = !tx || t->flags & FLAT3;
    if (hidden(b, t, wx, wy, k)) return;
    const int mid_right = (t->x[1] - t->x[0]) * (t->y[2] - t->y[0]) > (t->x[2] - t->x[0]) * (t->y[1] - t->y[0]);
    edge lng = edge_at(t, 0, 2, y, size), sh = y < ym ? edge_at(t, 0, 1, y, size) : edge_at(t, 1, 2, y, size);
    const float gz = wx * k;
    const int dz = (int)((gz > 0.9f ? 0.9f : gz < -0.9f ? -0.9f : gz) * DEPTH_SCALE);
    const int su = tx ? 20 - tx->lw : 0, sv = tx ? 20 - tx->lh : 0;
    level lv = { NULL, 0, 0 };
    uint32_t dU = 0, dV = 0;
    float ux = 0, uy = 0, vx = 0, vy = 0;
    if (tx) {
        ux = t->u[1]; uy = t->u[2]; vx = t->v[1]; vy = t->v[2];
        if (flat) {
            const int l = level_of(max3(max3(fabs3(ux), fabs3(vx)), 0.5f * max3(fabs3(uy), fabs3(vy))) * k, tx->levels);
            lv = tx->lv[l];
            const float cu = ux * k, cv = vx * k;                                          /* The texture step of a very thin triangle can be too large and is clamped. The spans of such a triangle are one pixel long. */
            dU = (uint32_t)(int)((cu > 32767.0f ? 32767.0f : cu < -32767.0f ? -32767.0f : cu) * 4096.0f) << su; dV = (uint32_t)(int)((cv > 32767.0f ? 32767.0f : cv < -32767.0f ? -32767.0f : cv) * 4096.0f) << sv;
        }
    }
    for (; y < end; y++, edge_down(&lng), edge_down(&sh)) {
        if (y == ym && y != y0) sh = edge_at(t, 1, 2, y, size);
        int xa = mid_right ? lng.x : sh.x, xb = mid_right ? sh.x : lng.x;
        if (xa < b->x0) xa = b->x0;
        if (xb > b->x1) xb = b->x1;
        if (xa >= xb) continue;
        b->spans++;
        const float py = (float)y * k + oy, w0 = t->w[0] + wy * py, u0 = t->u[0] + uy * py, v0 = t->v[0] + vy * py, fa = (float)xa * k + ox;
        const int at = (y - b->row) * b->stride - b->ox;
        uint8_t *const g = b->g + at; uint16_t *const zb = b->z + at;
        zline *l = b->l + (y - b->row) * b->lines + ((xa - b->ox) >> 4);
        const float wa = w0 + wx * fa;
        int zi = (int)((wa > 0.0f ? wa : 0.0f) * DEPTH_SCALE) + DEPTH_ONE;
        uint32_t U = 0, V = 0;
        if (tx && flat) { U = (uint32_t)(int)((u0 + ux * fa) * 4096.0f) << su; V = (uint32_t)(int)((v0 + vx * fa) * 4096.0f) << sv; }
        float u = 0, v = 0, z = 0, grow = -1.0f; int have = -1;
        int run = -1, stop = xa;
        for (int x = xa, next; x < xb; x = next, l++) {
            next = (x | (S3_SPAN - 1)) + 1;
            const int first = next - S3_SPAN; if (next > xb) next = xb;
            const int n = next - x, zx = zi + dz * (x - xa), ze = zx + dz * (n - 1);
            int one = 1;
            const int block = (first - b->ox) >> 4;
            if (l->dz != PIXELS3) {
                const int oa = l->z + l->dz * (x - first), oe = oa + l->dz * (n - 1);
                if (zx <= oa && ze <= oe) continue;
                if (kind != TC_FACE3_KEY && !(kind & TC_FACE3_ADD) && zx - oa >= DEPTH_ONE && ze - oe >= DEPTH_ONE) {
                    one = 0;
                    b->stale |= 1ull << block;
                    if (n == S3_SPAN) { l->z = zx; l->dz = dz; }
                    else {
                        const int far = (far_of(l) & ~(DEPTH_ONE - 1)) | 1;
                        pixels_of(l, zb + first); *l = (zline){ far, PIXELS3 };
                        uint32_t Z = (uint32_t)zx; uint16_t *q = zb + x;
                        for (int i = n; i > 0; i--, Z += (uint32_t)dz) *q++ = (uint16_t)((int)Z >> DEPTH_BITS);
                    }
                } else { pixels_of(l, zb + first); l->z = far_of(l) & ~(DEPTH_ONE - 1); l->dz = PIXELS3; }
            } else {
                if (l->z & 1 && (zx >= l->z || ze >= l->z)) refar(l, zb + first);
                if (zx - (l->z & ~1) < DEPTH_ONE && ze - (l->z & ~1) < DEPTH_ONE) continue;
            }
            if (one) {
                const uint16_t *q = zb + x; uint32_t Z = (uint32_t)zx; int i = n;
                while (i > 0 && (int)Z >> DEPTH_BITS <= *q) { i--; q++; Z += (uint32_t)dz; }
                if (!i) continue;
            }
            if (one) b->tested += (uint32_t)n; else b->plain += (uint32_t)n;
            if (flat) {
                if (one) { tested(kind, g + x, zb + x, n, zx, dz, lv, U + dU * (uint32_t)(x - xa), V + dV * (uint32_t)(x - xa), dU, dV, light); l->z |= 1; b->stale |= 1ull << block; continue; }
                if (run >= 0 && stop == x) { stop = next; continue; }
                if (run >= 0) { if (tx) texels(g + run, stop - run, lv, U + dU * (uint32_t)(run - xa), V + dV * (uint32_t)(run - xa), dU, dV, light); else memset(g + run, light, (size_t)(stop - run)); }
                run = x; stop = next;
                continue;
            }
            if (have != x) { const float p = (float)x * k + ox, w = w0 + wx * p; z = tc_col_rcp(w > 1e-7f ? w : 1e-7f); u = (u0 + ux * p) * z; v = (v0 + vx * p) * z; }
            const int last = next == xb, to = last ? xb - 1 : next;                        /* The last piece ends on its last pixel, not one pixel after it: a point outside the face has no texel. */
            if (grow < 0.0f) {                                                             /* grow is texels per pixel times w squared. The value is constant along a row and nearly constant from row to row. */
                const float wm = w0 + wx * fa, um = u0 + ux * fa, vm = v0 + vx * fa;
                grow = max3(max3(fabs3(ux * wm - um * wx), fabs3(vx * wm - vm * wx)), 0.5f * max3(fabs3(uy * wm - um * wy), fabs3(vy * wm - vm * wy))) * k;
            }
            const float p = (float)to * k + ox, w = w0 + wx * p;
            lv = tx->lv[level_of(grow * z * z, tx->levels)];
            z = tc_col_rcp(w > 1e-7f ? w : 1e-7f);
            const float un = (u0 + ux * p) * z, vn = (v0 + vx * p) * z, r = inv_n[to - x] * 4096.0f;
            U = (uint32_t)(int)(u * 4096.0f) << su; V = (uint32_t)(int)(v * 4096.0f) << sv; dU = (uint32_t)(int)((un - u) * r) << su; dV = (uint32_t)(int)((vn - v) * r) << sv;
            u = un; v = vn; have = to; b->seen++;
            if (one) { tested(kind, g + x, zb + x, n, zx, dz, lv, U, V, dU, dV, light); l->z |= 1; b->stale |= 1ull << block; } else texels(g + x, n, lv, U, V, dU, dV, light);
        }
        if (run >= 0) { if (tx) texels(g + run, stop - run, lv, U + dU * (uint32_t)(run - xa), V + dV * (uint32_t)(run - xa), dU, dV, light); else memset(g + run, light, (size_t)(stop - run)); }
    }
}

static __attribute__((noinline)) void band_show(const band *b, int sy0, int sy1, int bg, int half, const tc_dots *dots, tc_diffusion *e) {
    const int bx0 = S.cx0 >> 3, bx1 = (S.cx1 - 1) >> 3, skip = bx0 - ((b->ox << half) >> 3), bytes = bx1 - bx0 + 1;
    const unsigned e0 = 0xFFu >> (S.cx0 & 7), e1 = 0xFFu & (0xFF00u >> (((S.cx1 - 1) & 7) + 1));
    uint32_t line[SHOW_WORDS]; uint8_t *const ink = (uint8_t *)line;
    for (int sy = sy0; sy < sy1; sy++) {
        const int r = (sy - sy0) >> half;
        uint8_t *const d = tc.fbp + (size_t)sy * (size_t)tc.stride + bx0;
        const uint32_t *const g = (const uint32_t *)(const void *)(b->g + r * b->stride) + (half ? skip : 2 * skip);
        if (e) tc_diffuse_row(ink, bytes * 8, (const uint8_t *)g, e, half); else tc_dots_row(ink, bytes, g, dots, sy, 1, half);
        if (bg >= 0 && tc.plain) {
            const uint8_t was0 = d[0], was1 = d[bytes - 1];
            memcpy(d, ink, (size_t)bytes);
            d[0] = (uint8_t)((d[0] & e0) | (was0 & ~e0)); d[bytes - 1] = (uint8_t)((d[bytes - 1] & e1) | (was1 & ~e1));
            continue;
        }
        const zline *l = b->l + r * b->lines;
        const uint16_t *z = b->z + r * b->stride, *was = b->was + r * b->stride;
        for (int i = 0; i < bytes; i++) {
            unsigned touch = 0xFF;
            const int x = (skip + i) << (half ? 2 : 3);
            if (bg < 0) {
                const zline *q = &l[x >> 4];
                if (q->dz != PIXELS3) touch = q->z | q->dz ? 0xFF : 0;
                else { touch = 0; for (int k = 0; k < 8; k++) touch = touch << 1 | (z[x + (k >> half)] != (S.hide ? was[x + (k >> half)] : 0)); }
            }
            if (i == 0) touch &= e0;
            if (i == bytes - 1) touch &= e1;
            if (!touch) continue;
            if (tc.plain) { d[i] = (uint8_t)((d[i] & ~touch) | (ink[i] & touch)); continue; }
            for (int k = 0; k < 8; k++) if (touch >> (7 - k) & 1) {
                tc_put_screen((bx0 + i) * 8 + k, sy, ink[i] >> (7 - k) & 1);
#ifdef TC_TRUE_TONES
                if (tc.over && tc.maskp == tc.over) tc_tone_px((bx0 + i) * 8 + k, sy, ((const uint8_t *)g)[(i * 8 + k) >> half] * 0x010101u);
#endif
            }
        }
    }
}

typedef struct { const tri3 *q; const uint16_t *items, *starts; int bands, bg, half, parts; uint32_t units[TC_PAR_MAX]; uint8_t *mem[TC_PAR_MAX]; const tc_dots *dots; tc_diffusion *e; } job3;

/* Loads the depth of the walls or ground of this frame. A face pixel must be nearer. The copy in `was` shows which pixels a face drew. */
static COLD void before(band *b, const job3 *j, int i, int half) {
    int lo = INT32_MAX, hi = INT32_MIN;
    for (int k = j->starts[i]; k < j->starts[i + 1]; k++) for (int q = 0; q < 3; q++) { const int x = j->q[j->items[k]].x[q] >> 4; if (x < lo) lo = x; if (x > hi) hi = x; }
    lo >>= half; hi >>= half;
    if (lo < b->x0) lo = b->x0;
    if (hi >= b->x1) hi = b->x1 - 1;
    if (lo > hi) return;
    lo = (lo - b->ox) & ~(S3_SPAN - 1); hi = ((hi - b->ox) | (S3_SPAN - 1)) + 1;
    for (int x = lo; x < hi; x++) {
        int sx = (x + b->ox) << half;
        if (sx < S.cx0) sx = S.cx0;
        if (sx >= S.cx1) sx = S.cx1 - 1;
        uint16_t *z = b->z + x, *w = b->was + x;
        if (S.hide == HIDE_GROUND) {
            const uint16_t *g = tc_ground_column(sx);
            for (int y = 0; y < b->rows; y++, z += b->stride, w += b->stride) { const int sy = (b->row + y) << half; *z = *w = g && sy < S.cy1 ? g[sy] : 0; }
        } else {
            tc_opening o[TC_OPENINGS];
            uint16_t d[TC_OPENINGS];
            const int n = tc_gd_open(sx, o);
            for (int k = 0; k < n; k++) d[k] = tc_depth16(o[k].t);
            for (int y = 0; y < b->rows; y++, z += b->stride, w += b->stride) {
                const int sy = (b->row + y) << half;
                int k = 0;
                while (k < n && sy >= o[k].top && sy < o[k].bottom) k++;
                *z = *w = k < n ? d[k] : 0;
            }
        }
    }
    b->from += (uint32_t)((hi - lo) * b->rows);
    for (int y = 0; y < b->rows; y++) for (int p = lo >> 4; p < hi >> 4; p++) b->l[y * b->lines + p] = (zline){ 1, PIXELS3 };
}

static int next3;                                 /* The next band to draw, taken by either core. The counter is in internal memory, where both cores can increment it. */
static void part3(void *ctx, int part) {
    job3 *const j = ctx;
    const int half = j->half, R = S3_ROWS, step = R << half;
    band b;
    b.ox = (S.cx0 >> half) & ~(S3_SPAN - 1); b.x0 = S.cx0 >> half; b.x1 = (S.cx1 + half) >> half; b.size = 16 << half; b.spans = b.seen = b.tested = b.plain = b.from = 0;
    b.stride = ((b.x1 + S3_SPAN - 1) & ~(S3_SPAN - 1)) - b.ox; b.lines = b.stride >> 4;
    b.g = j->mem[part]; b.z = (uint16_t *)(void *)(b.g + b.stride * R); b.was = b.z + b.stride * R; b.l = (zline *)(void *)(b.was + b.stride * R);
    uint32_t units = 0;
    const int first = S.cy0 / step;
    for (int i; (i = __atomic_fetch_add(&next3, 1, __ATOMIC_RELAXED)) < j->bands;) {
        b.row = (first + i) * R; b.rows = R;
        memset(b.g, j->bg < 0 ? 0 : j->bg, (size_t)b.stride * R);
        memset(b.l, 0, (size_t)b.lines * R * sizeof(zline)); memset(b.far, 0, sizeof b.far); b.stale = 0;
        if (S.hide) before(&b, j, i, half);
        for (int k = j->starts[i]; k < j->starts[i + 1]; k++) draw_tri(&b, &j->q[j->items[k]]);
        units += (uint32_t)(j->starts[i + 1] - j->starts[i]) * TC_COST_DRAW3_TRI;
        int sy0 = (first + i) * step, sy1 = sy0 + step;
        const int skip = sy0 < S.cy0 ? (S.cy0 - sy0 + half) >> half : 0;
        band s = b;
        if (skip) { s.g += skip * b.stride; s.z += skip * b.stride; s.was += skip * b.stride; s.l += skip * b.lines; sy0 += skip << half; }
        if (sy1 > S.cy1) sy1 = S.cy1;
        band_show(&s, sy0, sy1, j->bg, half, j->dots, j->e);
    }
    j->units[part] = units + b.spans * TC_COST_DRAW3_ROW + b.seen * TC_COST_DRAW3_PIECE + b.tested * TC_COST_DRAW3_TESTED + b.plain * TC_COST_DRAW3_PIXEL + b.from * TC_COST_DRAW3_BEFORE;
}

COLD int tc_draw3(int bg, int scale) {
    if (!S.live || scale < 1 || scale > 2 || bg > 255) return -1;
    if (S.cx1 <= S.cx0 || S.cy1 <= S.cy0) return 0;
    const tc_board *bd = tc_board_now();
    const int half = scale - 1, R = S3_ROWS, step = R << half, first = S.cy0 / step, bands = (S.cy1 - 1) / step - first + 1, ct = cap_tris(bd), ci = cap_items(bd);
    tri3 *q = queue();
    const brief3 *f = briefs();
    uint16_t *order = (uint16_t *)(void *)(f + ct), *items = order + ct, *starts = items + ci;
    uint8_t *mem = (uint8_t *)(((uintptr_t)(starts + bd->h / 8 + 2) + 15) & ~(uintptr_t)15);
    int count[BUCKETS + 2] = {0}, lost = S.lost;
    const int n = S.low + S.high;
    /* Near faces come first, so hidden pixels cost no texel lookup. Faces with added light come after all others, in the given order. */
    walk3 w = { 0, 0, 0, 0, ct };
    for (int i; (i = next_tri(&w)) >= 0;) count[f[i].key + 1]++;
    for (int i = 0; i <= BUCKETS; i++) count[i + 1] += count[i];
    w = (walk3){ 0, 0, 0, 0, ct };
    for (int i; (i = next_tri(&w)) >= 0;) order[count[f[i].key]++] = (uint16_t)i;
    memset(starts, 0, (size_t)(bands + 1) * 2);
    int total = 0, used = n;
    for (int i = 0; i < n; i++) {
        const brief3 *t = &f[order[i]];
        const int ya = row_of(t->y0, half), yb = row_of(t->y2, half) - 1;
        int b0 = ya / R - first, b1 = yb / R - first;
        if (b0 < 0) b0 = 0;
        if (b1 >= bands) b1 = bands - 1;
        if (yb < ya || b1 < b0) { order[i] = 0xFFFF; continue; }
        if (total + b1 - b0 + 1 > ci) { lost += n - i; used = i; break; }
        total += b1 - b0 + 1;
        for (int k = b0; k <= b1; k++) starts[k + 1]++;
    }
    for (int k = 0; k < bands; k++) starts[k + 1] = (uint16_t)(starts[k + 1] + starts[k]);
    for (int i = used - 1; i >= 0; i--) {
        if (order[i] == 0xFFFF) continue;
        const brief3 *t = &f[order[i]];
        const int ya = row_of(t->y0, half), yb = row_of(t->y2, half) - 1;
        int b0 = ya / R - first, b1 = yb / R - first;
        if (b0 < 0) b0 = 0;
        if (b1 >= bands) b1 = bands - 1;
        for (int k = b0; k <= b1; k++) items[--starts[k + 1]] = order[i];
    }
    for (int k = 0; k < bands; k++) starts[k] = starts[k + 1];
    starts[bands] = (uint16_t)total;
    const int mode = tc_pic_use(TC_PIC_BAYER), spread = mode == TC_PIC_ATKINSON;               /* Atkinson dithering carries the error from row to row, so one core draws the bands in order. */
    int16_t rows[3][spread ? tc.w + 12 : 1];
    tc_diffusion e = { NULL, 255, 1, 254, { rows[0], rows[1], rows[2] } };
    memset(rows, 0, sizeof rows);
    job3 j = { q, items, starts, bands, bg, half, bands > 1 && !spread ? tc_par_parts() : 1, {0}, {0}, spread ? NULL : tc_dots_of(mode, 0, 127, 0, 0), spread ? &e : NULL };
    for (int i = 0; i < TC_PAR_MAX; i++) j.mem[i] = mem + (size_t)i * tc_scene3_band(bd);
    next3 = 0;
    tc_par_run(part3, &j, j.parts);
    /* The assignment of bands to cores varies between runs, so each core is charged an equal share. */
    const uint32_t show = (uint32_t)(S.cx1 - S.cx0) * (uint32_t)(S.cy1 - S.cy0) * TC_COST_DRAW3_SHOW_16THS / 16u;
    if (j.parts > 1) j.units[0] = j.units[1] = (j.units[0] + j.units[1] + show) / 2; else j.units[0] += show;
    tc_par_charge(j.units, j.parts);
    return lost;
}
