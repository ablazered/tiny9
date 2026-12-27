#include "tc.h"
#include "tc_state.h"
#include "gfx_cost.h"

/* Extents are int64 and cut to the clip (world coordinates) before drawing, so huge arguments cost nothing and cannot overflow. */
typedef struct { int64_t x0, y0, x1, y1; } box;      /* inclusive */

static box clip_box(void) {
    tc_scale();
    return (box){ (int64_t)tc.clip_x0 + tc.cam_x, (int64_t)tc.clip_y0 + tc.cam_y,
                  (int64_t)tc.clip_x1 + tc.cam_x - 1, (int64_t)tc.clip_y1 + tc.cam_y - 1 };
}

static void hspan(int64_t x0, int64_t x1, int64_t y) {
    if (!tc.scale) tc_scale();
    int64_t sx0 = x0 - tc.cam_x, sx1 = x1 - tc.cam_x, sy = y - tc.cam_y;
    if (sx0 > sx1) { int64_t t = sx0; sx0 = sx1; sx1 = t; }
    if (sy < tc.clip_y0 || sy >= tc.clip_y1 || sx1 < tc.clip_x0 || sx0 >= tc.clip_x1) return;
    if (sx0 < tc.clip_x0) sx0 = tc.clip_x0;
    if (sx1 >= tc.clip_x1) sx1 = tc.clip_x1 - 1;
    tc_chip_acc.pixels += TC_COST_HSPAN + TC_FILL_UNITS(sx1 - sx0 + 1) + (tc.plain ? 0 : TC_COST_MODE_ROW);
    tc_span_rows((int)sx0, (int)sx1 + 1, (int)sy, (int)sy + 1);
}

static void vspan(int64_t x, int64_t y0, int64_t y1) {
    box c = clip_box();
    if (y0 > y1) { int64_t t = y0; y0 = y1; y1 = t; }
    if (x < c.x0 || x > c.x1 || y1 < c.y0 || y0 > c.y1) return;
    if (y0 < c.y0) y0 = c.y0;
    if (y1 > c.y1) y1 = c.y1;
    tc_chip_acc.pixels += (uint32_t)(y1 - y0 + 1) * TC_COST_VSPAN_PIXEL;
    int sx = (int)(x - tc.cam_x);
    for (int sy = (int)(y0 - tc.cam_y), e = (int)(y1 - tc.cam_y); sy <= e; sy++) tc_pixel_pat_screen(sx, sy);
}

static box dot_box;
static void dot(int64_t x, int64_t y) {
    if (x < dot_box.x0 || x > dot_box.x1 || y < dot_box.y0 || y > dot_box.y1) return;
    tc_chip_acc.pixels += TC_COST_DOT;
    tc_pixel_pat_screen((int)(x - tc.cam_x), (int)(y - tc.cam_y));
}

void tc_hline(int x0, int x1, int y) { hspan(x0, x1, y); }

enum { LINE_EXACT_SPAN = 4096, COORD_LIMIT = 1 << 30, MAX_RADIUS = 4096 };

static int64_t clamp64(int64_t v, int64_t lo, int64_t hi) { return v < lo ? lo : v > hi ? hi : v; }

/* Clipping is Cohen-Sutherland, and endpoints must be within +-2^30 so that every product below fits in int64. */
static int clip_segment(box c, int64_t *x0, int64_t *y0, int64_t *x1, int64_t *y1) {
    for (;;) {
        int o0 = (*x0 < c.x0) | (*x0 > c.x1) << 1 | (*y0 < c.y0) << 2 | (*y0 > c.y1) << 3;
        int o1 = (*x1 < c.x0) | (*x1 > c.x1) << 1 | (*y1 < c.y0) << 2 | (*y1 > c.y1) << 3;
        if (!(o0 | o1)) return 1;
        if (o0 & o1) return 0;
        int64_t *x = o0 ? x0 : x1, *y = o0 ? y0 : y1;
        int o = o0 ? o0 : o1;
        int64_t dx = *x1 - *x0, dy = *y1 - *y0;
        if (o & 8) { *x = *x0 + dx * (c.y1 - *y0) / dy; *y = c.y1; }
        else if (o & 4) { *x = *x0 + dx * (c.y0 - *y0) / dy; *y = c.y0; }
        else if (o & 2) { *y = *y0 + dy * (c.x1 - *x0) / dx; *x = c.x1; }
        else { *y = *y0 + dy * (c.x0 - *x0) / dx; *x = c.x0; }
    }
}

