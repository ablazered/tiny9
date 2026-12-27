#pragma STDC FP_CONTRACT OFF
#include <math.h>
#include "grid_int.h"
#include "arena.h"
#include "run.h"
#include "gfx_cost.h"
#include "tc_state.h"
#include "col_px.h"
#include "cols_inl.h"

#define ldf tc_grid_ldf

typedef struct { int yt, yb; } rows;
static int imax(int a, int b) { return a > b ? a : b; }
static int imin(int a, int b) { return a < b ? a : b; }

typedef struct { float dcx, dcz; int x, depth, skip; } ray;
static void closed(const ray *r, const tc_vcam *cam, float t) { tc_gd_add(r->x, cam->key, t, 0, 0); }
static void note_wall(const gv *v, const ray *r, int top, float t) {
    if (r->depth || v->part->noted) return;
    v->part->noted = 1;
    for (int i = 0; i < v->cw && r->x + i < v->x1; i++) tc_col_set(r->x + i, top, t);
}
typedef struct { int cx, cz; float t; rows w; } stage;
typedef struct { int side, r0, r1, skip; float t, tb; gv_wall_at w; gv_plane_at p; } crossing;
static void walk(const gv *v, const ray *r0, const tc_vcam *cam, stage s);

static void through(const gv *v, const ray *r, const tc_vcam *cam, crossing x) {
    tc_side sd;
    int side = x.side, a, b;
    int ex, ez, ef;
    ray nr = *r;
    tc_vcam nc = *cam;
    v->part->units += TC_COST_GRID_PORTAL;
    gv_rows rows = {r->x, x.r0, x.r1};
    gv_ray gr = {r->dcx, r->dcz};
    if (!(x.skip ? gv_open_plane(v, cam, gr, side, rows, x.t, x.tb, x.p, &a, &b) : gv_open_wall(v, cam, gr, side, rows, x.w, &a, &b))) return;
    if (!tc_grid_side(v->g, side, &sd) || !tc_grid_exit(v->g, side, &ex, &ez, &ef) || r->depth >= v->maxrec) { gv_fill(v, (gv_rows){r->x, a, b}); return; }
    if (sd.mixed) { gv_mixed(v, cam, (gv_rows){r->x, a, b}, (gv_cross){r->dcx, r->dcz, x.t, x.p.h, side, !x.skip, v->maxrec - r->depth - 1}); return; }
    tc_xf m = sd.xf;
    tc_vcam_through(&nc, &m, side);
    float zero = 0.0f, dx = r->dcx, dz = r->dcz;
    tc_xf_vector(&m, &dx, &dz, &zero);
    nr.dcx = dx; nr.dcz = dz; nr.depth++; nr.skip = x.skip ? ef : -1;
    walk(v, &nr, &nc, (stage){ex, ez, x.t, {a, b}});
}

