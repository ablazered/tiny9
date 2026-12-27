#pragma STDC FP_CONTRACT OFF
#include <math.h>
#include "grid.h"
#include "board.h"
#include "arena.h"

#define DX(f) tc_grid_dx(f)
#define DZ(f) tc_grid_dz(f)
#define ldf tc_grid_ldf

static float cell_h(const tc_grid *g, int x, int z, int ceil) { return ldf(&g->cells, ((size_t)z * (size_t)g->w + (size_t)x) * 2 + (size_t)ceil); }
int tc_grid_portals(const tc_grid *g) { return (int)(g->portals.len / (GRID_PORTAL_FIELDS * 4)); }
#define rec tc_grid_rec
static int inside(const tc_grid *g, int x, int z) { return x >= 0 && z >= 0 && x < g->w && z < g->h; }

int tc_grid_check(const tc_grid *g, const char **why) {
    size_t n = (size_t)g->w * (size_t)g->h;
    if (g->w < 1 || g->h < 1 || g->w > 1024 || g->h > 1024) { *why = "grid: w and h must be 1..1024"; return -1; }
    if (g->cells.len != n * 8) { *why = "grid: cells must be an f32 array of exactly w*h*2 (floor, ceiling): the height is #cells / 8 / w"; return -1; }
    if (g->mats.len != n * 6) { *why = "grid: mats must be a u8 array of exactly w*h*6 (E N W S floor ceiling), as many cells as cells"; return -1; }
    int np = tc_grid_portals(g);
    if (g->portals.len % (GRID_PORTAL_FIELDS * 4) != 0) { *why = "grid: portals must be an f32 array of 18 numbers a pair (grid.h)"; return -1; }
    if (np > GRID_MAX_PORTALS) { *why = "grid: at most 32 portal pairs"; return -1; }
    for (int i = 0; i < np; i++) {
        int r[7];
        rec(g, i, r);
        if (ldf(&g->portals, (size_t)i * GRID_PORTAL_FIELDS + 7) != (float)GRID_PORTAL_FIELDS) { *why = "grid: field 7 of a portal record must be 18, the number of floats of a record"; return -1; }
        for (int e = 0; e < 2; e++) {
            int x = r[3 * e], z = r[3 * e + 1], f = r[3 * e + 2];
            if (f < 0 || f > 5 || !inside(g, x, z) || (f < 4 && !inside(g, x + DX(f), z + DZ(f)))) { *why = "grid: a portal end names a cell or face outside the grid"; return -1; }
        }
        if ((r[2] < 4) != (r[5] < 4) && !(ldf(&g->portals, (size_t)i * GRID_PORTAL_FIELDS + 8) > 0.0f)) { *why = "grid: a portal that links a wall to a floor or ceiling needs the cell size in meters in field 8"; return -1; }
        for (int e = 0; e < 2; e++) {
            size_t k = (size_t)i * GRID_PORTAL_FIELDS + 10 + 4 * (size_t)e;
            if (ldf(&g->portals, k) > ldf(&g->portals, k + 1) || ldf(&g->portals, k + 2) > ldf(&g->portals, k + 3)) { *why = "grid: the box of a portal opening must have a0 <= a1 and b0 <= b1"; return -1; }
            if (r[3 * e + 2] < 4 && (r[2] < 4) == (r[5] < 4) && ldf(&g->portals, (size_t)i * GRID_PORTAL_FIELDS + 9) > 0.5f && !(ldf(&g->portals, k + 2) < ldf(&g->portals, k + 3))) { *why = "grid: an oval wall opening needs its height range b0 < b1"; return -1; }
        }
    }
    return 0;
}

int tc_grid_portal_at(const tc_grid *g, int cx, int cz, int face) {
    const float x = (float)cx, z = (float)cz, f = (float)face;
    for (int i = 0, np = tc_grid_portals(g); i < np; i++) {
        const size_t k = (size_t)i * GRID_PORTAL_FIELDS;
        if (fabsf(ldf(&g->portals, k) - x) < 0.5f && fabsf(ldf(&g->portals, k + 1) - z) < 0.5f && fabsf(ldf(&g->portals, k + 2) - f) < 0.5f) return 2 * i;
        if (fabsf(ldf(&g->portals, k + 3) - x) < 0.5f && fabsf(ldf(&g->portals, k + 4) - z) < 0.5f && fabsf(ldf(&g->portals, k + 5) - f) < 0.5f) return 2 * i + 1;
    }
    return -1;
}

