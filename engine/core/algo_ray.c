/* No fused multiply-add, so the results are the same on every target. raycast() is a DDA grid line walk, the Wolfenstein way. */
#pragma STDC FP_CONTRACT OFF
#include <math.h>
#include "algo.h"
#include "algo_cost.h"

static int solid(const tc_view *g, int w, int h, int x, int y) { return x >= 0 && x < w && y >= 0 && y < h && tcv_nonzero(g, (uint32_t)(y * w + x)); }

int tc_raycast(const tc_view *g, int w, float x, float y, float dx, float dy, float maxd, tc_ray_hit *hit) {
    int h = w > 0 ? (int)(g->n / (uint32_t)w) : 0;
    float len = sqrtf(dx * dx + dy * dy);
    if (!(len > 0.0f) || !(x >= 0.0f && x < (float)w && y >= 0.0f && y < (float)h)) return 0;
    float ux = dx / len, uy = dy / len;
    int cx = (int)x, cy = (int)y, sx = ux < 0 ? -1 : 1, sy = uy < 0 ? -1 : 1;
    float inf = 3.0e38f, ddx = ux == 0 ? inf : 1.0f / fabsf(ux), ddy = uy == 0 ? inf : 1.0f / fabsf(uy);
    float nx = ux == 0 ? inf : (ux < 0 ? x - (float)cx : (float)(cx + 1) - x) * ddx;
    float ny = uy == 0 ? inf : (uy < 0 ? y - (float)cy : (float)(cy + 1) - y) * ddy;
    float dist = 0.0f;
    int side = 0;
    uint32_t steps = 0;
    hit->u = 0.0f;
    if (!solid(g, w, h, cx, cy)) {
        for (;;) {
            if (nx < ny) { dist = nx; nx += ddx; cx += sx; side = 0; } else { dist = ny; ny += ddy; cy += sy; side = 1; }
            steps++;
            if (dist > maxd || cx < 0 || cx >= w || cy < 0 || cy >= h) { tc_algo_units(TC_ALGO_RAYCAST_CALL + (uint64_t)steps * TC_ALGO_RAYCAST_STEP); return 0; }
            if (solid(g, w, h, cx, cy)) break;
        }
    }
    tc_algo_units(TC_ALGO_RAYCAST_CALL + (uint64_t)steps * TC_ALGO_RAYCAST_STEP);
    hit->dist = dist; hit->cx = cx; hit->cy = cy; hit->side = side;
    if (dist > 0.0f) { float at = side == 0 ? y + dist * uy : x + dist * ux; hit->u = at - floorf(at); }
    return 1;
}

/* fov() is Albert Ford's symmetric shadowcasting (libtcod FOV_SYMMETRIC_SHADOWCAST, python-tcod tcod.FOV_SYMMETRIC_SHADOWCAST). */
typedef struct { const tc_view *op; tc_view *out; int w, h, ox, oy, r2, radius, count; } fov_state;
typedef struct { int depth, sn, sd, en, ed; } row_t;

static int fdiv(int a, int b) { int q = a / b; return (a % b != 0 && ((a < 0) != (b < 0))) ? q - 1 : q; }

static void map_tile(int quad, int depth, int col, int *dx, int *dy) {
    switch (quad) {
    case 0: *dx = col; *dy = -depth; break;
    case 1: *dx = depth; *dy = col; break;
    case 2: *dx = col; *dy = depth; break;
    default: *dx = -depth; *dy = col; break;
    }
}

static int blocking(const fov_state *f, int quad, int depth, int col) {
    int dx, dy;
    map_tile(quad, depth, col, &dx, &dy);
    int x = f->ox + dx, y = f->oy + dy;
    return x < 0 || x >= f->w || y < 0 || y >= f->h || tcv_nonzero(f->op, (uint32_t)(y * f->w + x));
}

static void reveal(fov_state *f, int quad, int depth, int col) {
    int dx, dy;
    map_tile(quad, depth, col, &dx, &dy);
    int x = f->ox + dx, y = f->oy + dy;
    if (x < 0 || x >= f->w || y < 0 || y >= f->h || dx * dx + dy * dy > f->r2) return;
    uint32_t i = (uint32_t)(y * f->w + x);
    if (!tcv_nonzero(f->out, i)) { tcv_put_int(f->out, i, 1); f->count++; }
}

static void scan(fov_state *f, int quad, row_t row) {
    if (row.depth > f->radius) return;
    int lo = fdiv(2 * row.depth * row.sn + row.sd, 2 * row.sd);                 /* Round depth * start with ties up and depth * end with ties down. */
    int hi = -fdiv(-(2 * row.depth * row.en - row.ed), 2 * row.ed);
    int prev = -2;
    for (int col = lo; col <= hi; col++) {
        int wall = blocking(f, quad, row.depth, col);
        if (wall || (col * row.sd >= row.depth * row.sn && col * row.ed <= row.depth * row.en)) reveal(f, quad, row.depth, col);
        if (prev == 1 && !wall) { row.sn = 2 * col - 1; row.sd = 2 * row.depth; }
        if (prev == 0 && wall) scan(f, quad, (row_t){row.depth + 1, row.sn, row.sd, 2 * col - 1, 2 * row.depth});
        prev = wall;
    }
    if (prev == 0) scan(f, quad, (row_t){row.depth + 1, row.sn, row.sd, row.en, row.ed});
}

int tc_fov(const tc_view *opaque, tc_view *out, int w, int ox, int oy, int radius) {
    int h = w > 0 ? (int)(opaque->n / (uint32_t)w) : 0;
    for (int i = 0; i < w * h; i++) tcv_put_int(out, (uint32_t)i, 0);
    if (ox < 0 || ox >= w || oy < 0 || oy >= h) return 0;
    radius = radius < 0 ? 0 : radius > TC_FOV_MAX_RADIUS ? TC_FOV_MAX_RADIUS : radius;
    fov_state f = {opaque, out, w, h, ox, oy, radius * radius, radius, 0};
    reveal(&f, 0, 0, 0);
    for (int quad = 0; quad < 4; quad++) scan(&f, quad, (row_t){1, -1, 1, 1, 1});
    tc_algo_units((uint64_t)w * (uint32_t)h * TC_ALGO_FOV_GRID + (uint64_t)f.count * TC_ALGO_FOV_SEEN);
    return f.count;
}