static void walk(const gv *v, const ray *r, const tc_vcam *cam, stage st) {
    const tc_grid *g = v->g;
    int cx = st.cx, cz = st.cz;
    float t = st.t;
    rows w = st.w;
    float ec = cam->hs * cam->h, hs = cam->hs;
    int skip = r->skip, X = r->x;
    v->part->units += TC_COST_GRID_COLUMN;
    tc_gd_add(X, cam->key, t, w.yt, w.yb);
    const int steps = g->w + g->h + 2;
    for (int step = 0; step < steps && w.yt < w.yb; step++) {
        if (cx < 0 || cz < 0 || cx >= g->w || cz >= g->h || !(t < v->tmax)) { gv_fill(v, (gv_rows){X, w.yt, w.yb}); closed(r, cam, t); return; }
        v->part->units += TC_COST_GRID_STEP;
        float tx = r->dcx > 0.0f ? ((float)(cx + 1) - cam->px) / r->dcx : r->dcx < 0.0f ? ((float)cx - cam->px) / r->dcx : 3.0e38f;
        float tz = r->dcz > 0.0f ? ((float)(cz + 1) - cam->pz) / r->dcz : r->dcz < 0.0f ? ((float)cz - cam->pz) / r->dcz : 3.0e38f;
        int xside = tx < tz;
        float tb = xside ? tx : tz;
        size_t ci = ((size_t)cz * (size_t)g->w + (size_t)cx);
        if (v->ext.seen) { v->ext.seen[ci] = 1; v->part->units += TC_COST_GRID_SEEN; }
        float fl = ldf(&g->cells, ci * 2), ce = ldf(&g->cells, ci * 2 + 1);
        int eb_face = hs > 0.0f ? GRID_FLOOR : GRID_CEIL, et_face = hs > 0.0f ? GRID_CEIL : GRID_FLOOR;
        float eb = hs > 0.0f ? fl : -ce, et = hs > 0.0f ? ce : -fl;
        if (tb > v->tmax) tb = v->tmax;
        if (tb < t) tb = t;
        int pan = 0;
        gv_wall_at pw = {0};
        if (g->ptab) {
            int pi = tc_grid_panel_at(g, ci);
            v->part->units += TC_COST_GRID_PANEL_PROBE;
            if (pi >= 0 && fl < ce) { v->part->units += TC_COST_GRID_PANEL_HIT; pan = gv_panel_hit(v, cam, pi, r->dcx, r->dcz, t, tb, &pw); if (pan) tb = pw.t; }
        }
        if (eb < ec && eb_face != skip && tb > t) {
            int a = gv_row(gv_yat(v, ec, tb, eb)), b = gv_row(gv_yat(v, ec, t, eb));
            int s0 = imax(a, w.yt), s1 = imin(b, w.yb);
            if (s0 < s1) {
                int side = tc_grid_portal_at(g, cx, cz, eb_face);
                gv_plane_at pl = {hs > 0.0f ? fl : ce, r->dcx, r->dcz, g->mats.p[ci * 6 + (size_t)eb_face], eb_face};
                if (side >= 0) through(v, r, cam, (crossing){side, s0, s1, 1, t, tb, {0}, pl});
                else gv_plane(v, (gv_rows){X, s0, s1}, cam, pl);
            }
            if (a < w.yb) w.yb = imax(a, w.yt);
        }
        if (et > ec && et_face != skip && tb > t) {
            int a = gv_row(gv_yat(v, ec, t, et)), b = gv_row(gv_yat(v, ec, tb, et));
            int s0 = imax(a, w.yt), s1 = imin(b, w.yb);
            if (s0 < s1) {
                int side = tc_grid_portal_at(g, cx, cz, et_face);
                gv_plane_at pl = {hs > 0.0f ? ce : fl, r->dcx, r->dcz, g->mats.p[ci * 6 + (size_t)et_face], et_face};
                if (side >= 0) through(v, r, cam, (crossing){side, s0, s1, 1, t, tb, {0}, pl});
                else gv_plane(v, (gv_rows){X, s0, s1}, cam, pl);
            }
            if (b > w.yt) w.yt = imin(b, w.yb);
        }
        skip = -1;
        if (w.yt >= w.yb) { closed(r, cam, tb); return; }
        if (pan) {
            int a = gv_row(gv_yat(v, ec, tb, et)), b = gv_row(gv_yat(v, ec, tb, eb));
            int s0 = imax(a, w.yt), s1 = imin(b, w.yb);
            note_wall(v, r, s0, tb);
            gv_wall(v, (gv_rows){X, s0, s1}, cam, pw);
            closed(r, cam, tb);
            return;
        }
        if (!(tb < v->tmax)) { gv_fill(v, (gv_rows){X, w.yt, w.yb}); closed(r, cam, tb); return; }
        int nx = cx + (xside ? (r->dcx > 0.0f ? 1 : -1) : 0), nz = cz + (xside ? 0 : (r->dcz > 0.0f ? 1 : -1));
        if (nx < 0 || nz < 0 || nx >= g->w || nz >= g->h) { gv_fill(v, (gv_rows){X, w.yt, w.yb}); closed(r, cam, tb); return; }
        int dir = xside ? (r->dcx > 0.0f ? 0 : 2) : (r->dcz > 0.0f ? 1 : 3), face = tc_grid_face_in(dir);
        size_t bi = (size_t)nz * (size_t)g->w + (size_t)nx;
        float bf = ldf(&g->cells, bi * 2), bc = ldf(&g->cells, bi * 2 + 1);
        float ebb = hs > 0.0f ? bf : -bc, etb = hs > 0.0f ? bc : -bf;
        float lo = ebb > eb ? ebb : eb, hi = etb < et ? etb : et;
        float u = (xside ? cam->pz + tb * r->dcz : cam->px + tb * r->dcx) * v->K;
        int mat = g->mats.p[bi * 6 + (size_t)face];
        int plane = xside ? (r->dcx > 0.0f ? nx : nx + 1) : (r->dcz > 0.0f ? nz : nz + 1);
        gv_wall_at wall = {tb, u, mat, face, plane};
        if (!(lo < hi)) {
            if (v->ext.seen) { v->ext.seen[bi] = 1; v->part->units += TC_COST_GRID_SEEN; }
            int a = gv_row(gv_yat(v, ec, tb, et)), b = gv_row(gv_yat(v, ec, tb, eb));
            int s0 = imax(a, w.yt), s1 = imin(b, w.yb);
            int side = tc_grid_portal_at(g, nx, nz, face);
            if (side >= 0) through(v, r, cam, (crossing){side, s0, s1, 0, tb, tb, wall, {0}});
            else { note_wall(v, r, s0, tb); gv_wall(v, (gv_rows){X, s0, s1}, cam, wall); }
            closed(r, cam, tb);
            return;
        }
        if (ebb > eb) {
            int a = gv_row(gv_yat(v, ec, tb, lo)), b = gv_row(gv_yat(v, ec, tb, eb));
            note_wall(v, r, imax(a, w.yt), tb);
            gv_wall(v, (gv_rows){X, imax(a, w.yt), imin(b, w.yb)}, cam, wall);
            if (a < w.yb) w.yb = imax(a, w.yt);
        }
        if (etb < et) {
            int a = gv_row(gv_yat(v, ec, tb, et)), b = gv_row(gv_yat(v, ec, tb, hi));
            note_wall(v, r, imax(a, w.yt), tb);
            gv_wall(v, (gv_rows){X, imax(a, w.yt), imin(b, w.yb)}, cam, wall);
            if (b > w.yt) w.yt = imin(b, w.yb);
        }
        tc_gd_add(X, cam->key, tb, w.yt, w.yb);
        cx = nx; cz = nz; t = tb;
    }
    if (w.yt < w.yb) { gv_fill(v, (gv_rows){X, w.yt, w.yb}); closed(r, cam, t); }
}