void tc_xf_inverse(const tc_xf *m, tc_xf *o) {
    o->a = m->a; o->b = m->c; o->c = m->b; o->d = m->d;
    o->ox = -(o->a * m->ox + o->b * m->oz); o->oz = -(o->c * m->ox + o->d * m->oz);
    o->hs = m->hs; o->hoff = -m->hs * m->hoff;
}
void tc_xf_vector(const tc_xf *m, float *x, float *z, float *h) { float a = *x, b = *z; *x = m->a * a + m->b * b; *z = m->c * a + m->d * b; *h *= m->hs; }
void tc_xf_point(const tc_xf *m, float *x, float *z, float *h) { tc_xf_vector(m, x, z, h); *x += m->ox; *z += m->oz; *h += m->hoff; }

static void quarter(int k, float *c, float *s) { *c = (float)tc_grid_dx(k & 3); *s = (float)tc_grid_dz(k & 3); }

/* Frame of a portal end in (x, z, h) meters: n points out of the face into the open cell, u is up, r = u x n, c is the opening center. */
static void end_frame(const tc_grid *g, int side, float K, float *n, float *u, float *r, float *c) {
    tc_open o;
    float x, z;
    tc_grid_opening(g, side, &o);
    tc_open_center(&o, &x, &z);
    if (!o.plane) {
        n[0] = o.rz; n[1] = -o.rx; n[2] = 0.0f; u[0] = u[1] = 0.0f; u[2] = 1.0f;
        c[2] = 0.5f * (o.b0 + o.b1);
    } else {
        int r6[7];
        tc_grid_rec(g, side >> 1, r6);
        int e = (side & 1) * 3, cx = r6[e], cz = r6[e + 1];
        n[0] = n[1] = 0.0f; n[2] = r6[e + 2] == 4 ? 1.0f : -1.0f; u[0] = o.ux; u[1] = o.uz; u[2] = 0.0f;
        c[2] = cell_h(g, cx, cz, r6[e + 2] - 4);
    }
    r[0] = o.rx; r[1] = o.rz; r[2] = 0.0f;
    c[0] = x * K; c[1] = z * K;
}

/* Mixed pair (only one end is a wall): v' = -(v.nA) nB - (v.rA) rB + (v.uA) uB about the opening centers, which map onto each other. */
static void mixed_side(const tc_grid *g, int i, float K, tc_side *s) {
    float nA[3], uA[3], rA[3], cA[3], nB[3], uB[3], rB[3], cB[3];
    end_frame(g, 2 * i, K, nA, uA, rA, cA);
    end_frame(g, 2 * i + 1, K, nB, uB, rB, cB);
    for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) s->r[a * 3 + b] = -nB[a] * nA[b] - rB[a] * rA[b] + uB[a] * uA[b];
    for (int a = 0; a < 3; a++) s->t[a] = cB[a] - (s->r[a * 3] * cA[0] + s->r[a * 3 + 1] * cA[1] + s->r[a * 3 + 2] * cA[2]);
    s->k = K; s->ik = 1.0f / K; s->mixed = 1;
}

int tc_grid_side(const tc_grid *g, int side, tc_side *s) {
    int i = side >> 1, r[7];
    if (side < 0 || i >= tc_grid_portals(g)) return 0;
    rec(g, i, r);
    memset(s, 0, sizeof *s);
    if ((r[2] < 4) == (r[5] < 4)) return tc_grid_xf(g, side, &s->xf);
    mixed_side(g, i, ldf(&g->portals, (size_t)i * GRID_PORTAL_FIELDS + 8), s);
    if (side & 1) {
        tc_side f = *s;
        for (int a = 0; a < 3; a++) {
            for (int b = 0; b < 3; b++) s->r[a * 3 + b] = f.r[b * 3 + a];
            s->t[a] = -(s->r[a * 3] * f.t[0] + s->r[a * 3 + 1] * f.t[1] + s->r[a * 3 + 2] * f.t[2]);
        }
    }
    return 1;
}

