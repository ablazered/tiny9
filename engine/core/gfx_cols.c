#pragma STDC FP_CONTRACT OFF
#include <math.h>
#include "cols.h"
#include "gfx_cost.h"
#include "col_px.h"
#include "cols_inl.h"
#include "arena.h"
#include "terrain_view.h"
#include "terrain_run.h"

int tc_cam_parse(const tc_bytes *raw, tc_cam *c, const char **why) {
    memset(c, 0, sizeof *c);
    size_t n = raw->len / 4 < CAM_FIELDS ? raw->len / 4 : CAM_FIELDS;
    memcpy(c->v, raw->p, n * 4);
    for (size_t i = 0; i < n; i++) if (!(c->v[i] > -1e9f && c->v[i] < 1e9f)) { *why = "the camera record holds a number that is not finite"; return -1; }
    if (!(c->v[CAM_FOCAL] > 0.0f) || !(c->v[CAM_CELL] > 0.0f)) { *why = "the camera record needs focal > 0 and cell > 0"; return -1; }
    if (c->v[CAM_R] < 0.0f) { *why = "the camera record needs R >= 0"; return -1; }
    float sl = sqrtf(c->v[CAM_SUN_E] * c->v[CAM_SUN_E] + c->v[CAM_SUN_N] * c->v[CAM_SUN_N] + c->v[CAM_SUN_U] * c->v[CAM_SUN_U]);
    if (sl > 0.0f) { c->sun[0] = c->v[CAM_SUN_E] / sl; c->sun[1] = c->v[CAM_SUN_N] / sl; c->sun[2] = c->v[CAM_SUN_U] / sl; } else c->sun[2] = 1.0f;
    return 0;
}

int tc_cam_project(const tc_cam *c, float gx, float gz, float h, float *sx, float *sy, float *zc) {
    float E = (gx - c->v[CAM_EX]) * c->v[CAM_CELL], N = (gz - c->v[CAM_EZ]) * c->v[CAM_CELL];
    float t = E * c->v[CAM_YAW_S] + N * c->v[CAM_YAW_C], l = E * c->v[CAM_YAW_C] - N * c->v[CAM_YAW_S];
    float ry = h - c->v[CAM_H] - (c->v[CAM_R] > 0.0f ? (E * E + N * N) / (2.0f * c->v[CAM_R]) : 0.0f);
    float z = t * c->v[CAM_TILT_C] - ry * c->v[CAM_TILT_S];
    if (!(z > 1e-3f)) return 0;
    float k = c->v[CAM_FOCAL] / z;
    *sx = c->v[CAM_CX] + k * l; *sy = c->v[CAM_CY] - k * (ry * c->v[CAM_TILT_C] + t * c->v[CAM_TILT_S]); *zc = z;
    return 1;
}

#define col_top (tc_arena_blocks()->col_top)
#define col_depth (tc_arena_blocks()->col_depth)
static uint32_t col_epoch;
static int col_live;

int tc_col_fresh(void) { return col_live && col_epoch == tc_cls_epoch; }
void tc_col_begin(void) {
    if (tc_col_fresh()) return;
    for (int i = 0; i < tc_phys_w(); i++) { col_top[i] = TC_COL_NONE; col_depth[i] = -1.0f; }
    col_epoch = tc_cls_epoch; col_live = 1;
}
void tc_col_set(int x, int top, float depth) {
    tc_col_begin();
    if (x < 0 || x >= tc_phys_w()) return;
    col_top[x] = (int16_t)(top > TC_COL_NONE ? TC_COL_NONE : top < -TC_COL_NONE ? -TC_COL_NONE : top); col_depth[x] = depth;
}
int tc_col_top(int x) { return tc_col_fresh() && x >= 0 && x < tc_phys_w() ? col_top[x] : TC_COL_NONE; }
float tc_col_depth(int x) { return tc_col_fresh() && x >= 0 && x < tc_phys_w() ? col_depth[x] : -1.0f; }

/* Smallest block size within budget_us. To avoid flicker, the size shrinks only at 3/4 of the budget or less. Parts need size 1, 2, 4 or 8 (whole bytes). */
static float auto_cost(float fixed, float var, int n, int pw, int parts) {
    float c = fixed + var / (pw == 2 ? (float)(n * n) : (float)n);
    return parts > 1 ? c * (float)TC_COST_PAR_PERMILLE * (float)tc_par_busy_permille() / (1000.0f * 1000.0f * (float)parts) + (float)TC_COST_PAR_JOIN : c;
}
int tc_col_auto(tc_auto *st, float var, float fixed, int budget_us, int pw, int parts) {
    float budget = (float)budget_us * 1000.0f / (float)tc_chip_coeff_ns(TC_CHIP_PIXEL);
    int n = 1, doubling = parts > 1 || pw == 2;
    for (; n < 8 && auto_cost(fixed, var, n, pw, parts) > budget; n = doubling ? n * 2 : n + 1) {}
    if (st->width && st->epoch + 1 >= tc_cls_epoch && n < st->width && auto_cost(fixed, var, n, pw, parts) > 0.75f * budget) n = st->width;
    st->width = n; st->epoch = tc_cls_epoch;
    return n;
}