typedef struct { const gv *v; tc_vcam cam; float t0; int cx, cz, parts; gv_part part[TC_PAR_MAX]; } grid_job;

static void part_run(void *ctx, int part) {
    grid_job *j = ctx;
    gv v = *j->v;
    v.part = &j->part[part];
    memset(v.part, 0, sizeof *v.part);
    for (int X = v.x0; X < v.x1; X += v.cw) {
        if (!tc_par_mine(X, part, j->parts)) continue;
        float a = ((float)X + 0.5f * (float)v.cw - v.c->v[CAM_CX]) / v.f;
        ray r = {(j->cam.fx + a * j->cam.rx) * v.invK, (j->cam.fz + a * j->cam.rz) * v.invK, X, 0, -1};
        v.part->noted = 0;
        walk(&v, &r, &j->cam, (stage){j->cx, j->cz, j->t0, {v.ytop, v.ybot}});
        if (v.edges) gv_edge_end(&v, X);
        if (!v.part->noted) for (int i = 0; i < v.cw && X + i < v.x1; i++) tc_col_set(X + i, TC_COL_NONE, -1.0f);
    }
}

int tc_gridview(const tc_grid *given, const tc_cam *c, const char **why) {
    tc_grid view_grid = *given;
    const tc_grid *g = &view_grid;
    if (tc_grid_check(g, why)) return -1;
    if (!(c->v[CAM_TILT_C] > 0.05f)) { *why = "gridview: the tilt must be less than about 87 degrees"; return -1; }
    if (g->pats.len < 8) { *why = "gridview: pats must be a u16 array of 4 patterns per material"; return -1; }
    for (int i = 0, np = tc_grid_portals(g); i < np; i++) {
        float k = ldf(&g->portals, (size_t)i * GRID_PORTAL_FIELDS + 8);
        if (k > 0.0f && !(k > c->v[CAM_CELL] * 0.999f && k < c->v[CAM_CELL] * 1.001f)) { *why = "gridview: field 8 of a portal record (meters per cell) must equal CAM_CELL"; return -1; }
    }
    const int texmat = (int)c->v[CAM_TEXMAT], texw = (int)c->v[CAM_TEXW], texh = (int)c->v[CAM_TEXH], texcb = (texh + 7) / 8;
    if (texmat >= 1) {
        if (texw < 1 || texw > 256 || texh < 1 || texh > 256) { *why = "gridview: the camera's texw and texh must be 1..256 when texmat is set"; return -1; }
        if (g->tex.len < (size_t)texw * (size_t)texcb) { *why = "gridview: tex must hold at least one bitmap of texw * ceil(texh / 8) bytes"; return -1; }
    }
    if (g->seen && g->nseen < (size_t)g->w * (size_t)g->h) { *why = "gridview: seen must be a u8 array of w*h"; return -1; }
    if (!tc_arena_lease(TC_LEASE_DEPTH) || (((int)c->v[CAM_FLAGS] & COL_EDGES) && !tc_arena_lease(TC_LEASE_EDGE))) { *why = "gridview: not enough memory for its records (the program holds the rest of its memory)"; return -1; }
    static grid_job job;
    gv v = {g, c, c->v[CAM_FOCAL], c->v[CAM_CY] - c->v[CAM_FOCAL] * c->v[CAM_TILT_S] / c->v[CAM_TILT_C], c->v[CAM_CELL], 1.0f / c->v[CAM_CELL],
            1.0f / (c->v[CAM_DTEX] > 0.0f ? c->v[CAM_DTEX] : 0.25f), {0}, c->v[CAM_TMAX] > 0.0f ? c->v[CAM_TMAX] : 1.0e4f,
            tc.clip_x0, tc.clip_x1, c->v[CAM_CW] >= 1.0f ? (int)c->v[CAM_CW] : g->seen ? 1 : gv_auto_cw(), tc.clip_y0, tc.clip_y1,
            c->v[CAM_NIGHT] >= 0.0f ? (int)c->v[CAM_NIGHT] & 0xFFFF : -1, c->v[CAM_RECURSE] < 0.0f ? 0 : c->v[CAM_RECURSE] > GRID_MAX_RECURSE ? GRID_MAX_RECURSE : (int)c->v[CAM_RECURSE],
            ((int)c->v[CAM_FLAGS] & COL_EDGES) != 0, {0}, NULL, 0, {0}};
    if (texmat >= 1) {
        const float texs = c->v[CAM_TEXS] > 0.0f ? c->v[CAM_TEXS] : c->v[CAM_CELL] / (float)texw;
        v.ext.tex = g->tex.p; v.ext.texmat = texmat; v.ext.texw = texw; v.ext.texh = texh; v.ext.texcb = texcb; v.ext.tex_inv = 1.0f / texs;
        v.ext.ntex = (int)(g->tex.len / ((size_t)texw * (size_t)texcb));
    }
    v.ext.flat = ((int)c->v[CAM_FLAGS] & COL_FLAT) != 0;
    v.ext.seen = g->seen;
    if (gv_panels_load(&view_grid, why)) return -1;
    float e = c->sun[0], n = c->sun[1], u = c->sun[2];
    float lit[6] = {e, n, -e, -n, u, -u};
    for (int i = 0; i < 6; i++) {
        v.lit[i] = lit[i] > 0.0f ? lit[i] : 0.0f;
        float sh = (1.0f - v.lit[i]) * 4.0f;
        v.shade[i] = sh < 0.0f ? 0 : sh >= 3.0f ? 3 : (int)sh;
    }
    tc_col_load_pats(&g->pats);
    if (v.x1 <= v.x0 || v.ybot <= v.ytop) return 0;
    uint32_t units0 = tc_chip_acc.pixels;
    tc_chip_acc.pixels += TC_COST_GRID_CALL;
    tc_gd_begin(g, v.x0, v.cw);
    tc_col_begin();
    tc_vcam_make(c, &job.cam);
    job.v = &v; job.t0 = c->v[CAM_T0] > 0.05f ? c->v[CAM_T0] : 0.05f;
    job.cx = (int)floorf(job.cam.px); job.cz = (int)floorf(job.cam.pz);
    v.stripes = tc_par_stripes_ok(v.cw, v.x0);
    job.parts = v.stripes ? tc_par_parts() : 1;
    tc_par_run(part_run, &job, job.parts);
    uint32_t units[TC_PAR_MAX], joined = 0;
    for (int i = 0; i < job.parts; i++) { units[i] = job.part[i].units; tc_gv_painted += job.part[i].painted; }
    tc_par_charge(units, job.parts);
    if (v.edges && v.stripes) { gv_edge_join(&v, &joined); tc_chip_acc.pixels += joined; }
    if (c->v[CAM_CW] < 1.0f && !g->seen) gv_auto_note(tc_chip_acc.pixels - units0);
    return 0;
}