void tc_side_apply(const tc_side *s, int kind, float *x, float *z, float *h) {
    if (!s->mixed) { if (kind) tc_xf_vector(&s->xf, x, z, h); else tc_xf_point(&s->xf, x, z, h); return; }
    float p[3] = {*x * s->k, *z * s->k, *h}, q[3];
    for (int i = 0; i < 3; i++) q[i] = s->r[i * 3] * p[0] + s->r[i * 3 + 1] * p[1] + s->r[i * 3 + 2] * p[2] + (kind ? 0.0f : s->t[i]);
    *x = q[0] * s->ik; *z = q[1] * s->ik; *h = q[2];
}

int tc_grid_xf(const tc_grid *g, int side, tc_xf *m) {
    int i = side >> 1, r[7];
    if (side < 0 || i >= tc_grid_portals(g)) return 0;
    rec(g, i, r);
    if ((r[2] < 4) != (r[5] < 4)) return 0;                                /* A mixed pair is not a 2D motion. */
    float c, s, ax, az, bx, bz;
    tc_open oa, ob;
    tc_grid_opening(g, 0 + 2 * i, &oa); tc_grid_opening(g, 2 * i + 1, &ob);
    tc_open_center(&oa, &ax, &az); tc_open_center(&ob, &bx, &bz);
    if (r[2] < 4) {
        quarter(r[5] - r[2] + 2, &c, &s);
        *m = (tc_xf){c, -s, s, c, 0, 0, 1.0f,
               oa.hrange && ob.hrange ? 0.5f * (ob.b0 + ob.b1) - 0.5f * (oa.b0 + oa.b1) : cell_h(g, r[3] + DX(r[5]), r[4] + DZ(r[5]), 0) - cell_h(g, r[0] + DX(r[2]), r[1] + DZ(r[2]), 0)};
    } else {
        float ha = cell_h(g, r[0], r[1], r[2] - 4), hb = cell_h(g, r[3], r[4], r[5] - 4);
        int flip = r[2] == r[5];
        quarter(r[6], &c, &s);
        *m = (tc_xf){c, -s, flip ? -s : s, flip ? -c : c, 0, 0, flip ? -1.0f : 1.0f, flip ? hb + ha : hb - ha};
    }
    m->ox = bx - (m->a * ax + m->b * az); m->oz = bz - (m->c * ax + m->d * az);
    if (side & 1) { tc_xf t = *m; tc_xf_inverse(&t, m); }
    return 1;
}

uint32_t tc_grid_key(uint32_t parent, int side) { uint32_t k = (parent * 67u + (uint32_t)side + 1u) % 65521u; return k ? k : 1u; }

void tc_vcam_make(const tc_cam *c, tc_vcam *v) {
    *v = (tc_vcam){c->v[CAM_EX], c->v[CAM_EZ], c->v[CAM_YAW_S], c->v[CAM_YAW_C], c->v[CAM_YAW_C], -c->v[CAM_YAW_S], c->v[CAM_H], 1.0f, 0};
}
void tc_vcam_through(tc_vcam *v, const tc_xf *m, int side) {
    float zero = 0.0f;
    tc_xf_point(m, &v->px, &v->pz, &v->h);
    tc_xf_vector(m, &v->fx, &v->fz, &zero); tc_xf_vector(m, &v->rx, &v->rz, &zero);
    v->hs *= m->hs; v->key = tc_grid_key(v->key, side);
}

int tc_vcam_project(const tc_cam *c, const tc_vcam *v, float x, float z, float h, float *sx, float *sy, float *depth) {
    float K = c->v[CAM_CELL], ex = (x - v->px) * K, ez = (z - v->pz) * K, t = ex * v->fx + ez * v->fz, l = ex * v->rx + ez * v->rz;
    if (!(t > 1e-3f)) return 0;
    float k = c->v[CAM_FOCAL] / t, hor = c->v[CAM_CY] - c->v[CAM_FOCAL] * c->v[CAM_TILT_S] / c->v[CAM_TILT_C];
    *sx = c->v[CAM_CX] + k * l; *sy = hor - k * v->hs * (h - v->h); *depth = t;
    return 1;
}

