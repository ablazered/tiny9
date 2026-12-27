/* Angles are in turns with the screen's y down, so a positive angle turns counter-clockwise on the screen. */
#include <math.h>
#include "algo.h"
#include "algo_cost.h"

/* tc_turn_sin gives -sin(turns). The results of rot and polar match a game's sin() and cos() exactly. */
void tc_turn_cs(float turns, float *c, float *s) {
    *c = tc_turn_cos(turns);
    *s = tc_turn_sin(turns);
}

void tc_rot(float x, float y, float turns, float *ox, float *oy) {
    float c, s;
    tc_turn_cs(turns, &c, &s);
    tc_algo_units(TC_ALGO_GEOM_CALL + 2 * TC_LIB_SIN);
    *ox = x * c - y * s;
    *oy = x * s + y * c;
}

void tc_polar(float len, float turns, float *ox, float *oy) {
    float c, s;
    tc_turn_cs(turns, &c, &s);
    tc_algo_units(TC_ALGO_GEOM_CALL + 2 * TC_LIB_SIN);
    *ox = len * c;
    *oy = len * s;
}

float tc_hypot(float x, float y) {
    tc_algo_units(TC_ALGO_GEOM_CALL + TC_ALGO_SQRT_UNITS);
    return sqrtf(x * x + y * y);
}

float tc_dist2(float x0, float y0, float x1, float y1) {
    tc_algo_units(TC_ALGO_GEOM_CALL);
    float dx = x1 - x0, dy = y1 - y0;
    return dx * dx + dy * dy;
}

void tc_unit(float x, float y, float *ox, float *oy) {
    tc_algo_units(TC_ALGO_GEOM_CALL + TC_ALGO_SQRT_UNITS);
    float len = sqrtf(x * x + y * y);
    if (x != x || y != y) { *ox = *oy = 0.0f; return; }
    if (!(len > 0.0f) || isinf(len)) {
        float m = fmaxf(fabsf(x), fabsf(y));
        if (!(m > 0.0f) || isinf(m)) { *ox = *oy = 0.0f; return; }
        x /= m; y /= m;
        len = sqrtf(x * x + y * y);
    }
    *ox = x / len;
    *oy = y / len;
}

float tc_approach(float v, float target, float step) {
    tc_algo_units(TC_ALGO_GEOM_CALL);
    float s = fabsf(step), d = target - v;
    return fabsf(d) <= s ? target : v + (d < 0 ? -s : s);
}

float tc_round(float x, float step) {
    tc_algo_units(TC_ALGO_GEOM_CALL);
    return step == 1.0f ? roundf(x) : roundf(x / step) * step;
}

int tc_intercept(float dx, float dy, float vx, float vy, float speed, float *t) {
    tc_algo_units(TC_ALGO_GEOM_CALL + TC_ALGO_SQRT_UNITS);
    float a = vx * vx + vy * vy - speed * speed, b = dx * vx + dy * vy, c = dx * dx + dy * dy;
    if (c == 0.0f) { *t = 0.0f; return 1; }
    if (a == 0.0f) {
        if (!(b < 0.0f)) return 0;
        *t = -c / (2.0f * b);
        return 1;
    }
    float disc = b * b - a * c;
    if (!(disc >= 0.0f)) return 0;
    float q = -(b + (b < 0.0f ? -sqrtf(disc) : sqrtf(disc)));
    float t1 = q / a, t2 = c / q, best = INFINITY;
    if (t1 >= 0.0f) best = t1;
    if (t2 >= 0.0f && t2 < best) best = t2;
    if (isinf(best)) return 0;
    *t = best;
    return 1;
}

/* Float rounding can leave a + p below edge, so p is raised by one ulp at a time. */
static float clear_pos(float a, float p, float edge) {
    for (int k = 0; k < 4 && !(a + p >= edge); k++) p = nextafterf(p, INFINITY);
    return p;
}

static float clear_neg(float a, float len, float p, float edge) {
    for (int k = 0; k < 4 && !((a + p) + len <= edge); k++) p = nextafterf(p, -INFINITY);
    return p;
}