uint32_t tc_gv_painted;

static uint16_t pattern(const gv *v, int mat, int face) {
    int m = mat - 1;
    m = m < 0 ? 0 : m >= tc_col_pk ? tc_col_pk - 1 : m;
    return tc_col_ptab[m][v->shade[face]];
}
static inline int ifl(float x) { int i = (int)x; return i - (x < (float)i); }
static inline int paper(uint16_t pat, int tx, int ty) { return (pat >> (15 - ((ty & 3) * 4 + (tx & 3)))) & 1; }

void gv_pixel(const gv *v, int x, int y, int ink) {
    for (int i = 0; i < v->cw && x + i < v->x1; i++) tc_col_put(x + i, y, ink);
}
#define put gv_pixel

int gv_ink(const gv *v, int mat, int face, int tx, int ty) { return !paper(pattern(v, mat, face), tx, ty); }

static void vrun(const gv *v, int x, int y0, int y1, int ink) {
    for (int i = 0; i < v->cw && x + i < v->x1; i++) {
        int X = x + i;
        if (!tc.plain) { for (int y = y0; y < y1; y++) tc_put_screen(X, y, ink); continue; }
        const size_t stride = (size_t)tc.stride;
        uint8_t *p = tc.fbp + (size_t)y0 * stride + (size_t)(X >> 3), m = (uint8_t)(0x80 >> (X & 7)), keep = (uint8_t)~m;
        if (ink) for (int y = y0; y < y1; y++, p += stride) *p |= m; else for (int y = y0; y < y1; y++, p += stride) *p &= keep;
    }
}