uint16_t tc_col_ptab[256][4];
int tc_col_pk;
void tc_col_load_pats(const tc_bytes *pats) {
    tc_col_pk = (int)(pats->len / 8 < 256 ? pats->len / 8 : 256);
    for (int m = 0; m < tc_col_pk; m++) for (int s = 0; s < 4; s++) memcpy(&tc_col_ptab[m][s], pats->p + 2 * (size_t)(m * 4 + s), 2);
}

void tc_col_run(int x, int y0, int y1, unsigned ink) {
    if (y1 <= y0) return;
    tc_chip_acc.pixels += (uint32_t)(y1 - y0) * TC_COST_COL_ROW;
    tc_col_run_raw(x, y0, y1, ink);
}

void tc_col_span(int x, int y0, int y1, uint16_t pat, int haze) { if (y1 > y0) tc_col_run(x, y0, y1, tc_col_ink(pat, x, haze)); }




static int terrain_check(const tc_terrain_in *in, const char **why) {
    size_t cells = (size_t)in->n * (size_t)in->n;
    if (in->n < 2 || in->n > 4096) { *why = "terrain: n must be 2..4096"; return -1; }
    if (in->h.len < cells * 4) { *why = "terrain: h must be an f32 array of n*n heights"; return -1; }
    if (in->mat.len < cells) { *why = "terrain: p must be a u8 array of n*n material ids"; return -1; }
    if (in->pats.len < 8) { *why = "terrain: pats must be a u16 array of 4 patterns per material"; return -1; }
    if (in->m < 0 || (in->m > 0 && in->detail.len < (size_t)in->m * (size_t)in->m)) { *why = "terrain: detail must be a u8 array of m*m texels"; return -1; }
    return 0;
}

_Static_assert(LIT_CACHE * sizeof(lit_entry) == TC_TERRAIN_LIT_BYTES, "arena.h sizes the terrain caches' lease by TC_TERRAIN_LIT_BYTES");
#ifdef TC_ARENA_HOST
#define terrain_lit_cache ((lit_entry (*)[LIT_CACHE])tc_arena_leased(TC_LEASE_TERRAIN_LIT))
#else
static lit_entry terrain_lit_cache[TC_PAR_MAX][LIT_CACHE];
#endif

typedef struct { int top, bot, live; uint32_t code; } pending;

static void flush(const view *v, int X, int cw, int aligned, pending *p) {
    if (p->live) write_run(v, X, cw, aligned, p->top < v->ytop ? v->ytop : p->top, p->bot, p->code);
    p->live = 0;
}

static uint32_t ground_epoch, ground_frame; static int ground_live;
const uint16_t *tc_ground_column(int x) {
    const uint16_t *g = (const uint16_t *)(const void *)tc_arena_leased(TC_LEASE_GROUND);
    return g && ground_live && ground_epoch == tc_cls_epoch && ground_frame == tc_frame() ? g + (size_t)x * tc_board_now()->h : NULL;
}