int tc_rect_hit(float ax, float ay, float aw, float ah, float bx, float by, float bw, float bh, float *px, float *py) {
    tc_algo_units(TC_ALGO_GEOM_TEST);
    *px = *py = 0.0f;
    if (!(aw > 0 && ah > 0 && bw > 0 && bh > 0 && ax < bx + bw && bx < ax + aw && ay < by + bh && by < ay + ah)) return 0;
    float rx = bx + bw - ax, lx = ax + aw - bx, dy = by + bh - ay, uy = ay + ah - by;
    if (fminf(rx, lx) <= fminf(dy, uy)) {
        *px = rx <= lx ? clear_pos(ax, rx, bx + bw) : clear_neg(ax, aw, -lx, bx);
    } else {
        *py = dy <= uy ? clear_pos(ay, dy, by + bh) : clear_neg(ay, ah, -uy, by);
    }
    return 1;
}

int tc_circ_hit(float ax, float ay, float ar, float bx, float by, float br, float *px, float *py) {
    tc_algo_units(TC_ALGO_GEOM_TEST);
    *px = *py = 0.0f;
    float dx = ax - bx, dy = ay - by, rr = ar + br, d2 = dx * dx + dy * dy;
    if (!(ar >= 0 && br >= 0 && d2 < rr * rr)) return 0;
    tc_algo_units(TC_ALGO_SQRT_UNITS);
    float d = sqrtf(d2);
    if (d == 0.0f) { *px = rr; return 1; }
    float k = (rr - d) / d;
    *px = dx * k;
    *py = dy * k;
    return 1;
}

int tc_circ_rect(float cx, float cy, float r, float bx, float by, float bw, float bh, float *px, float *py) {
    tc_algo_units(TC_ALGO_GEOM_TEST);
    *px = *py = 0.0f;
    if (!(r >= 0 && bw > 0 && bh > 0)) return 0;
    float qx = fminf(fmaxf(cx, bx), bx + bw), qy = fminf(fmaxf(cy, by), by + bh), dx = cx - qx, dy = cy - qy, d2 = dx * dx + dy * dy;
    if (d2 > 0.0f) {
        if (!(d2 < r * r)) return 0;
        tc_algo_units(TC_ALGO_SQRT_UNITS);
        float d = sqrtf(d2), k = (r - d) / d;
        *px = dx * k;
        *py = dy * k;
        return 1;
    }
    if (!(cx >= bx && cx <= bx + bw && cy >= by && cy <= by + bh)) return 0;
    float l = cx - bx, rt = bx + bw - cx, u = cy - by, dn = by + bh - cy, m = l;
    int side = 0;
    if (rt < m) { m = rt; side = 1; }
    if (u < m) { m = u; side = 2; }
    if (dn < m) { m = dn; side = 3; }
    if (!(m + r > 0.0f)) return 0;
    if (side == 0) *px = -(m + r);
    else if (side == 1) *px = m + r;
    else if (side == 2) *py = -(m + r);
    else *py = m + r;
    return 1;
}

/* Closed segments: a shared end point is a hit. Parallel, collinear and zero-length segments give no hit. */
int tc_geom_seg_hit(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3, float *x, float *y, float *t) {
    tc_algo_units(TC_ALGO_GEOM_TEST + TC_ALGO_SQRT_UNITS);
    float rx = x1 - x0, ry = y1 - y0, sx = x3 - x2, sy = y3 - y2, den = rx * sy - ry * sx;
    *x = *y = *t = 0.0f;
    if (den == 0.0f) return 0;
    float qx = x2 - x0, qy = y2 - y0, tt = (qx * sy - qy * sx) / den, u = (qx * ry - qy * rx) / den;
    if (!(tt >= 0.0f && tt <= 1.0f && u >= 0.0f && u <= 1.0f)) return 0;
    *t = tt;
    *x = x0 + tt * rx;
    *y = y0 + tt * ry;
    return 1;
}

int tc_poly_cross(float x, float y, float ax, float ay, float bx, float by) {
    if ((ay > y) == (by > y)) return 0;
    return x < (bx - ax) * (y - ay) / (by - ay) + ax;
}

void tc_in_poly_charge(uint32_t n) { tc_algo_units(TC_ALGO_GEOM_TEST + (uint64_t)n * TC_ALGO_GEOM_EDGE); }