int tc_grid_transform(const tc_grid *g, const float *chain, int n, int inverse, int kind, float x, float z, float h, float *o) {
    uint32_t key = 0;
    float hs = 1.0f;
    for (int k = 0; k < n; k++) { tc_side m; int s = (int)chain[k]; if (!tc_grid_side(g, s, &m)) return -1; key = tc_grid_key(key, s); if (!m.mixed) hs *= m.xf.hs; }
    for (int k = 0; k < n; k++) {
        tc_side m;
        tc_grid_side(g, (int)chain[inverse ? n - 1 - k : k] ^ (inverse ? 1 : 0), &m);
        tc_side_apply(&m, kind, &x, &z, &h);
    }
    o[0] = x; o[1] = z; o[2] = h; o[3] = (float)key; o[4] = hs;
    return 0;
}

int tc_grid_project(const tc_grid *g, const tc_cam *c, const float *chain, int n, float x, float z, float h, float *o) {
    tc_vcam v;
    float sx, sy, d;
    uint32_t key = 0;
    int mixed = 0;
    tc_vcam_make(c, &v);
    for (int k = 0; k < n; k++) {
        tc_side m;
        int s = (int)chain[k];
        if (!tc_grid_side(g, s, &m)) return -1;
        key = tc_grid_key(key, s);
        if (m.mixed) mixed = 1; else tc_vcam_through(&v, &m.xf, s);
    }
    if (mixed) {                                       /* A vcam cannot represent a camera tilted out of the vertical plane. Transform the point back into the camera's world instead. */
        float p[5];
        tc_grid_transform(g, chain, n, 1, 0, x, z, h, p);
        tc_vcam_make(c, &v);
        x = p[0]; z = p[1]; h = p[2];
    }
    if (!tc_vcam_project(c, &v, x, z, h, &sx, &sy, &d)) return 0;
    o[0] = sx; o[1] = sy; o[2] = d; o[3] = (float)key;
    return 1;
}

int tc_grid_exit(const tc_grid *g, int side, int *cx, int *cz, int *face) {
    int i = side >> 1, r[7], e = side & 1 ? 0 : 3;
    if (side < 0 || i >= tc_grid_portals(g)) return 0;
    rec(g, i, r);
    *face = r[e + 2]; *cx = r[e] + (*face < 4 ? DX(*face) : 0); *cz = r[e + 1] + (*face < 4 ? DZ(*face) : 0);
    return 1;
}
#undef rec


enum { F_CELL = 8, F_OVAL = 9, F_BOX = 10, BIG = 1000000000 };

static int whole(float v) { return v > -1.0e6f && v < 1.0e6f ? (int)floorf(v + 0.5f) : -1; }      /* The program writes the record. NaN and huge values become -1, which is outside every grid. */
void tc_grid_rec(const tc_grid *g, int i, int *c) { for (int k = 0; k < 7; k++) c[k] = whole(ldf(&g->portals, (size_t)i * GRID_PORTAL_FIELDS + (size_t)k)); }