#include "gfx_grid_wall.inc"

void gv_plane(const gv *v, gv_rows r, const tc_vcam *cam, gv_plane_at p) {
    int r0 = r.r0, r1 = r.r1;
    if (r1 <= r0) return;
    uint16_t pat = pattern(v, p.mat, p.face);
    v->part->painted += (uint32_t)(r1 - r0);
    if (v->edges) gv_piece(v, r0, r1, gv_id_plane(cam->key, p.face, p.h));
    if (v->ext.flat) { v->part->units += (uint32_t)(r1 - r0) * TC_COST_GRID_FLAT_PIXEL; flat_rows(v, r, pat); return; }
    float dh = cam->hs * (p.h - cam->h), s = v->K * v->dtex_inv;
    v->part->units += (uint32_t)(r1 - r0) * (TC_COST_GRID_PLANE_PIXEL + (uint32_t)v->cw * TC_COST_GRID_PLANE_PUT);
    for (int y = r0; y < r1; y++) {
        float m = (v->hor - ((float)y + 0.5f)) / v->f, t = m != 0.0f ? dh / m : 0.0f;
        put(v, r.x, y, !paper(pat, ifl((cam->px + t * p.dcx) * s), ifl((cam->pz + t * p.dcz) * s)));
    }
}

void gv_fill(const gv *v, gv_rows r) {
    int r0 = r.r0, r1 = r.r1;
    if (r1 <= r0) return;
    v->part->painted += (uint32_t)(r1 - r0);
    if (v->edges) gv_piece(v, r0, r1, 0);
    v->part->units += (uint32_t)(r1 - r0) * (uint32_t)v->cw * TC_COST_GRID_PLANE_PUT;
    for (int y = r0; y < r1; y++)
        for (int i = 0; i < v->cw && r.x + i < v->x1; i++) tc_col_put(r.x + i, y, v->fill >= 0 && !((v->fill >> (15 - ((y & 3) * 4 + ((r.x + i) & 3)))) & 1));
}
#undef put

int gv_open_wall(const gv *v, const tc_vcam *cam, gv_ray r, int side, gv_rows rows, gv_wall_at w, int *a, int *b) {
    tc_open o;
    float lo, hi;
    *a = rows.r0; *b = rows.r1;
    tc_grid_opening(v->g, side, &o);
    if (!o.cut) return 1;
    float ec = cam->hs * cam->h, a_across = (cam->px + w.t * r.dcx - o.cx) * o.rx + (cam->pz + w.t * r.dcz - o.cz) * o.rz;
    if (!tc_open_span(&o, a_across, &lo, &hi) || !(lo < hi)) { gv_wall(v, rows, cam, w); return 0; }
    float e0 = cam->hs > 0.0f ? lo : -hi, e1 = cam->hs > 0.0f ? hi : -lo;
    *a = imax(rows.r0, imin(rows.r1, gv_row(gv_yat(v, ec, w.t, e1)))); *b = imax(*a, imin(rows.r1, gv_row(gv_yat(v, ec, w.t, e0))));
    gv_wall(v, (gv_rows){rows.x, rows.r0, *a}, cam, w); gv_wall(v, (gv_rows){rows.x, *b, rows.r1}, cam, w);
    return *a < *b;
}

int gv_open_plane(const gv *v, const tc_vcam *cam, gv_ray r, int side, gv_rows rows, float t, float tb, gv_plane_at p, int *a, int *b) {
    tc_open o;
    float t0 = t, t1 = tb, u0, u1;
    *a = rows.r0; *b = rows.r1;
    tc_grid_opening(v->g, side, &o);
    if (!o.cut) return 1;
    float dx = cam->px - o.cx, dz = cam->pz - o.cz;
    if (!tc_open_line(&o, dx * o.rx + dz * o.rz, dx * o.ux + dz * o.uz, r.dcx * o.rx + r.dcz * o.rz, r.dcx * o.ux + r.dcz * o.uz, &u0, &u1)) { gv_plane(v, rows, cam, p); return 0; }
    if (u0 > t0) t0 = u0;                                              /* A line wholly before or after the cell's span gives swapped depths: both rows clamp to the same edge, so nothing opens. */
    if (u1 < t1) t1 = u1;
    float ec = cam->hs * cam->h, e = cam->hs * p.h, ya = gv_yat(v, ec, t0, e), yb = gv_yat(v, ec, t1, e);
    *a = imax(rows.r0, imin(rows.r1, gv_row(ya < yb ? ya : yb))); *b = imax(*a, imin(rows.r1, gv_row(ya < yb ? yb : ya)));
    gv_plane(v, (gv_rows){rows.x, rows.r0, *a}, cam, p); gv_plane(v, (gv_rows){rows.x, *b, rows.r1}, cam, p);
    return *a < *b;
}