static void column(const view *vp, int X, int cw) {
    const view V = *vp, *v = &V;                       /* A local copy no store can alias, so the fields stay in registers. */
    const tc_cam *c = v->c;
    const float a = ((float)X + 0.5f * (float)cw - v->cx) / v->f, ic = v->inv_cell, ex = c->v[CAM_EX], ez = c->v[CAM_EZ], cy = v->cy, tcs = v->tc, ts = v->ts, camh = v->camh, hiR = v->half_inv_R;
    /* Lateral offset l = a (t tc - ryp ts): the position is linear in t and in the previous sample's height ryp. */
    const float Gx = (v->ys + a * tcs * v->yc) * ic, Gz = (v->yc - a * tcs * v->ys) * ic, Hx = a * ts * v->yc * ic, Hz = a * ts * v->ys * ic;
    float t = c->v[CAM_T0], ryp = v->h0 - camh, zhit = -1.0f;
    const float limit = (float)(v->in->n - 1), rel = v->rel, ystep = v->ystep;
    const size_t n = (size_t)v->in->n;
    const float *hf = (const float *)(const void *)v->in->h.p;
    const int aligned = v->plain && cw <= 8 && (cw & (cw - 1)) == 0 && !(X & (cw - 1)) && X + cw <= v->x1;
    float tend = v->tmax, rtend = 0.0f;
    if (v->detail) {
        float ax = Gx < 0.0f ? -Gx : Gx, az = Gz < 0.0f ? -Gz : Gz;
        if (ax > 1e-6f) { float te = (Gx > 0.0f ? limit - ex : ex) * tc_col_rcp(ax); tend = te < tend ? te : tend; }
        if (az > 1e-6f) { float te = (Gz > 0.0f ? limit - ez : ez) * tc_col_rcp(az); tend = te < tend ? te : tend; }
        tend = tend > 1.0f ? tend : 1.0f;
        rtend = tc_col_rcp(tend);
    }
    int ymin = v->ybot, hidden = 0, inside = 0, have_prev = 0, samples = 0;
    float prev_y = 0.0f, ycont = (float)v->ybot, lasty = 1e9f;
    uint32_t prev_code = 0;
    pending pend = {0, 0, 0, 0};
    uint16_t *const solid = v->solid ? v->solid + (size_t)X * tc_board_now()->h : NULL;
    if (solid) memset(solid, 0, (size_t)v->ybot * 2);
    while (t <= v->tmax && ymin > v->ytop && samples < MAX_SAMPLES) {
        float dt = ystep > 0.0f ? step_for(v, t, ryp, lasty) : (rel * t < v->lo ? v->lo : rel * t);       /* The step uses the height of the previous sample, which keeps the height of this sample off the critical path of the step. */
        float gx = ex + t * Gx - ryp * Hx, gz = ez + t * Gz + ryp * Hz;
        if (!(gx >= 0.0f && gx < limit && gz >= 0.0f && gz < limit)) { if (inside) break; t += dt; continue; }
        inside = 1; samples++;
        int ix = (int)gx, iz = (int)gz;
        const size_t k = (size_t)iz * n + (size_t)ix;
        float h = height_at(v, hf, k, n, gx - (float)ix, gz - (float)iz);
        float ttc = t * tcs, ry = h - camh;
        if (hiR != 0.0f) { float l = a * (ttc - ryp * ts); ry -= (t * t + l * l) * hiR; }
        float zc = ttc - ry * ts;
        ryp = ry; lasty = 1e9f;
        if (zc > 1e-3f) {
            float y = cy - (ry * v->ftc + t * v->fts) * tc_col_rcp(zc);
            y = y < -1e6f ? -1e6f : y > 1e6f ? 1e6f : y;
            lasty = y;
            if (y < ycont) {                                           /* A NaN height is never in front. */
                int iy = iceil(y - 0.5f);
                int haze = 16;
                if (v->haze) haze = tc_col_haze(zc, c->v[CAM_HAZE0], v->rhazen);
                uint32_t code = (uint32_t)shade(v, k, ix, iz, gx, gz, v->detail ? detail_keep(t, tend, rtend) : 1.0f) | (uint32_t)haze << 16;
                if (iy < ymin) {
                    if (solid) { const uint16_t d = tc_depth16(zc); for (int y = iy < v->ytop ? v->ytop : iy; y < ymin; y++) solid[y] = d; }
                    int mid = ymin;
                    if (have_prev && !hidden) {
                        mid = iceil(0.5f * (y + prev_y) - 0.5f);
                        mid = mid < iy ? iy : mid > ymin ? ymin : mid;
                    }
                    if (pend.live && mid < pend.top) {
                        if (prev_code == pend.code) pend.top = mid;
                        else { int bot = pend.top; flush(v, X, cw, aligned, &pend); pend = (pending){mid, bot, 1, prev_code}; }
                    }
                    if (pend.live && pend.code == code && !(v->ridge && hidden)) pend.top = iy;
                    else {
                        flush(v, X, cw, aligned, &pend);
                        if (v->ridge && hidden && ymin < v->ybot && ymin >= v->ytop) write_run(v, X, cw, aligned, ymin, ymin + 1, 16u << 16);
                        pend = (pending){iy, mid, 1, code};
                    }
                    ymin = iy;
                }
                ycont = y; zhit = zc; hidden = 0; have_prev = 1; prev_y = y; prev_code = code;
            } else hidden = 1;
        }
        t += dt;
    }
    if (solid) for (int i = 1; i < cw && X + i < v->x1; i++) memcpy(solid + (size_t)i * tc_board_now()->h, solid, (size_t)v->ybot * 2);
    flush(v, X, cw, aligned, &pend);
    *v->units += (uint32_t)samples * (uint32_t)TC_COST_TERRAIN_SAMPLE + TC_COST_TERRAIN_COLUMN;
    if (v->ridge && ymin < v->ybot && ymin >= v->ytop) write_run(v, X, cw, aligned, ymin, ymin + 1, 16u << 16);
    for (int i = 0; i < cw && X + i < v->x1; i++) tc_col_set(X + i, ymin < v->ybot ? ymin : TC_COL_NONE, zhit);
}

