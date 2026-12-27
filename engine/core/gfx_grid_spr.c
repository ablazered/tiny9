/* gridspr() record: bits (1 quad, 2 flip x, 4 flip y, 8 portal copies), key, sheet, sx, sy, sw, sh, x, z (cells), h0, w, h (m), ux, uz */
#pragma STDC FP_CONTRACT OFF
#include <math.h>
#include "col_px.h"
#include "grid_int.h"
#include "gfx_cost.h"
#include "sheet.h"

typedef struct {
    const tc_cam *c; tc_vcam cam;
    float ex, ez, sx, sz, h0, h1, f, hor, invK;
    uint32_t key;
    int sheet_x, sheet_y, sw, sh, flip_x, flip_y, x0, x1;
    int16_t (*opaque)[2];                                       /* First and last non-clear texel row of each source column, -1: not scanned yet */
} spr;
enum { SPR_COLS = 256 };

static inline int imax(int a, int b) { return a > b ? a : b; }
static inline float cross2(float ax, float az, float bx, float bz) { return ax * bz - az * bx; }

static void opaque_rows(const spr *s, int px, int *f, int *l) {
    int c = px - s->sheet_x;
    *f = 0; *l = s->sh - 1;
    if (c < 0 || c >= SPR_COLS) return;
    int16_t *e = s->opaque[c];
    if (e[0] < 0) {
        e[0] = (int16_t)s->sh; e[1] = -1;
        for (int y = 0; y < s->sh; y++) if (!tc_sheet_is_clear(tc_sheet_get(px, s->sheet_y + y))) { if (y < e[0]) e[0] = (int16_t)y; e[1] = (int16_t)y; }
        tc_chip_acc.pixels += GV_COST_SPR_SCAN * (uint32_t)s->sh;
    }
    *f = e[0]; *l = e[1];
}

static void trim_rows(const spr *s, int px, float ya, float span, int oy, int *r0, int *r1) {
    int f, l;
    opaque_rows(s, px, &f, &l);
    if (f > l) { *r1 = *r0; return; }
    float a = (float)f / (float)s->sh, b = (float)(l + 1) / (float)s->sh;
    if (s->flip_y) { float t = 1.0f - a; a = 1.0f - b; b = t; }
    float y0 = ya + a * span, y1 = ya + b * span;
    if (y0 > y1) { float t = y0; y0 = y1; y1 = t; }
    int t0 = gv_row(y0) + oy - 1, t1 = gv_row(y1) + oy + 1;
    if (t0 > *r0) *r0 = t0;
    if (t1 < *r1) *r1 = t1;
}

static int hit(const spr *s, int X, float *t, float *k) {
    float a = ((float)X + 0.5f - s->c->v[CAM_CX]) / s->f;
    float dx = (s->cam.fx + a * s->cam.rx) * s->invK, dz = (s->cam.fz + a * s->cam.rz) * s->invK;
    float den = cross2(dx, dz, s->sx, s->sz), wx = s->ex - s->cam.px, wz = s->ez - s->cam.pz;
    if (!(den > 1e-12f || den < -1e-12f)) return 0;
    *t = cross2(wx, wz, s->sx, s->sz) / den; *k = cross2(wx, wz, dx, dz) / den;
    return *t > 0.05f && *k >= 0.0f && *k < 1.0f;
}

static int texel(const spr *s, int r, int oy, float ya, float span, int px) {
    float vv = ((float)(r - oy) + 0.5f - ya) / span;
    if (s->flip_y) vv = 1.0f - vv;
    return tc_sheet_get(px, s->sheet_y + (int)(vv * (float)s->sh));
}

/* Wall and floor/ceiling pair regions: the pixel ray must pass the pair in front of the sprite and hit nothing before the sprite. */
static int ray_sees(const spr *s, const gv *v, const gv_mix *m, const gv_mctx *c, int r, float t) {
    float o[GRID_OUT_FIELDS], td;
    gv_mixed_cast(v, &m->cam, &m->x, c, r, o, &td);
    tc_chip_acc.pixels += TC_COST_GRID_RAY;
    uint16_t first = (uint16_t)tc_grid_key(m->cam.key, m->x.side), last = (uint16_t)(uint32_t)o[8];
    return ((uint16_t)s->key == first || (uint16_t)s->key == last) && t > td && t < td + o[1];
}

static void pass(const spr *s, const gv *v, int ox, int oy, int ring) {
    for (int X = s->x0 - 1; X < s->x1 + 1; X++) {
        float t, k;
        if (X < v->x0 || X >= v->x1) continue;
        int Xs = X - ox, yt, yb;
        if (!hit(s, Xs, &t, &k)) continue;
        float ya = v->hor - v->f * (s->h1 - s->cam.h) / t, yz = v->hor - v->f * (s->h0 - s->cam.h) / t;
        float lo = ya < yz ? ya : yz, hi = ya < yz ? yz : ya, span = yz - ya;
        if (!(hi - lo > 1e-4f)) continue;
        int r0 = gv_row(lo) + oy, r1 = gv_row(hi) + oy, px = s->sheet_x + (int)((s->flip_x ? 1.0f - k : k) * (float)s->sw);
        trim_rows(s, px, ya, span, oy, &r0, &r1);
        if (tc_gd_rows(X, s->key, t, &yt, &yb)) {
            if (r0 < yt) r0 = yt;
            if (r1 > yb) r1 = yb;
            tc_chip_acc.pixels += TC_COST_GRIDSPR_COLUMN + (uint32_t)(r1 > r0 ? r1 - r0 : 0);
            for (int r = r0 < v->ytop ? v->ytop : r0; r < r1 && r < v->ybot; r++) { int cls = texel(s, r, oy, ya, span, px); if (!tc_sheet_is_clear(cls)) tc_col_put(X, r, ring ? 0 : cls == SHEET_INK); }
            continue;
        }
        for (int i = 0, n = tc_gm_count(X); i < n; i++) {
            const gv_mix *m = tc_gm_get(X, i);
            gv_mctx c;
            gv_mixed_ctx(v, &m->x, &c);
            tc_chip_acc.pixels += TC_COST_GRIDSPR_COLUMN;
            for (int r = imax(imax(r0, m->r0), v->ytop); r < r1 && r < m->r1 && r < v->ybot; r++) {
                int cls = texel(s, r, oy, ya, span, px);
                if (tc_sheet_is_clear(cls) || !ray_sees(s, v, m, &c, r, t)) continue;
                tc_col_put(X, r, ring ? 0 : cls == SHEET_INK); tc_chip_acc.pixels++;
            }
        }
    }
}