int tc_grid_opening(const tc_grid *g, int side, tc_open *o) {
    int i = side >> 1, e = side & 1, r[7];
    if (side < 0 || i >= tc_grid_portals(g)) return 0;
    tc_grid_rec(g, i, r);
    const size_t k = (size_t)i * GRID_PORTAL_FIELDS;
    const int f = r[3 * e + 2], cx = r[3 * e], cz = r[3 * e + 1], mixed = (r[2] < 4) != (r[5] < 4);
    float a0 = ldf(&g->portals, k + F_BOX + 4 * (size_t)e), a1 = ldf(&g->portals, k + F_BOX + 4 * (size_t)e + 1);
    float b0 = ldf(&g->portals, k + F_BOX + 4 * (size_t)e + 2), b1 = ldf(&g->portals, k + F_BOX + 4 * (size_t)e + 3);
    int cut = ldf(&g->portals, k + F_OVAL) > 0.5f;
    memset(o, 0, sizeof *o);
    o->oval = cut; o->plane = f >= 4;
    if (!(a0 < a1)) { a0 = -0.5f; a1 = 0.5f; } else cut = 1;
    if (f < 4) {
        o->cx = (float)cx + 0.5f + 0.5f * (float)DX(f); o->cz = (float)cz + 0.5f + 0.5f * (float)DZ(f);
        o->rx = (float)-DZ(f); o->rz = (float)DX(f);
        if (!(b0 < b1)) {
            if (mixed) { o->hrange = 1; b0 = ldf(&g->cells, ((size_t)(cz + DZ(f)) * (size_t)g->w + (size_t)(cx + DX(f))) * 2); b1 = b0 + ldf(&g->portals, k + F_CELL); cut = 1; }
            else { b0 = -(float)BIG; b1 = (float)BIG; }
        } else { cut = 1; o->hrange = 1; }
    } else {
        float c = 1.0f, s = 0.0f;
        if (mixed || e) { c = (float)tc_grid_dx(r[6] & 3); s = (float)tc_grid_dz(r[6] & 3); }              /* Up axis: rot quarter turns. At end B of a floor or ceiling pair, the axis is the image of east (reflected for two floors or two ceilings). */
        if (!mixed && e && r[2] == r[5]) s = -s;
        const float n2 = f == 4 ? 1.0f : -1.0f;
        o->cx = (float)cx + 0.5f; o->cz = (float)cz + 0.5f;
        o->ux = c; o->uz = s; o->rx = s * n2; o->rz = -c * n2;
        if (!(b0 < b1)) { b0 = -0.5f; b1 = 0.5f; } else cut = 1;
    }
    o->a0 = a0; o->a1 = a1; o->b0 = b0; o->b1 = b1; o->cut = cut;
    return 1;
}

void tc_open_center(const tc_open *o, float *x, float *z) {
    float ca = 0.5f * (o->a0 + o->a1), cb = o->plane ? 0.5f * (o->b0 + o->b1) : 0.0f;
    *x = o->cx + ca * o->rx + cb * o->ux; *z = o->cz + ca * o->rz + cb * o->uz;
}

int tc_open_span(const tc_open *o, float a, float *lo, float *hi) {
    *lo = o->b0; *hi = o->b1;
    if (a < o->a0 || a > o->a1) return 0;
    if (o->oval) {
        float s = (a - 0.5f * (o->a0 + o->a1)) / (0.5f * (o->a1 - o->a0)), q = 1.0f - s * s, cb = 0.5f * (o->b0 + o->b1);
        if (q < 0.0f) return 0;
        float h = 0.5f * (o->b1 - o->b0) * sqrtf(q);
        *lo = cb - h; *hi = cb + h;
    }
    return 1;
}

int tc_open_has(const tc_open *o, float a, float b) {
    if (a < o->a0 || a > o->a1 || b < o->b0 || b > o->b1) return 0;
    if (!o->oval) return 1;
    float s = (a - 0.5f * (o->a0 + o->a1)) / (0.5f * (o->a1 - o->a0)), q = (b - 0.5f * (o->b0 + o->b1)) / (0.5f * (o->b1 - o->b0));
    return s * s + q * q <= 1.0f;
}

static int slab(float p, float d, float lo, float hi, float *t0, float *t1) {
    if (d > -1.0e-9f && d < 1.0e-9f) return p >= lo && p <= hi;
    float u = (lo - p) / d, v = (hi - p) / d;
    if (u > v) { float w = u; u = v; v = w; }
    if (u > *t0) *t0 = u;
    if (v < *t1) *t1 = v;
    return 1;
}
int tc_open_line(const tc_open *o, float a, float b, float da, float db, float *t0, float *t1) {
    float lo = -3.0e38f, hi = 3.0e38f;
    if (!slab(a, da, o->a0, o->a1, &lo, &hi) || !slab(b, db, o->b0, o->b1, &lo, &hi)) return 0;
    if (o->oval) {
        float ha = 0.5f * (o->a1 - o->a0), hb = 0.5f * (o->b1 - o->b0), s = (a - 0.5f * (o->a0 + o->a1)) / ha, q = (b - 0.5f * (o->b0 + o->b1)) / hb, ds = da / ha, dq = db / hb;
        float A = ds * ds + dq * dq, B = 2.0f * (s * ds + q * dq), C = s * s + q * q - 1.0f;
        if (A < 1.0e-18f) { if (C > 0.0f) return 0; }
        else {
            float disc = B * B - 4.0f * A * C;
            if (disc < 0.0f) return 0;
            float rt = sqrtf(disc), u = (-B - rt) / (2.0f * A), v = (-B + rt) / (2.0f * A);
            if (u > lo) lo = u;
            if (v < hi) hi = v;
        }
    }
    *t0 = lo; *t1 = hi;
    return lo <= hi;
}