typedef struct { const view *v; int cw, parts; uint32_t units[TC_PAR_MAX]; } run_job;
static void terrain_part_run(void *ctx, int part) {
    run_job *j = ctx;
    view pv = *j->v;
    pv.cache = terrain_lit_cache[part]; pv.units = &j->units[part];
    for (int X = pv.x0; X < pv.x1; X += j->cw) if (tc_par_mine(X, part, j->parts)) column(&pv, X, j->cw);
}

int tc_terrain(const tc_terrain_in *in, const tc_cam *c, const char **why) {
    if (terrain_check(in, why)) return -1;
    if (!tc_ondemand(TC_LEASE_TERRAIN_LIT)) { *why = "terrain: not enough memory for its light caches (the program holds the rest of its memory)"; return -1; }
    const float R = c->v[CAM_R], fl = c->v[CAM_FOCAL], ysn = c->v[CAM_YAW_S], ycs = c->v[CAM_YAW_C], tsn = c->v[CAM_TILT_S], tcs = c->v[CAM_TILT_C];
    view v = {.in = in, .c = c, .f = fl, .cx = c->v[CAM_CX], .cy = c->v[CAM_CY], .cell = c->v[CAM_CELL], .inv_cell = 1.0f / c->v[CAM_CELL], .camh = c->v[CAM_H], .ys = ysn, .yc = ycs, .ts = tsn, .tc = tcs, .R = R,
              .damp = c->v[CAM_DAMP], .gtex = c->v[CAM_CELL] * (c->v[CAM_DTEX] > 0.0f ? 1.0f / c->v[CAM_DTEX] : 0.0f), .bscale = 2.0f * c->v[CAM_DAMP] / 255.0f, .x0 = tc.clip_x0, .x1 = tc.clip_x1, .ytop = tc.clip_y0, .ybot = tc.clip_y1,
              .nearest = (int)c->v[CAM_FLAGS] & COL_NEAREST, .haze = (int)c->v[CAM_FLAGS] & COL_HAZE && c->v[CAM_HAZEN] > 0.0f, .ridge = (int)c->v[CAM_FLAGS] & COL_RIDGE,
              .det = in->detail.p, .mat = in->mat.p, .n = in->n, .m = in->m, .night = c->v[CAM_NIGHT], .detail = in->m > 0 && c->v[CAM_DTEX] > 0.0f, .ystep = c->v[CAM_YSTEP], .half_inv_R = R > 0.0f ? 0.5f / R : 0.0f, .aligned = ((uintptr_t)in->h.p & 3) == 0, .plain = tc.plain,
              .mmask = (in->m & (in->m - 1)) == 0 ? in->m - 1 : -1, .ftc = fl * tcs, .fts = fl * tsn, .rhazen = c->v[CAM_HAZEN] > 0.0f ? 1.0f / c->v[CAM_HAZEN] : 0.0f,
              .ybotf = (float)tc.clip_y1, .lo = shortest(c), .rel = c->v[CAM_REL]};
    {   /* Ground of height h reaches the clip's bottom row at t = h * hit_k. */
        float Y = ((float)tc.clip_y1 - v.cy) / fl, den = tsn + Y * tcs;
        v.hit_k = den > 1e-4f ? -(tcs - Y * tsn) / den : 0.0f;
    }
    float cgx = c->v[CAM_EX] < 0.0f ? 0.0f : c->v[CAM_EX] > (float)(in->n - 2) ? (float)(in->n - 2) : c->v[CAM_EX];
    float cgz = c->v[CAM_EZ] < 0.0f ? 0.0f : c->v[CAM_EZ] > (float)(in->n - 2) ? (float)(in->n - 2) : c->v[CAM_EZ];
    {
        int ix = (int)cgx, iz = (int)cgz;
        float fx = cgx - (float)ix, fz = cgz - (float)iz, h00, h10, h01, h11;
        corners(in, (size_t)iz * (size_t)in->n + (size_t)ix, (size_t)in->n, 0, &h00, &h10, &h01, &h11);
        v.h0 = (h00 + (h10 - h00) * fx) * (1.0f - fz) + (h01 + (h11 - h01) * fx) * fz;
    }
    float horizon = v.R > 0.0f ? sqrtf(2.0f * v.R * (v.camh - v.h0 > 0.0f ? v.camh - v.h0 : 0.0f)) + v.cell : 0.0f;
    float diag = 1.5f * (float)in->n * v.cell;
    v.tmax = c->v[CAM_TMAX] > 0.0f ? c->v[CAM_TMAX] : v.R > 0.0f ? horizon : diag;
    if (v.R > 0.0f && c->v[CAM_TMAX] > 0.0f && horizon < v.tmax) v.tmax = horizon;
    if (v.x1 <= v.x0 || v.ybot <= v.ytop) return 0;
    int cw = (int)c->v[CAM_CW];
    if (cw < 1) {
        static tc_auto st;
        float per_column = 0.0f;
        if (v.ystep > 0.0f) per_column = (float)(v.ybot - v.ytop) / v.ystep;
        else for (float t = c->v[CAM_T0]; t <= v.tmax && per_column < (float)MAX_SAMPLES; per_column += 1.0f) t += c->v[CAM_REL] * t < v.lo ? v.lo : c->v[CAM_REL] * t;
        float cols = (float)(v.x1 - v.x0), per = per_column < (float)MAX_SAMPLES ? per_column : (float)MAX_SAMPLES;
        float var = cols * ((float)TC_COST_TERRAIN_COLUMN + per * (float)TC_COST_TERRAIN_SAMPLE) * (float)TC_COST_TERRAIN_AUTO_PERMILLE / 1000.0f;
        int parts = v.x0 % 8 == 0 ? tc_par_parts() : 1;                   /* Stripes of 8 columns need a clip that starts on a byte boundary. */
        cw = tc_col_auto(&st, var, var * (float)TC_COST_TERRAIN_FIXED_PERMILLE / 1000.0f, TC_TERRAIN_BUDGET_US, 1, parts);
    }
    tc_col_load_pats(&in->pats);
    static float btab[256];
    if (v.detail) for (int i = 0; i < 256; i++) btab[i] = (float)i * v.bscale - v.damp;
    v.btab = btab;
    memset(terrain_lit_cache, 0, (size_t)tc_par_parts() * sizeof *terrain_lit_cache);
    bay_prepare();
    tc_chip_acc.pixels += TC_COST_TERRAIN_CALL;
    if ((int)c->v[CAM_FLAGS] & COL_SOLID) {              /* Without memory for the ground depth, the terrain is drawn but faces behind a hill are visible. */
        v.solid = (uint16_t *)(void *)tc_arena_lease(TC_LEASE_GROUND);
        ground_live = v.solid != NULL; ground_epoch = tc_cls_epoch; ground_frame = tc_frame();
        tc_chip_acc.pixels += (uint32_t)(v.x1 - v.x0) * (uint32_t)(v.ybot - v.ytop) * TC_COST_TERRAIN_SOLID;
    }
    tc_col_begin();
    run_job job = {&v, cw, tc_par_stripes_ok(cw, v.x0) ? tc_par_parts() : 1, {0}};
    tc_par_run(terrain_part_run, &job, job.parts);
    tc_par_charge(job.units, job.parts);
    return 0;
}