/* A mixed portal pair (wall to floor or ceiling) turns the view out of the column's vertical plane, so its face rows are cast per pixel. */
static inline int iround(float x) { return ifl(x + 0.5f); }

void gv_mixed_ctx(const gv *v, const gv_cross *x, gv_mctx *c) { tc_grid_side(v->g, x->side, &c->m); tc_grid_exit(v->g, x->side, &c->ex, &c->ez, &c->ef); }

int gv_mixed_cast(const gv *v, const tc_vcam *cam, const gv_cross *x, const gv_mctx *c, int y, float *o, float *td_out) {
    float mh = cam->hs * (v->hor - ((float)y + 0.5f)) / v->f, td = x->t;
    if (!x->wall) { td = mh != 0.0f ? (x->ph - cam->h) / mh : x->t; if (!(td > x->t)) td = x->t; }
    float px = cam->px + td * x->dcx, pz = cam->pz + td * x->dcz, h = x->wall ? cam->h + td * mh : x->ph, vx = x->dcx, vz = x->dcz, vh = mh;
    tc_side_apply(&c->m, 0, &px, &pz, &h); tc_side_apply(&c->m, 1, &vx, &vz, &vh);
    px = px < (float)c->ex ? (float)c->ex : px > (float)(c->ex + 1) ? (float)(c->ex + 1) : px;
    pz = pz < (float)c->ez ? (float)c->ez : pz > (float)(c->ez + 1) ? (float)(c->ez + 1) : pz;
    *td_out = td;
    return tc_grid_ray_from(v->g, px, pz, h, vx, vz, vh, v->tmax - td, c->ex, c->ez, c->ef >= 4 ? c->ef : -1, x->left, tc_grid_key(cam->key, x->side), o);
}

void gv_mixed(const gv *v, const tc_vcam *cam, gv_rows r, gv_cross x) {
    const tc_grid *g = v->g;
    gv_mctx c;
    if (r.r1 <= r.r0) return;
    gv_mixed_ctx(v, &x, &c);
    tc_gm_add(r.x, cam, &x, r.r0, r.r1);
    v->part->painted += (uint32_t)(r.r1 - r.r0);
    v->part->units += (uint32_t)(r.r1 - r.r0) * TC_COST_GRID_RAY;
    uint32_t run_id = 0;
    int run0 = r.r0;
    for (int y = r.r0; y < r.r1; y++) {
        float o[GRID_OUT_FIELDS], td;
        int hit = gv_mixed_cast(v, cam, &x, &c, y, o, &td);
        uint32_t id = 0;
        int ink = v->fill >= 0 && !((v->fill >> (15 - ((y & 3) * 4 + (r.x & 3)))) & 1);
        if (hit) {
            int face = (int)o[0] - 1, cx = (int)o[2], cz = (int)o[3], mat = g->mats.p[((size_t)cz * (size_t)g->w + (size_t)cx) * 6 + (size_t)face];
            float K = v->K;
            if (face < 4) {
                float u = (face == GRID_E || face == GRID_W ? o[5] : o[4]) * K;
                ink = gv_ink(v, mat, face, ifl(u * v->dtex_inv), ifl(o[6] * v->dtex_inv));
                id = gv_id_wall((uint32_t)o[8] * 31u + 1u, face, iround(face == GRID_E || face == GRID_W ? o[4] : o[5]));
            } else {
                float s = K * v->dtex_inv;
                ink = gv_ink(v, mat, face, ifl(o[4] * s), ifl(o[5] * s));
                id = gv_id_plane((uint32_t)o[8] * 31u + 1u, face, o[6]);
            }
        }
        gv_pixel(v, r.x, y, ink);
        if (v->edges && y > run0 && id != run_id) { gv_piece(v, run0, y, run_id); run0 = y; }
        run_id = id;
    }
    if (v->edges) gv_piece(v, run0, r.r1, run_id);
}

/* Each plane has one surface id, so no edge lines appear inside a plane. gv_edge_join draws the edges between stripes later. */
_Static_assert(sizeof(gv_stripe) == TC_EDGE_STRIPE_BYTES, "arena.h: TC_EDGE_STRIPE_BYTES");
#define bnd ((gv_stripe *)tc_arena_leased(TC_LEASE_EDGE))

uint32_t gv_id_wall(uint32_t key, int face, int plane) { return key * 0x9E3779B1u ^ (uint32_t)(face + 1) * 0x85EBCA6Bu ^ (uint32_t)(plane + 5000) * 0xC2B2AE35u ^ 0x1u; }
uint32_t gv_id_plane(uint32_t key, int face, float h) {
    int cm = (int)(h * 100.0f + (h < 0.0f ? -0.5f : 0.5f));
    return key * 0x9E3779B1u ^ (uint32_t)(face + 1) * 0x85EBCA6Bu ^ (uint32_t)(cm + 100000) * 0x27D4EB2Fu ^ 0x2u;
}

