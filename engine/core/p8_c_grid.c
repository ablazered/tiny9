/* WASM side of grid.h. Numbers are passed in small f32 buffers because a WASM import has no float arguments here. */
#include "p8_c.h"
#include "grid.h"

static void grid_of(tc_grid *g, const uint8_t *cells, int cl, const uint8_t *mats, int ml, int w, const uint8_t *portals, int pl) {
    *g = (tc_grid){{cells, (size_t)cl}, {mats, (size_t)ml}, {NULL, 0}, {portals, (size_t)pl}, w, w > 0 ? cl / 8 / w : 0, {NULL, 0}, {NULL, 0}, NULL, 0, NULL};
}
static int args(const uint8_t *a, int al, int n, float *f) { if (al < 4 * n) return -1; memcpy(f, a, (size_t)n * 4); return 0; }

int p8_c_gridview(const uint8_t *cells, int cl, const uint8_t *mats, int ml, int w, const uint8_t *pats, int patl, const uint8_t *portals, int pl, const uint8_t *cam, int caml,
                  const uint8_t *tex, int texl, const uint8_t *panels, int panl, const uint8_t *seen, int seenl) {
    tc_grid g;
    tc_bytes raw = {cam, (size_t)caml};
    tc_cam c;
    const char *why;
    grid_of(&g, cells, cl, mats, ml, w, portals, pl);
    g.pats = (tc_bytes){pats, (size_t)patl};
    g.tex = (tc_bytes){tex, (size_t)texl}; g.panels = (tc_bytes){panels, (size_t)panl};
    g.seen = seenl > 0 ? (uint8_t *)seen : NULL; g.nseen = (size_t)seenl;
    return tc_cam_parse(&raw, &c, &why) || tc_gridview(&g, &c, &why) ? -1 : 0;
}
/* args: x, z, h, dx, dz, dh, maxs. panels: same as in gridview (length 0: none). */
int p8_c_grid_ray(const uint8_t *cells, int cl, const uint8_t *mats, int ml, int w, const uint8_t *portals, int pl, const uint8_t *panels, int panl, const uint8_t *a, int al, const uint8_t *out_, int ol) {
    tc_grid g;
    float f[7], o[GRID_OUT_FIELDS];
    const char *why;
    grid_of(&g, cells, cl, mats, ml, w, portals, pl);
    g.panels = (tc_bytes){panels, (size_t)panl};
    if (args(a, al, 7, f) || ol < GRID_OUT_FIELDS * 4 || tc_grid_check(&g, &why) || tc_grid_ray_panels(&g, &why)) return -1;
    int hit = tc_grid_ray(&g, f[0], f[1], f[2], f[3], f[4], f[5], f[6], o);
    memcpy((uint8_t *)out_, o, sizeof o);
    return hit;
}
/* chain: f32 sides. args: inverse, kind, x, z, h. out: x, z, h, key, hs. */
int p8_c_portal_transform(const uint8_t *cells, int cl, const uint8_t *mats, int ml, int w, const uint8_t *portals, int pl, const uint8_t *chain, int chl, const uint8_t *a, int al, const uint8_t *out_, int ol) {
    tc_grid g;
    float f[5], o[5], sides[GRID_MAX_RECURSE];
    const char *why;
    int n = chl / 4 < GRID_MAX_RECURSE ? chl / 4 : GRID_MAX_RECURSE;
    grid_of(&g, cells, cl, mats, ml, w, portals, pl);
    if (args(a, al, 5, f) || ol < 20 || tc_grid_check(&g, &why)) return -1;
    memcpy(sides, chain, (size_t)n * 4);
    if (tc_grid_transform(&g, sides, n, f[0] != 0.0f, (int)f[1], f[2], f[3], f[4], o)) return -1;
    memcpy((uint8_t *)out_, o, sizeof o);
    return 0;
}
/* args: x, z, h. out: sx, sy, depth, key. Returns 1, 0 (behind the camera) or -1. */
int p8_c_grid_project(const uint8_t *cells, int cl, const uint8_t *mats, int ml, int w, const uint8_t *portals, int pl, const uint8_t *cam, int caml, const uint8_t *chain, int chl,
                      const uint8_t *a, int al, const uint8_t *out_, int ol) {
    tc_grid g;
    tc_bytes raw = {cam, (size_t)caml};
    tc_cam c;
    float f[3], o[4], sides[GRID_MAX_RECURSE];
    const char *why;
    int n = chl / 4 < GRID_MAX_RECURSE ? chl / 4 : GRID_MAX_RECURSE;
    grid_of(&g, cells, cl, mats, ml, w, portals, pl);
    if (args(a, al, 3, f) || ol < 16 || tc_cam_parse(&raw, &c, &why) || tc_grid_check(&g, &why)) return -1;
    memcpy(sides, chain, (size_t)n * 4);
    int r = tc_grid_project(&g, &c, sides, n, f[0], f[1], f[2], o);
    if (r > 0) memcpy((uint8_t *)out_, o, sizeof o);
    return r;
}