int tc_grid_open_at(const tc_grid *g, int side, float x, float z, float h) {
    tc_open o;
    if (!tc_grid_opening(g, side, &o) || !o.cut) return 1;
    float a = (x - o.cx) * o.rx + (z - o.cz) * o.rz, lo, hi;
    if (!o.plane) return tc_open_span(&o, a, &lo, &hi) && h >= lo && h <= hi;
    return tc_open_has(&o, a, (x - o.cx) * o.ux + (z - o.cz) * o.uz);
}


static float pf(const tc_grid *g, int i, int k) { return ldf(&g->panels, (size_t)i * GRID_PANEL_FIELDS + (size_t)k); }
static unsigned pslot(size_t ci) { return (unsigned)(((uint32_t)ci * 2654435761u) >> 22); }

int tc_grid_panels(tc_grid *g, tc_ptab *t, const char **why) {
    g->ptab = NULL;
    if (g->panels.len == 0) return 0;
    if (g->panels.len % (GRID_PANEL_FIELDS * 4) != 0) { *why = "grid: panels must be an f32 array of 8 numbers a panel"; return -1; }
    int n = (int)(g->panels.len / (GRID_PANEL_FIELDS * 4));
    if (n > GRID_MAX_PANELS) { *why = "grid: at most 512 panels"; return -1; }
    memset(t->slot, 0, sizeof t->slot);
    for (int i = 0; i < n; i++) {
        int x = (int)floorf(pf(g, i, 0) + 0.5f), z = (int)floorf(pf(g, i, 1) + 0.5f), axis = (int)floorf(pf(g, i, 2) + 0.5f);
        float off = pf(g, i, 3), slide = pf(g, i, 4);
        if (x < 0 || z < 0 || x >= g->w || z >= g->h || axis < 0 || axis > 1) { *why = "grid: a panel names a cell outside the grid or an axis that is not 0 or 1"; return -1; }
        if (!(off >= 0.0f && off <= 1.0f) || !(slide >= -1.0f && slide <= 1.0f)) { *why = "grid: a panel's offset must be 0..1 and its slide -1..1"; return -1; }
        if (pf(g, i, 7) != 0.0f) { *why = "grid: field 7 of a panel record must be 0 (flags are reserved)"; return -1; }
        size_t ci = (size_t)z * (size_t)g->w + (size_t)x;
        unsigned s = pslot(ci);
        while (t->slot[s]) { if (t->cell[t->slot[s] - 1] == (int32_t)ci) { *why = "grid: two panels in one cell"; return -1; } s = (s + 1) & (GRID_PANEL_SLOTS - 1); }
        t->slot[s] = (uint16_t)(i + 1); t->cell[i] = (int32_t)ci;
    }
    g->ptab = t;
    return 0;
}

_Static_assert(sizeof(tc_ptab) == TC_PANELS_BYTES, "arena.h sizes the panel tables' lease by TC_PANELS_BYTES");
#ifdef TC_ARENA_HOST
#define ray_table (*(tc_ptab *)tc_arena_leased(TC_LEASE_RAY_PANELS))
#else
static tc_ptab ray_table TC_BIG_BSS;                                            /* Table of the gameplay ray only. gridview has its own table, so a ray never changes what gridspr sees. */
#endif
int tc_grid_ray_panels(tc_grid *g, const char **why) {
    if (g->panels.len && !tc_ondemand(TC_LEASE_RAY_PANELS)) { g->ptab = NULL; *why = "grid_ray: not enough memory for the panel table (the program holds the rest of its memory)"; return -1; }
    return tc_grid_panels(g, &ray_table, why);
}

int tc_grid_panel_at(const tc_grid *g, size_t ci) {
    const tc_ptab *t = g->ptab;
    for (unsigned s = pslot(ci); t->slot[s]; s = (s + 1) & (GRID_PANEL_SLOTS - 1)) if (t->cell[t->slot[s] - 1] == (int32_t)ci) return t->slot[s] - 1;
    return -1;
}