static int line_solid(void) {
    for (int i = 0; i < 8; i++) if (tc.pat[i] != 0xFF || tc.skip[i]) return 0;
    return 1;
}

/* Pixel k of a dash is drawn if (phase+k) mod period < on. The phase also advances outside the clip. joint skips the drawn first pixel. */
static void line_run(int ix0, int iy0, int ix1, int iy1, tc_dash *d) {
    box c = clip_box();
    int64_t x0 = ix0, y0 = iy0, x1 = ix1, y1 = iy1;
    int64_t spanx = x1 > x0 ? x1 - x0 : x0 - x1, spany = y1 > y0 ? y1 - y0 : y0 - y1;
    int skipped = 0;
    int ph = 0;
    if (d) {
        const int64_t total = (spanx > spany ? spanx : spany) + 1 - (d->joint ? 1 : 0);
        ph = (int)(((int64_t)d->phase - (d->joint ? 1 : 0) + d->period) % d->period);
        d->phase = (int)(((int64_t)d->phase + total) % d->period);
    }
    if ((x0 < c.x0 && x1 < c.x0) || (x0 > c.x1 && x1 > c.x1) || (y0 < c.y0 && y1 < c.y0) || (y0 > c.y1 && y1 > c.y1)) return;
    if (spanx > LINE_EXACT_SPAN || spany > LINE_EXACT_SPAN) {      /* Long lines are cut to the screen first, so pixels may be 1 px off. */
        x0 = clamp64(x0, -COORD_LIMIT, COORD_LIMIT); y0 = clamp64(y0, -COORD_LIMIT, COORD_LIMIT);
        x1 = clamp64(x1, -COORD_LIMIT, COORD_LIMIT); y1 = clamp64(y1, -COORD_LIMIT, COORD_LIMIT);
        if (!clip_segment(c, &x0, &y0, &x1, &y1)) return;
        if (d) {
            const int64_t ax = x0 > ix0 ? x0 - ix0 : ix0 - x0, ay = y0 > iy0 ? y0 - iy0 : iy0 - y0;
            skipped = (int)(ax > ay ? ax : ay);
            ph = (int)((ph + skipped) % d->period);
        }
    }
    int dx = (int)(x1 > x0 ? x1 - x0 : x0 - x1), sx = x0 < x1 ? 1 : -1;
    int dy = (int)(y1 > y0 ? y0 - y1 : y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    int x = (int)x0, y = (int)y0;
    const int ex = (int)x1, ey = (int)y1;
    const int gray = tc_on_gray() && tc.dither >= 16 && tc.drawmode == TC_DRAW_INK && tc.color, solid = !d && (tc.plain || gray) && line_solid() && x >= c.x0 && x <= c.x1 && ex >= c.x0 && ex <= c.x1 && y >= c.y0 && y <= c.y1 && ey >= c.y0 && ey <= c.y1;
    tc_chip_acc.pixels += ((uint32_t)(dx > -dy ? dx : -dy) + 1) * (solid ? TC_COST_LINE_STEP : TC_COST_DOT);
    if (solid && gray) {
        uint8_t *p = tc.gp + (size_t)(y - tc.cam_y) * (size_t)tc.gstride + (x - tc.cam_x);
        const uint8_t v = (uint8_t)(tc.tone | tc.mark);
        for (;;) {
            *p = v;
            if (x == ex && y == ey) return;
            const int e2 = 2 * err;
            if (e2 >= dy) { err += dy; x += sx; p += sx; }
            if (e2 <= dx) { err += dx; y += sy; p += sy > 0 ? tc.gstride : -tc.gstride; }
        }
    }
    if (solid) {
        const int ink = tc.color, stride = tc.stride;
        unsigned m = 0x80u >> ((x - tc.cam_x) & 7);
        uint8_t *p = tc.fbp + (size_t)(y - tc.cam_y) * (size_t)stride + (size_t)((x - tc.cam_x) >> 3);
        for (;;) {
            *p = ink ? (uint8_t)(*p | m) : (uint8_t)(*p & ~m);
            if (x == ex && y == ey) break;
            int e2 = 2 * err;
            if (e2 >= dy) {
                err += dy; x += sx;
                if (sx > 0) { m >>= 1; if (!m) { m = 0x80; p++; } } else { m <<= 1; if (m > 0xFF) { m = 1; p--; } }
            }
            if (e2 <= dx) { err += dx; y += sy; p += sy > 0 ? stride : -stride; }
        }
        return;
    }
    int first = d && d->joint && !skipped;
    for (;;) {
        if (!d) tc_pixel_pat(x, y);
        else {
            if (!first && ph < d->on) tc_pixel_pat(x, y);
            first = 0;
            if (++ph == d->period) ph = 0;
        }
        if (x == ex && y == ey) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x += sx; }
        if (e2 <= dx) { err += dx; y += sy; }
    }
}