/* ---- planet(): the body seen from far as a textured sphere, one ray per pixel (or per block) through the camera of terrain() (cols.h).
 * The ray meets the sphere of radius R (then once more the sphere of R + height at that first hit), the point's latitude and longitude come from the camera's local frame,
 * the nearest cell of the global grids gives material and slope, the sun against the surface normal gives the shade and the night. */
typedef struct { float cl, icl, icell; } prow;
_Static_assert(sizeof(prow) == TC_PLANET_ROW_BYTES, "arena.h: TC_PLANET_ROW_BYTES");
#define MAX_ROWS ((int)tc_planet_rows(tc_board_now()))
#define prows ((prow *)tc_arena_leased(TC_LEASE_PLANET))   /* per row of the global grid: cos(latitude), its reciprocal and 1 / (2 * meters per cell eastwards); one record a row so a ray touches one cache line of it */

typedef struct { uint32_t key; float f, c; } cell_lit;
enum { PLANET_LIT_CACHE = 1024 };
_Static_assert(PLANET_LIT_CACHE * sizeof(cell_lit) == TC_PLANET_LIT_BYTES, "arena.h sizes the planet caches' lease by TC_PLANET_LIT_BYTES");
#ifdef TC_ARENA_HOST
#define planet_lit_cache ((cell_lit (*)[PLANET_LIT_CACHE])tc_arena_leased(TC_LEASE_PLANET_LIT))
#else
static cell_lit planet_lit_cache[TC_PAR_MAX][PLANET_LIT_CACHE];
#endif

typedef struct {
    const tc_planet_in *in; const tc_cam *c;
    cell_lit *cache;
    int gw, gh, refine;
    float R, hs, ho, icell_n, e[3], n[3], u[3], sun[3];     /* e, n, u: the local east, north, up as vectors of the global frame; sun in the global frame; icell_n: 1 / (2 * meters per cell northwards) */
} world;