int tc_grid_panel_hit(const tc_grid *g, int panel, float px, float pz, float dx, float dz, float t, float tb, float *tp, float *across) {
    const size_t ci = (size_t)g->ptab->cell[panel];
    const int axis = pf(g, panel, 2) > 0.5f, cx = (int)(ci % (size_t)g->w), cz = (int)(ci / (size_t)g->w);
    const float dir = axis ? dz : dx, pos = axis ? pz : px;
    if (dir == 0.0f) return -1;
    const float s = ((float)(axis ? cz : cx) + pf(g, panel, 3) - pos) / dir;
    if (!(s >= t && s < tb)) return -1;
    const float a = (axis ? px + s * dx : pz + s * dz) - (float)(axis ? cx : cz) - pf(g, panel, 4);
    if (!(a >= 0.0f && a < 1.0f)) return -1;
    *tp = s; *across = a;
    return axis ? (dir > 0.0f ? GRID_S : GRID_N) : (dir > 0.0f ? GRID_W : GRID_E);
}


#define EPS 1.0e-4f

static void put(float *o, int face, float s, int cx, int cz, float x, float z, float h, int cross, uint32_t key, float u) {
    o[0] = (float)(face + 1); o[1] = s; o[2] = (float)cx; o[3] = (float)cz; o[4] = x; o[5] = z; o[6] = h; o[7] = (float)cross; o[8] = (float)key; o[9] = u;
}

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

/* Clamping keeps rounding errors from moving the exit point of a mixed pair out of the entered cell. */
static void into_cell(int cx, int cz, float *x, float *z) { *x = clampf(*x, (float)cx, (float)(cx + 1)); *z = clampf(*z, (float)cz, (float)(cz + 1)); }

int tc_grid_ray(const tc_grid *g, float x, float z, float h, float dx, float dz, float dh, float maxs, float *o) {
    return tc_grid_ray_from(g, x, z, h, dx, dz, dh, maxs, (int)floorf(x), (int)floorf(z), -1, GRID_MAX_RECURSE, 0, o);
}