void gv_edge_reset(gv_part *p) { p->ncur = p->nprev = 0; }
void gv_piece(const gv *v, int r0, int r1, uint32_t id) { gv_part *p = v->part; if (r1 > r0 && p->ncur < GV_MAX_PIECES) p->cur[p->ncur++] = (gv_pc){r0, r1, id}; }

static void ink(const gv *v, int x, int y, int n, uint32_t *units) { for (int i = 0; i < n && x + i < v->x1; i++) tc_col_put(x + i, y, 1); *units += (uint32_t)n; }

static void vertical(const gv *v, int x, const gv_pc *a, int na, const gv_pc *b, int nb, uint32_t *units) {
    for (int i = 0; i < na; i++)
        for (int j = 0; j < nb; j++) {
            int r0 = a[i].r0 > b[j].r0 ? a[i].r0 : b[j].r0, r1 = a[i].r1 < b[j].r1 ? a[i].r1 : b[j].r1;
            if (r0 < r1 && a[i].id != b[j].id) for (int y = r0; y < r1; y++) ink(v, x, y, 1, units);
        }
}

void gv_edge_end(const gv *v, int x) {
    gv_part *p = v->part;
    gv_pc *cur = p->cur;
    int ncur = p->ncur;
    for (int i = 1; i < ncur; i++) { gv_pc q = cur[i]; int j = i; for (; j > 0 && cur[j - 1].r0 > q.r0; j--) cur[j] = cur[j - 1]; cur[j] = q; }
    p->units += (uint32_t)ncur * TC_COST_GRID_PIECE;
    for (int i = 0; i + 1 < ncur; i++)
        if (cur[i].r1 == cur[i + 1].r0 && cur[i].id != cur[i + 1].id) ink(v, x, cur[i + 1].r0, v->cw, &p->units);
    const int s = x >> 3, head = v->stripes && (x & 7) == 0 && x != v->x0, tail = v->stripes && (((x + v->cw) & 7) == 0 || x + v->cw >= v->x1);
    if (head) {
        memcpy(bnd[s].head, cur, (size_t)ncur * sizeof(gv_pc));
        bnd[s].nhead = ncur; bnd[s].has_head = 1;
    } else vertical(v, x, cur, ncur, p->prev, p->nprev, &p->units);
    if (tail) { memcpy(bnd[s].tail, cur, (size_t)ncur * sizeof(gv_pc)); bnd[s].ntail = ncur; }
    memcpy(p->prev, cur, (size_t)ncur * sizeof(gv_pc));
    p->nprev = ncur; p->ncur = 0;
}

void gv_edge_join(const gv *v, uint32_t *units) {
    for (int s = v->x0 >> 3; s <= (v->x1 - 1) >> 3 && s < (tc_board_now()->w / 8 + 1); s++) {
        if (!bnd[s].has_head) continue;
        bnd[s].has_head = 0;
        if (s > 0) vertical(v, s << 3, bnd[s].head, bnd[s].nhead, bnd[s - 1].tail, bnd[s - 1].ntail, units);
    }
}
#undef bnd

_Static_assert(GD_CAP * (sizeof(float) + 3 * sizeof(uint16_t)) + GM_CAP * sizeof(gv_mix) + 2 == TC_DEPTH_COL_BYTES, "arena.h: TC_DEPTH_COL_BYTES");
#define DW (tc_board_now()->w)
#define GD_AT(type, off) ((type (*)[GD_CAP])(tc_arena_leased(TC_LEASE_DEPTH) + (off)))
#define gd_t GD_AT(float, 0)
#define gd_yt GD_AT(int16_t, (size_t)DW * GD_CAP * 4)
#define gd_yb GD_AT(int16_t, (size_t)DW * GD_CAP * 6)
#define gd_key GD_AT(uint16_t, (size_t)DW * GD_CAP * 8)
#define gd_n (tc_arena_leased(TC_LEASE_DEPTH) + (size_t)DW * (TC_DEPTH_COL_BYTES - 2))
static TC_STATE int gd_x0, gd_cw = 1;
static uint32_t gd_epoch, gd_frame;
static int gd_live;

#define gm_n (gd_n + DW)
static tc_grid gm_g;
void tc_gd_begin(const tc_grid *g, int x0, int cw) { memset(gd_n, 0, (size_t)DW * 2); gm_g = *g; gd_x0 = x0; gd_cw = cw < 1 ? 1 : cw; gd_epoch = tc_cls_epoch; gd_frame = tc_frame(); gd_live = 1; }
static int fresh(void) { return gd_live && tc_arena_leased(TC_LEASE_DEPTH) && gd_epoch == tc_cls_epoch && gd_frame == tc_frame(); }     /* The record and the arrays of gm_g are valid for this frame only, until a cls or an update. memory.grow may move a WASM program's arrays. */
static int block(int x) { int b = (x - gd_x0) / gd_cw; return x < gd_x0 || b >= DW ? -1 : b; }