static float dot3(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

static int planet_check(const tc_planet_in *in, const tc_cam *c, const char **why) {
    size_t cells = (size_t)c->v[CAM_GW] * (size_t)c->v[CAM_GH];
    if (!(c->v[CAM_R] > 0.0f)) { *why = "planet: the camera record needs R > 0"; return -1; }
    if (!(c->v[CAM_GW] >= 4.0f && c->v[CAM_GW] <= 8192.0f && c->v[CAM_GH] >= 2.0f && c->v[CAM_GH] <= (float)MAX_ROWS)) { *why = "planet: the camera record needs gw 4..8192 and gh 2..the rows of this board (512 or 4096)"; return -1; }
    if (in->h.len < cells || in->mat.len < cells) { *why = "planet: heights and surface must be u8 arrays of gw*gh cells"; return -1; }
    if (in->pats.len < 8) { *why = "planet: pats must be a u16 array of 4 patterns per material"; return -1; }
    return 0;
}

static void frame(world *w) {                                  /* the local axes in the global frame: east and north turned by the azimuth; the row tables */
    const tc_cam *c = w->c;
    float sl = tc_col_sin(c->v[CAM_LAT]), cl = tc_col_sin(c->v[CAM_LAT] + 1.57079633f), so = tc_col_sin(c->v[CAM_LON]), co = tc_col_sin(c->v[CAM_LON] + 1.57079633f);
    float sa = tc_col_sin(c->v[CAM_AZ]), ca = tc_col_sin(c->v[CAM_AZ] + 1.57079633f);
    float E0[3] = {-so, co, 0.0f}, N0[3] = {-sl * co, -sl * so, cl};
    for (int i = 0; i < 3; i++) {
        w->u[i] = i == 0 ? cl * co : i == 1 ? cl * so : sl;
        w->e[i] = ca * E0[i] - sa * N0[i]; w->n[i] = ca * N0[i] + sa * E0[i];
        w->sun[i] = c->sun[0] * w->e[i] + c->sun[1] * w->n[i] + c->sun[2] * w->u[i];
    }
    for (int j = 0; j < w->gh; j++) {
        float ce = tc_col_sin(-1.57079633f + ((float)j + 0.5f) * 3.14159265f / (float)w->gh + 1.57079633f);
        ce = ce < 0.01f ? 0.01f : ce;
        prows[j].cl = ce; prows[j].icl = 1.0f / ce; prows[j].icell = (float)w->gw / (12.5663706f * w->R * ce);
    }
}

/* the surface at the unit vector g (global frame): material, height, and the light as lit = (g . sun) * f - c, where f and c belong to the cell (its slopes against the sun, the tangents taken at the
 * cell's center): a cell computes them once a frame, from a small direct-mapped cache */
typedef struct { int mat; float h, f, c; } surf;

static void lit_of_cell(const world *w, int j, int i, size_t row, float *f, float *c) {
    const uint8_t *hp = w->in->h.p;
    float lat = -1.57079633f + ((float)j + 0.5f) * 3.14159265f / (float)w->gh, lon = -3.14159265f + ((float)i + 0.5f) * 6.28318531f / (float)w->gw;
    float sl = tc_col_sin(lat), cl = prows[j].cl, so = tc_col_sin(lon), co = tc_col_sin(lon + 1.57079633f);
    float ge[3] = {-so, co, 0.0f}, gn[3] = {-sl * co, -sl * so, cl};
    size_t up = (size_t)(j + 1 < w->gh ? j + 1 : j) * (size_t)w->gw, dn = (size_t)(j > 0 ? j - 1 : j) * (size_t)w->gw;
    int ir = i + 1 < w->gw ? i + 1 : 0, il = i > 0 ? i - 1 : w->gw - 1;
    float dhe = w->hs * ((float)hp[row + (size_t)ir] - (float)hp[row + (size_t)il]) * prows[j].icell;
    float dhn = w->hs * ((float)hp[up + (size_t)i] - (float)hp[dn + (size_t)i]) * w->icell_n;
    float x = dhe * dhe + dhn * dhn, fx = 1.0f - 0.5f * x + 0.375f * x * x;
    *f = fx; *c = (dhe * dot3(ge, w->sun) + dhn * dot3(gn, w->sun)) * fx;
}

/* Latitude as 0..1 from pole to pole, by table. The error is below 0.1 degree, except within 1 degree of a pole. */
enum { LAT_STEPS = 512 };
static float lat_tab[LAT_STEPS + 2];
static int lat_ready;
static float lat_share(float z) {
    float q = (z + 1.0f) * (0.5f * (float)LAT_STEPS);
    q = q < 0.0f ? 0.0f : q > (float)LAT_STEPS ? (float)LAT_STEPS : q;
    int k = (int)q;
    return lat_tab[k] + (q - (float)k) * (lat_tab[k + 1] - lat_tab[k]);
}

/* g: the unit vector of the hit in the global frame */
static surf surface(const world *w, const float *g, int want_lit) {
    float lon = tc_col_atan2(g[1], g[0]);
    int j = (int)(lat_share(g[2]) * (float)w->gh), i = (int)((lon + 3.14159265f) * (float)w->gw * 0.15915494f);
    j = j < 0 ? 0 : j >= w->gh ? w->gh - 1 : j; i = i < 0 ? 0 : i >= w->gw ? w->gw - 1 : i;
    const uint8_t *hp = w->in->h.p;
    size_t row = (size_t)j * (size_t)w->gw;
    surf s = {w->in->mat.p[row + (size_t)i], w->ho + w->hs * (float)hp[row + (size_t)i], 0.0f, 0.0f};
    if (!want_lit) return s;
    uint32_t key = (uint32_t)(row + (size_t)i) + 1u;
    cell_lit *e = &w->cache[(key * 0x9E3779B1u) >> 22];
    if (e->key != key) { e->key = key; lit_of_cell(w, j, i, row, &e->f, &e->c); }
    s.f = e->f; s.c = e->c;
    return s;
}

/* Ray oc + t d against radius r (A = |d|^2, B = oc . d): t is the depth along the optical axis, negative on a miss. */
static float hit(const float *oc, float r, float A, float B) {
    float Cq = oc[0] * oc[0] + oc[1] * oc[1] + oc[2] * oc[2] - r * r, disc = B * B - A * Cq;
    return disc < 0.0f ? -1.0f : (-B - tc_col_sqrt(disc)) / A;
}


static uint32_t put_block(int X, int Y, int b, int y1, uint16_t pat, int haze, const int16_t *tops) {
    int xe = X + b < tc.clip_x1 ? X + b : tc.clip_x1, cut = y1;
    for (int x = X; x < xe; x++) if (tops[x] < cut) cut = tops[x];
    if (haze == 16 && tc.plain && (b == 1 || b == 2 || b == 4 || b == 8) && (X % b) == 0 && xe == X + b && cut >= y1) {
        const size_t stride = (size_t)tc.stride;
        const unsigned sh = 8u - (unsigned)b - (unsigned)(X & 7), mask = ((1u << b) - 1u) << sh;
        uint8_t *p = tc.fbp + (size_t)Y * stride + (size_t)(X >> 3);
        const unsigned wide = (unsigned)(~pat) & 0xFFFFu, keep = (1u << b) - 1u, lo = 4u - (unsigned)b - (unsigned)(X & 3);
        for (int y = Y; y < y1; y++, p += stride) {
            unsigned nib = (wide >> (12 - 4 * (y & 3))) & 15u;
            unsigned bits = b == 8 ? (nib | nib << 4) : (nib >> lo) & keep;
            *p = (uint8_t)((*p & ~mask) | (bits << sh));
        }
        return (uint32_t)(y1 - Y) * (uint32_t)b;
    }
    uint32_t rows = 0;
    for (int x = X; x < xe; x++) {
        int yb = y1 < tops[x] ? y1 : tops[x];
        if (yb > Y) { tc_col_run_raw(x, Y, yb, tc_col_ink(pat, x, haze)); rows += (uint32_t)(yb - Y); }
    }
    return rows;
}

typedef struct { const world *w; const tc_cam *c; const int16_t *tops; int b; const float *F, *Rv, *U, *oc; float Cq, inv_r, haze0, rhazen; int haze, parts; uint32_t units[TC_PAR_MAX]; } job;

static void planet_part_run(void *ctx, int part) {
    job *j = ctx;
    world w = *j->w;
    const tc_cam *c = j->c;
    const int16_t *tops = j->tops;
    const int b = j->b;
    const float f = c->v[CAM_FOCAL], *F = j->F, *Rv = j->Rv, *U = j->U, *oc = j->oc, Cq = j->Cq, inv_r = j->inv_r, haze0 = j->haze0, rhazen = j->rhazen;
    w.cache = planet_lit_cache[part];
    uint32_t hits = 0, refined = 0, rows_written = 0;
    for (int Y = tc.clip_y0 + part * b; Y < tc.clip_y1; Y += b * j->parts) {
        const float bb = ((float)Y + 0.5f * (float)b - c->v[CAM_CY]) / f;
        const int y1 = Y + b < tc.clip_y1 ? Y + b : tc.clip_y1;
        /* R is perpendicular to F and U, so along a row oc . d is constant and the discriminant is Drow - a^2 Cq. */
        float D0[3] = {F[0] - bb * U[0], F[1] - bb * U[1], F[2] - bb * U[2]};
        float A0 = dot3(D0, D0), B = oc[2] * D0[2], Drow = B * B - A0 * Cq;
        for (int X = tc.clip_x0; X < tc.clip_x1; X += b) {
            if (tops[X] <= Y) continue;
            float a = ((float)X + 0.5f * (float)b - c->v[CAM_CX]) / f, a2 = a * a, disc = Drow - a2 * Cq;
            if (disc < 0.0f) continue;
            float d[3] = {D0[0] + a * Rv[0], D0[1] + a * Rv[1], D0[2]}, A = A0 + a2;
            float tt = (-B - tc_col_sqrt(disc)) / A;
            if (tt < 0.0f) continue;
            float v[3] = {tt * d[0] * inv_r, tt * d[1] * inv_r, (oc[2] + tt * d[2]) * inv_r}, g[3];
            for (int k = 0; k < 3; k++) g[k] = v[0] * w.e[k] + v[1] * w.n[k] + v[2] * w.u[k];
            if (w.refine) {
                refined++;
                float r = w.R + surface(&w, g, 0).h;
                float t2 = hit(oc, r, A, B);
                if (t2 >= 0.0f) {
                    tt = t2;
                    float inv = 1.0f / r;
                    v[0] = tt * d[0] * inv; v[1] = tt * d[1] * inv; v[2] = (oc[2] + tt * d[2]) * inv;
                    for (int k = 0; k < 3; k++) g[k] = v[0] * w.e[k] + v[1] * w.n[k] + v[2] * w.u[k];
                }
            }
            surf s = surface(&w, g, 1);
            float lit = (v[0] * c->sun[0] + v[1] * c->sun[1] + v[2] * c->sun[2]) * s.f - s.c;
            uint16_t pat = tc_col_pattern(c, s.mat, lit, 0.0f);
            hits++;
            rows_written += put_block(X, Y, b, y1, pat, j->haze ? tc_col_haze(tt, haze0, rhazen) : 16, tops);
        }
    }
    j->units[part] = hits * TC_COST_PLANET_HIT + refined * TC_COST_PLANET_REFINE + rows_written * TC_COST_PLANET_ROW;
}

int tc_planet(const tc_planet_in *in, const tc_cam *c, const char **why) {
    if (planet_check(in, c, why)) return -1;
    if (!tc_arena_lease(TC_LEASE_PLANET) || !tc_ondemand(TC_LEASE_PLANET_LIT)) { *why = "planet: not enough memory for its tables (the program holds the rest of its memory)"; return -1; }
    world w = {in, c, NULL, (int)c->v[CAM_GW], (int)c->v[CAM_GH], 0, c->v[CAM_R], c->v[CAM_HSCALE], c->v[CAM_HOFF], 0, {0}, {0}, {0}, {0}};
    w.icell_n = (float)w.gh / (6.2831853f * w.R);
    w.refine = ((int)c->v[CAM_FLAGS] & COL_REFINE) && w.hs != 0.0f;
    frame(&w);
    if (!lat_ready) { for (int k = 0; k <= LAT_STEPS + 1; k++) lat_tab[k] = (tc_col_asin(-1.0f + 2.0f * (float)k / (float)LAT_STEPS) + 1.57079633f) * 0.31830989f; lat_ready = 1; }
    tc_col_load_pats(&in->pats);
    const int parts = tc_planet_parts(tc_board_now(), tc_par_parts());
    memset(planet_lit_cache, 0, (size_t)parts * sizeof *planet_lit_cache);
    float ys = c->v[CAM_YAW_S], yc = c->v[CAM_YAW_C], ts = c->v[CAM_TILT_S], tcs = c->v[CAM_TILT_C];
    float F[3] = {ys * tcs, yc * tcs, -ts}, Rv[3] = {yc, -ys, 0.0f}, U[3] = {ys * ts, yc * ts, tcs}, oc[3] = {0.0f, 0.0f, c->v[CAM_H] + w.R};
    float Cq = oc[2] * oc[2] - w.R * w.R, inv_r = 1.0f / w.R;
    int b = (int)c->v[CAM_BLOCK], fresh = tc_col_fresh();
    if (tc.clip_x1 <= tc.clip_x0 || tc.clip_y1 <= tc.clip_y0) return 0;
    if (b < 1) { static tc_auto st; b = tc_col_auto(&st, (float)(tc.clip_x1 - tc.clip_x0) * (float)(tc.clip_y1 - tc.clip_y0) * (float)(TC_COST_PLANET_RAY + (w.refine ? TC_COST_PLANET_REFINE : 0)), 0.0f, TC_PLANET_BUDGET_US, 2, parts); }
    int16_t *const tops = tc_arena_blocks()->tops;
    for (int x = tc.clip_x0; x < tc.clip_x1; x++) tops[x] = (int16_t)(fresh ? tc_col_top(x) : TC_COL_NONE);
    tc_chip_acc.pixels += TC_COST_PLANET_CALL;
    int haze = ((int)c->v[CAM_FLAGS] & COL_HAZE) && c->v[CAM_HAZEN] > 0.0f;
    job j = {&w, c, tops, b, F, Rv, U, oc, Cq, inv_r, c->v[CAM_HAZE0], haze ? 1.0f / c->v[CAM_HAZEN] : 0.0f, haze, parts, {0}};
    tc_par_run(planet_part_run, &j, j.parts);
    tc_par_charge(j.units, j.parts);
    return 0;
}