void tc_line(int x0, int y0, int x1, int y1) { line_run(x0, y0, x1, y1, NULL); }
/* The core is also built freestanding, so the square root uses no library: three Newton steps for 1/sqrt(x). */
static float root(float x) {
    if (x <= 0.0f) return 0.0f;
    union { float f; uint32_t u; } a = { x };
    a.u = 0x5f375a86u - (a.u >> 1);
    for (int i = 0; i < 3; i++) a.f *= 1.5f - 0.5f * x * a.f * a.f;
    return x * a.f;
}

/* Round ends. Each row is one run, so no pixel is painted twice. An even width is offset half a pixel to the left and up. */
void tc_line_wide(int x0, int y0, int x1, int y1, int w) {
    if (w <= 1) { tc_line(x0, y0, x1, y1); return; }
    const box c = clip_box();
    if (w > MAX_RADIUS) w = MAX_RADIUS;
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; t = x0; x0 = x1; x1 = t; }
    const float lean = w & 1 ? 0.0f : 0.5f, r = (float)w * 0.5f, ax = (float)x0 - lean, ay = (float)y0 - lean, dx = (float)x1 - (float)x0, dy = (float)y1 - (float)y0;
    const float len = root(dx * dx + dy * dy), nx = len > 0.0f ? -dy / len * r : 0.0f, ny = len > 0.0f ? dx / len * r : 0.0f;
    const float qx[5] = {ax + nx, ax + dx + nx, ax + dx - nx, ax - nx, ax + nx}, qy[5] = {ay + ny, ay + dy + ny, ay + dy - ny, ay - ny, ay + ny};
    const int64_t ya = (int64_t)y0 - w, yb = (int64_t)y1 + w;
    for (int64_t y = ya > c.y0 ? ya : c.y0; y <= yb && y <= c.y1; y++) {
        float lo = 1e30f, hi = -1e30f;
        for (int e = 0; e < 2; e++) {
            const float d = (float)y - (ay + (float)e * dy), k = r * r - d * d;
            if (k <= 0.0f) continue;
            const float m = ax + (float)e * dx, s = root(k);
            if (m - s < lo) lo = m - s;
            if (m + s > hi) hi = m + s;
        }
        for (int i = 0; i < 4; i++) {
            const float a = qy[i] - (float)y, b = qy[i + 1] - (float)y;
            if ((a < 0.0f) == (b < 0.0f)) continue;
            const float x = qx[i] + (qx[i + 1] - qx[i]) * (a / (a - b));
            if (x < lo) lo = x;
            if (x > hi) hi = x;
        }
        if (lo > hi || hi < (float)c.x0 - 1.0f || lo > (float)c.x1 + 1.0f) continue;
        if (lo < (float)c.x0) lo = (float)c.x0;
        if (hi > (float)c.x1) hi = (float)c.x1;
        const int64_t xa = (int64_t)lo + ((float)(int64_t)lo < lo), xb = (int64_t)hi - ((float)(int64_t)hi > hi);
        if (xa <= xb) hspan(xa, xb, y);
    }
}
void tc_line_dash(int x0, int y0, int x1, int y1, tc_dash *d) { line_run(x0, y0, x1, y1, d); }