void tc_gd_add(int x, uint32_t key, float t, int yt, int yb) {
    int b = block(x), n;
    if (b < 0) return;
    n = gd_n[b];
    if (n && gd_key[b][n - 1] == key && gd_yt[b][n - 1] == yt && gd_yb[b][n - 1] == yb) return;
    if (n == GD_CAP) n--;                              /* A full list overwrites the last entry, which can only hide more. */
    gd_t[b][n] = t; gd_yt[b][n] = (int16_t)yt; gd_yb[b][n] = (int16_t)yb; gd_key[b][n] = (uint16_t)key;
    gd_n[b] = (uint8_t)(n + 1);
}

int tc_gd_rows(int x, uint32_t key, float t, int *yt, int *yb) {
    int b = block(x), found = -1;
    if (b < 0 || !fresh()) return 0;
    for (int i = 0; i < gd_n[b]; i++) if (gd_key[b][i] == (uint16_t)key && gd_t[b][i] <= t) found = i;
    if (found < 0) return 0;
    *yt = gd_yt[b][found]; *yb = gd_yb[b][found];
    return 1;
}

_Static_assert((int)TC_OPENINGS >= (int)GD_CAP, "cols.h: TC_OPENINGS");
int tc_gd_open(int x, tc_opening *o) {                 /* Only the camera's own frame counts: everything seen through a portal is behind the portal's wall. */
    const int b = block(x);
    int n = 0;
    if (!fresh()) return -1;
    if (o && b >= 0) for (int i = 0; i < gd_n[b]; i++) if (!gd_key[b][i]) o[n++] = (tc_opening){ gd_t[b][i], gd_yt[b][i], gd_yb[b][i] };
    return n;
}

/* Record of mixed portal pair regions. Sprites seen through these regions are clipped by casting the rays again from this record. */
#define gm_e ((gv_mix (*)[GM_CAP])(tc_arena_leased(TC_LEASE_DEPTH) + (size_t)DW * GD_CAP * 10))
void tc_gm_add(int x, const tc_vcam *cam, const gv_cross *c, int r0, int r1) {
    int b = block(x);
    if (b < 0 || gm_n[b] >= GM_CAP) return;
    gm_e[b][gm_n[b]++] = (gv_mix){*cam, *c, r0, r1};
}
int tc_gm_count(int x) { int b = block(x); return b < 0 || !fresh() ? 0 : gm_n[b]; }
const gv_mix *tc_gm_get(int x, int i) { return &gm_e[block(x)][i]; }
const tc_grid *tc_gm_grid(void) { return fresh() ? &gm_g : NULL; }
void tc_gm_recheck(void) { const char *why; if (fresh() && tc_grid_check(&gm_g, &why)) gd_live = 0; }      /* The program may write the arrays between calls. If the portals become invalid, the record of the picture is dropped. */
#undef DW
#undef GD_AT
#undef gd_t
#undef gd_yt
#undef gd_yb
#undef gd_key
#undef gd_n
#undef gm_n
#undef gm_e

/* CAM_CW = 0: the narrowest width of 1, 2, 4 or 8 predicted to fit the frame. Widening is immediate. Narrowing needs a margin to prevent flicker. */
enum { START = 4 };
static const float FIT = 0.6f, ROOM = 0.45f;

int gv_pick_width(float load, float share, int cur) {
    if (!(share > 0.0f) || !(load > 0.0f)) return cur;
    if (share > load) share = load;
    for (int n = 1; n < 8; n *= 2) {
        float predicted = load - share + share * (float)cur / (float)n;
        if (predicted <= (n < cur ? ROOM : FIT)) return n;
    }
    return 8;
}

/* frame counts updates (tc_frame), because a game may call cls 0, 1 or 2 times a frame */
static gv_auto st;

int gv_auto_step(gv_auto *a, uint32_t frame, float load_us, float period_us) {
    if (!a->live || frame != a->frame) {
        int fresh = a->live && frame == a->frame + 1u;
        a->width = fresh ? gv_pick_width(load_us / period_us, a->us / period_us, a->width) : START;
        a->us = 0.0f; a->frame = frame; a->live = 1;
    }
    return a->width;
}
void gv_auto_add(gv_auto *a, float us) { a->us += us; }

int gv_auto_cw(void) { return gv_auto_step(&st, tc_frame(), (float)tc_chip_frame_cost().total_us, 1.0e6f / (float)tc_fps()); }
void gv_auto_note(uint32_t units) { gv_auto_add(&st, (float)units * (float)tc_chip_coeff_ns(TC_CHIP_PIXEL) / 1000.0f); }