int tc_grid_ray_from(const tc_grid *g, float x, float z, float h, float dx, float dz, float dh, float maxs, int cx, int cz, int skip, int maxcross, uint32_t key0, float *o) {
    float total = 0.0f;
    uint32_t key = key0;
    int cross = 0;
    const int steps = g->w + g->h + 2;
    for (int i = 0; i < GRID_OUT_FIELDS; i++) o[i] = 0.0f;
    o[10] = x; o[11] = z; o[12] = h; o[13] = dx; o[14] = dz; o[15] = dh;
    for (;;) {
        float s0 = 0.0f;
        for (int step = 0; step < steps; step++) {
            if (cx < 0 || cz < 0 || cx >= g->w || cz >= g->h) goto none;
            float tx = dx > 0.0f ? ((float)(cx + 1) - x) / dx : dx < 0.0f ? ((float)cx - x) / dx : 3.0e38f;
            float tz = dz > 0.0f ? ((float)(cz + 1) - z) / dz : dz < 0.0f ? ((float)cz - z) / dz : 3.0e38f;
            int xside = tx < tz;
            float sb = xside ? tx : tz, left = maxs - total;
            size_t ci = (size_t)cz * (size_t)g->w + (size_t)cx;
            float fl = ldf(&g->cells, ci * 2), ce = ldf(&g->cells, ci * 2 + 1);
            if (sb < s0) sb = s0;
            int pface = -1, hitface = -1;
            float ph = s0, ptp = 0.0f, pacross = 0.0f;
            if (g->ptab && fl < ce) {
                int pi = tc_grid_panel_at(g, ci);
                if (pi >= 0) hitface = tc_grid_panel_hit(g, pi, x, z, dx, dz, s0, sb, &ptp, &pacross);
            }
            if (skip != GRID_FLOOR && (h + dh * s0 < fl - EPS || (dh < 0.0f && (fl - h) / dh <= sb))) { pface = GRID_FLOOR; ph = h + dh * s0 < fl - EPS ? s0 : (fl - h) / dh; }
            else if (skip != GRID_CEIL && (h + dh * s0 > ce + EPS || (dh > 0.0f && (ce - h) / dh <= sb))) { pface = GRID_CEIL; ph = h + dh * s0 > ce + EPS ? s0 : (ce - h) / dh; }
            skip = -1;
            if (hitface >= 0 && (pface < 0 || ptp < ph)) {
                if (ptp > left) goto none;
                put(o, hitface, total + ptp, cx, cz, x + dx * ptp, z + dz * ptp, h + dh * ptp, cross, key, pacross);
                return 1;
            }
            if (pface >= 0) {
                if (ph > left) goto none;
                int side = tc_grid_portal_at(g, cx, cz, pface);
                if (side >= 0 && !tc_grid_open_at(g, side, x + dx * ph, z + dz * ph, h + dh * ph)) side = -1;
                if (side < 0) { put(o, pface, total + ph, cx, cz, x + dx * ph, z + dz * ph, h + dh * ph, cross, key, 0.0f); return 1; }
                if (cross >= maxcross) goto none;
                tc_side m;
                float nx = x + dx * ph, nz = z + dz * ph, nh = h + dh * ph, vx = dx, vz = dz, vh = dh;
                int ex, ez, ef;
                tc_grid_side(g, side, &m); tc_grid_exit(g, side, &ex, &ez, &ef);
                tc_side_apply(&m, 0, &nx, &nz, &nh); tc_side_apply(&m, 1, &vx, &vz, &vh);
                if (m.mixed) into_cell(ex, ez, &nx, &nz);
                total += ph; cross++; key = tc_grid_key(key, side);
                x = nx; z = nz; h = nh; dx = vx; dz = vz; dh = vh; cx = ex; cz = ez; skip = ef >= 4 ? ef : -1;
                o[10] = x; o[11] = z; o[12] = h; o[13] = dx; o[14] = dz; o[15] = dh;
                goto crossed;
            }
            if (sb > left) goto none;
            int nx = cx + (xside ? (dx > 0.0f ? 1 : -1) : 0), nz = cz + (xside ? 0 : (dz > 0.0f ? 1 : -1));
            if (nx < 0 || nz < 0 || nx >= g->w || nz >= g->h) goto none;
            int face = tc_grid_face_in(xside ? (dx > 0.0f ? 0 : 2) : (dz > 0.0f ? 1 : 3));
            size_t bi = (size_t)nz * (size_t)g->w + (size_t)nx;
            float bf = ldf(&g->cells, bi * 2), bc = ldf(&g->cells, bi * 2 + 1), hb = h + dh * sb;
            float lo = bf > fl ? bf : fl, hi = bc < ce ? bc : ce;
            float px = x + dx * sb, pz = z + dz * sb;
            int side = tc_grid_portal_at(g, nx, nz, face);
            if (side >= 0 && !tc_grid_open_at(g, side, px, pz, hb)) side = -1;
            if (side < 0 && lo < hi && hb >= lo && hb <= hi) { cx = nx; cz = nz; s0 = sb; continue; }
            if (side < 0) { put(o, face, total + sb, nx, nz, px, pz, hb, cross, key, xside ? pz - floorf(pz) : px - floorf(px)); return 1; }
            if (cross >= maxcross) goto none;
            tc_side m;
            float vx = dx, vz = dz, vh = dh;
            int ex, ez, ef;
            tc_grid_side(g, side, &m); tc_grid_exit(g, side, &ex, &ez, &ef);
            tc_side_apply(&m, 0, &px, &pz, &hb); tc_side_apply(&m, 1, &vx, &vz, &vh);
            if (m.mixed) into_cell(ex, ez, &px, &pz);
            total += sb; cross++; key = tc_grid_key(key, side);
            x = px; z = pz; h = hb; dx = vx; dz = vz; dh = vh; cx = ex; cz = ez; skip = ef >= 4 ? ef : -1;
            o[10] = x; o[11] = z; o[12] = h; o[13] = dx; o[14] = dz; o[15] = dh;
            goto crossed;
        }
        goto none;
    crossed:;
    }
none:
    o[0] = 0.0f; o[7] = (float)cross; o[8] = (float)key;
    if (!(maxs - total > 0.0f)) return 0;
    o[1] = maxs; o[4] = x + dx * (maxs - total); o[5] = z + dz * (maxs - total); o[6] = h + dh * (maxs - total);
    return 0;
}