void tc_rect(int x, int y, int w, int h) {
    if (w <= 0 || h <= 0) return;
    int64_t xe = (int64_t)x + w - 1, ye = (int64_t)y + h - 1;
    hspan(x, xe, y);
    if (h > 1) hspan(x, xe, ye);
    if (h > 2) {
        vspan(x, (int64_t)y + 1, ye - 1);
        if (w > 1) vspan(xe, (int64_t)y + 1, ye - 1);
    }
}

void tc_rectfill(int x, int y, int w, int h) {
    if (w <= 0 || h <= 0) return;
    box c = clip_box();
    int64_t x0 = x < c.x0 ? c.x0 : x, x1 = (int64_t)x + w - 1 > c.x1 ? c.x1 : (int64_t)x + w - 1;
    int64_t y0 = y < c.y0 ? c.y0 : y, y1 = (int64_t)y + h - 1 > c.y1 ? c.y1 : (int64_t)y + h - 1;
    if (x0 > x1 || y0 > y1) return;
    tc_chip_acc.pixels += TC_FILL_UNITS((uint32_t)(x1 - x0 + 1) * (uint32_t)(y1 - y0 + 1)) + (uint32_t)(y1 - y0 + 1) * (TC_COST_SPAN_ROW + (tc.plain ? 0 : TC_COST_MODE_ROW));
    int sx0 = (int)(x0 - tc.cam_x), sx1 = (int)(x1 - tc.cam_x) + 1;
    tc_span_rows(sx0, sx1, (int)(y0 - tc.cam_y), (int)(y1 - tc.cam_y) + 1);
}

/* Uses the midpoint circle algorithm. */
static void octants(int r, void (*plot)(int, int)) {
    int x = r, y = 0, err = 1 - r;
    while (x >= y) {
        plot(x, y);
        y++;
        if (err < 0) err += 2 * y + 1;
        else { x--; err += 2 * (y - x) + 1; }
    }
}

static int ccx, ccy;

static void plot_ring(int x, int y) {
    dot((int64_t)ccx + x, (int64_t)ccy + y); dot((int64_t)ccx - x, (int64_t)ccy + y);
    dot((int64_t)ccx + x, (int64_t)ccy - y); dot((int64_t)ccx - x, (int64_t)ccy - y);
    dot((int64_t)ccx + y, (int64_t)ccy + x); dot((int64_t)ccx - y, (int64_t)ccy + x);
    dot((int64_t)ccx + y, (int64_t)ccy - x); dot((int64_t)ccx - y, (int64_t)ccy - x);
}

static void plot_disc(int x, int y) {
    hspan((int64_t)ccx - x, (int64_t)ccx + x, (int64_t)ccy + y);
    hspan((int64_t)ccx - x, (int64_t)ccx + x, (int64_t)ccy - y);
    hspan((int64_t)ccx - y, (int64_t)ccx + y, (int64_t)ccy + x);
    hspan((int64_t)ccx - y, (int64_t)ccx + y, (int64_t)ccy - x);
}

static int circle_visible(int cx, int cy, int *r) {
    if (*r < 0) return 0;
    if (*r > MAX_RADIUS) *r = MAX_RADIUS;
    box c = clip_box();
    return (int64_t)cx + *r >= c.x0 && (int64_t)cx - *r <= c.x1 && (int64_t)cy + *r >= c.y0 && (int64_t)cy - *r <= c.y1;
}

void tc_circ(int cx, int cy, int r) {
    if (!circle_visible(cx, cy, &r)) return;
    ccx = cx; ccy = cy; dot_box = clip_box();
    octants(r, plot_ring);
}

void tc_circfill(int cx, int cy, int r) {
    if (!circle_visible(cx, cy, &r)) return;
    ccx = cx; ccy = cy;
    octants(r, plot_disc);
}
