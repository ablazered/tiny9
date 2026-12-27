/* Polygon fill uses the even-odd rule. Both border pixels of a row are filled, so polygons with a shared edge overlap by one pixel. */
#include "tc.h"
#include "tc_state.h"
#include "gfx_cost.h"

enum { COORD_MAX = 1 << 26 };   /* The coordinate limit keeps every product within int64. */

typedef struct { int64_t x0, y0, x1, y1; } edge;

static int64_t lim(int32_t v) { return v > COORD_MAX ? COORD_MAX : v < -COORD_MAX ? -COORD_MAX : v; }

static int64_t floor_div(int64_t a, int64_t b) { int64_t q = a / b; return a % b < 0 ? q - 1 : q; }

/* Within +-SMALL_COORD every product fits in int32. The S3 divides 32-bit integers in hardware, but 64-bit division is a slow library call. */
enum { SMALL_COORD = 8191 };
typedef struct { int32_t x0, y0, x1, y1; } edge32;
static int32_t cross_x32(const edge32 *e, int32_t y) {
    int32_t den = e->y1 - e->y0, num = e->x0 * den + (y - e->y0) * (e->x1 - e->x0), a = 2 * num + den, b = 2 * den, q = a / b;
    return a % b < 0 ? q - 1 : q;
}

static int64_t cross_x(const edge *e, int64_t y) {
    int64_t den = e->y1 - e->y0, num = e->x0 * den + (y - e->y0) * (e->x1 - e->x0);
    return floor_div(2 * num + den, 2 * den);
}

/* Vertices are read from pts for every row to save stack. A board without PSRAM has only a 16 KB task stack. */
static edge edge_of(const int32_t *pts, int n, int i) {
    const int j = i + 1 == n ? 0 : i + 1;
    const int64_t x0 = lim(pts[2 * i]), y0 = lim(pts[2 * i + 1]), x1 = lim(pts[2 * j]), y1 = lim(pts[2 * j + 1]);
    return y0 < y1 ? (edge){x0, y0, x1, y1} : (edge){x1, y1, x0, y0};
}

void tc_polyfill(const int32_t *pts, int n) {
    uint16_t idx[TC_POLY_MAX];
    int small = 1;
    int64_t ymin = INT64_MAX, ymax = INT64_MIN;
    int ne = 0;
    if (n < 3) return;
    if (n > TC_POLY_MAX) n = TC_POLY_MAX;
    tc_scale();
    for (int i = 0; i < n; i++) {
        const edge e = edge_of(pts, n, i);
        const int64_t y0 = lim(pts[2 * i + 1]);
        if (y0 < ymin) ymin = y0;
        if (y0 > ymax) ymax = y0;
        if (e.y0 == e.y1) continue;
        idx[ne++] = (uint16_t)i;
        if (e.x0 > SMALL_COORD || e.x0 < -SMALL_COORD || e.y0 > SMALL_COORD || e.y0 < -SMALL_COORD || e.x1 > SMALL_COORD || e.x1 < -SMALL_COORD || e.y1 > SMALL_COORD || e.y1 < -SMALL_COORD) small = 0;
    }
    if (!ne) {
        int64_t x0 = lim(pts[0]), x1 = x0;
        for (int i = 1; i < n; i++) { int64_t x = lim(pts[2 * i]); if (x < x0) x0 = x; if (x > x1) x1 = x; }
        tc_hline((int)x0, (int)x1, (int)ymin);
        return;
    }
    int64_t ya = ymin > tc.clip_y0 + tc.cam_y ? ymin : tc.clip_y0 + tc.cam_y, yb = ymax < tc.clip_y1 - 1 + tc.cam_y ? ymax : tc.clip_y1 - 1 + tc.cam_y;
    tc_chip_acc.pixels += TC_COST_POLY_CALL;
    for (int64_t y = ya; y <= yb; y++) {
        int32_t xs[TC_POLY_MAX];
        int k = 0;
        tc_chip_acc.pixels += TC_COST_POLY_ROW + TC_COST_POLY_EDGE_ROW * (uint32_t)ne;
        for (int i = 0; i < ne; i++) {
            const edge e = edge_of(pts, n, idx[i]);
            if (!(e.y0 <= y && (y < e.y1 || (y == ymax && e.y1 == ymax)))) continue;
            int32_t x;
            if (small) { const edge32 e32 = {(int32_t)e.x0, (int32_t)e.y0, (int32_t)e.x1, (int32_t)e.y1}; x = cross_x32(&e32, (int32_t)y); }
            else x = (int32_t)cross_x(&e, y);
            int m = k++;
            while (m > 0 && xs[m - 1] > x) { xs[m] = xs[m - 1]; m--; }
            xs[m] = x;
        }
        for (int i = 0; i + 1 < k; i += 2) tc_hline(xs[i], xs[i + 1], (int)y);
    }
}

/* In xor mode two lines toggle their shared pixel twice, so that pixel needs a third toggle. */
void tc_poly(const int32_t *pts, int n, int closed) {
    if (n < 1) return;
    if (n > TC_POLY_MAX) n = TC_POLY_MAX;
    tc_chip_acc.pixels += TC_COST_POLY_LINES_CALL;
    if (n == 1) { tc_line(pts[0], pts[1], pts[0], pts[1]); return; }
    int segs = closed && n > 2 ? n : n - 1;
    tc_chip_acc.pixels += TC_COST_POLY_SEGMENT * (uint32_t)segs;
    for (int i = 0; i < segs; i++) {
        int j = (i + 1) % n;
        tc_line(pts[2 * i], pts[2 * i + 1], pts[2 * j], pts[2 * j + 1]);
        if (tc.drawmode == TC_DRAW_XOR && i > 0) tc_pixel_pat(pts[2 * i], pts[2 * i + 1]);
    }
    if (tc.drawmode == TC_DRAW_XOR && segs == n && n > 2) tc_pixel_pat(pts[0], pts[1]);
}

void tc_tri(int x0, int y0, int x1, int y1, int x2, int y2) { const int32_t p[6] = {x0, y0, x1, y1, x2, y2}; tc_poly(p, 3, 1); }
void tc_trifill(int x0, int y0, int x1, int y1, int x2, int y2) { const int32_t p[6] = {x0, y0, x1, y1, x2, y2}; tc_polyfill(p, 3); }