static void draw(const float *rec, const gv *v, const tc_cam *c, const tc_vcam *root, int16_t (*cache)[2]) {
    int bits = (int)rec[0], sheet = (int)rec[2];
    float width = rec[10] * v->invK, ux = bits & 1 ? rec[12] : root->rx, uz = bits & 1 ? rec[13] : root->rz;
    spr s = {c, *root, rec[7] - 0.5f * width * ux, rec[8] - 0.5f * width * uz, width * ux, width * uz, rec[9], rec[9] + rec[11], v->f, v->hor, v->invK, (uint32_t)rec[1],
             (int)rec[3], (int)rec[4], (int)rec[5] > 0 ? (int)rec[5] : 1, (int)rec[6] > 0 ? (int)rec[6] : 1, (bits >> 1) & 1, (bits >> 2) & 1, v->x0, v->x1, cache};
    float ax, ay, ad, bx, by, bd;
    if (tc_vcam_project(c, root, s.ex, s.ez, s.h0, &ax, &ay, &ad) && tc_vcam_project(c, root, s.ex + s.sx, s.ez + s.sz, s.h0, &bx, &by, &bd) && ad > 0.1f && bd > 0.1f) {
        float lo = ax < bx ? ax : bx, hi = ax < bx ? bx : ax;
        s.x0 = lo < -1.0e6f ? -1000000 : (int)floorf(lo); s.x1 = hi > 1.0e6f ? 1000000 : (int)ceilf(hi) + 1;
    }
    tc_chip_acc.pixels += TC_COST_GRIDSPR_ITEM;
    if (sheet >= 0 && sheet != tc_sheet_index() && tc_sheet_select(sheet) != SHEET_OK) return;
    if (tc.outline && tc.drawmode == TC_DRAW_INK) {
        static const int RING[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
        for (int j = 0; j < 4; j++) pass(&s, v, RING[j][0], RING[j][1], 1);
    }
    pass(&s, v, 0, 0, 0);
}

static void through_sides(const float *rec, const gv *v, const tc_cam *c, const tc_vcam *root, int16_t (*cache)[2]) {
    const tc_grid *g = tc_gm_grid();
    if (!g) return;
    for (int side = 0, ns = 2 * tc_grid_portals(g); side < ns; side++) {
        float chain = (float)side, p[5], d[5], r2[GRID_SPR_FIELDS];
        memcpy(r2, rec, sizeof r2);
        tc_grid_transform(g, &chain, 1, 1, 0, rec[7], rec[8], rec[9], p);
        tc_grid_transform(g, &chain, 1, 1, 1, rec[12], rec[13], 0.0f, d);
        r2[0] = (float)((int)rec[0] & ~8); r2[1] = (float)tc_grid_key(0, side);
        r2[7] = p[0]; r2[8] = p[1]; r2[9] = p[2]; r2[11] = rec[11] * p[4];
        if (!((int)rec[0] & 1) || !(d[0] * d[0] + d[1] * d[1] > 1.0e-6f)) r2[12] = 1.0f, r2[13] = 0.0f; else r2[12] = d[0], r2[13] = d[1];
        tc_chip_acc.pixels += TC_COST_GRIDSPR_ITEM;
        draw(r2, v, c, root, cache);
    }
}

int tc_gridspr(const float *rec, int n, const tc_cam *c) {
    int saved = tc_sheet_index();
    tc_vcam root;
    tc_gm_recheck();
    gv v = {tc_gm_grid(), c, c->v[CAM_FOCAL], c->v[CAM_CY] - c->v[CAM_FOCAL] * c->v[CAM_TILT_S] / c->v[CAM_TILT_C], c->v[CAM_CELL], 1.0f / c->v[CAM_CELL], 0, {0}, c->v[CAM_TMAX] > 0.0f ? c->v[CAM_TMAX] : 1.0e4f,
            tc.clip_x0, tc.clip_x1, 1, tc.clip_y0, tc.clip_y1, -1, 0, 0, {0}, NULL, 0, {0}};
    tc_vcam_make(c, &root);
    tc_chip_acc.pixels += TC_COST_GRIDSPR_CALL;
    static int16_t cache[SPR_COLS][2];
    for (int i = 0; i < n; i++, rec += GRID_SPR_FIELDS) {
        memset(cache, 0xFF, sizeof cache);
        draw(rec, &v, c, &root, cache);
        if ((int)rec[0] & 8) through_sides(rec, &v, c, &root, cache);
    }
    tc_sheet_select(saved);
    return 0;
}
