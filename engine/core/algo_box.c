/* Boxes are x, y, w, h (top left, y down). A box that is empty or has a field that is not finite is skipped. Touching edges are not overlap. */
#include <math.h>
#include <stdlib.h>
#include "algo.h"
#include "algo_cost.h"
#include "algo_resort.h"

#define EPS (1.0f / 1024.0f)   /* A mover this close to a face (inside or outside) touches the face. A box resting on a floor keeps its y. */

typedef struct { float x, y, w, h; int type; } rec;

static void put(tc_box_hits *h, int32_t a, uint32_t b, float t, float nx, float ny, float x, float y) {
    if (!h->p) { h->n++; return; }
    if (h->n >= h->cap) { h->full = 1; return; }
    float *r = h->p + (size_t)h->n++ * TC_HIT_W;
    r[TC_HIT_A] = (float)a; r[TC_HIT_B] = (float)b; r[TC_HIT_T] = t; r[TC_HIT_NX] = nx; r[TC_HIT_NY] = ny; r[TC_HIT_X] = x; r[TC_HIT_Y] = y; r[TC_HIT_AUX] = 0.0f;
}

static void geom(const tc_box_list *b, uint32_t k, rec *r) {
    const uint32_t o = b->stride * k;
    if (b->v->kind == TC_AK_F32) { const float *f = (const float *)TCV_AL(b->v->p, 4) + o; r->x = f[0]; r->y = f[1]; r->w = f[2]; r->h = f[3]; }
    else { r->x = tcv_rd(b->v, o); r->y = tcv_rd(b->v, o + 1); r->w = tcv_rd(b->v, o + 2); r->h = tcv_rd(b->v, o + 3); }
    r->type = b->stride >= 6 ? tcv_get(b->v, o + 4) : TC_BOX_SLIDE;
}

static int load(const tc_box_list *b, uint32_t k, rec *r) {
    geom(b, k, r);
    if (b->mask != -1 && b->stride >= 6 && !(tcv_get(b->v, b->stride * k + 5) & b->mask)) return 0;
    return r->w > 0 && r->h > 0 && isfinite(r->x + r->y + r->w + r->h);
}

static float escape(float p, float lo, float hi, float *side) { float a = p - lo, c = hi - p; *side = a < c ? -1.0f : 1.0f; return a < c ? a : c; }

static void inside_normal(float px, float py, float xlo, float xhi, float ylo, float yhi, float *nx, float *ny) {
    float sx, sy, ex = escape(px, xlo, xhi, &sx), ey = escape(py, ylo, yhi, &sy);
    *nx = ex <= ey ? sx : 0.0f;
    *ny = ex <= ey ? 0.0f : sy;
}

typedef struct { float t, nx, ny, cx, cy; int inside; } sweep;

/* *tin is -inf when the point is inside at t = 0, and 0 when the point touches the entry face. Returns 0 when the point is never inside. */
static int axis(float p, float d, float lo, float hi, float *tin, float *tout) {
    float lo_e = lo + EPS, hi_e = hi - EPS;
    if (d == 0.0f) {
        if (!(p > lo_e && p < hi_e)) return 0;
        *tin = -INFINITY; *tout = INFINITY;
        return 1;
    }
    if (d > 0.0f) {
        if (!(p < hi_e)) return 0;
        *tout = (hi_e - p) / d;
        *tin = p > lo_e ? -INFINITY : p >= lo - EPS ? 0.0f : (lo - p) / d;
    } else {
        if (!(p > lo_e)) return 0;
        *tout = (lo_e - p) / d;
        *tin = p < hi_e ? -INFINITY : p <= hi + EPS ? 0.0f : (hi - p) / d;
    }
    return 1;
}

static int sweep_box(float px, float py, float dx, float dy, float mw, float mh, const rec *b, sweep *s) {
    float xlo = b->x - mw, xhi = b->x + b->w, ylo = b->y - mh, yhi = b->y + b->h, xi, xo, yi, yo;
    if (!axis(px, dx, xlo, xhi, &xi, &xo) || !axis(py, dy, ylo, yhi, &yi, &yo)) return 0;
    float tin = xi > yi ? xi : yi, tout = xo < yo ? xo : yo;
    if (!(tin < tout && tin < 1.0f)) return 0;
    s->inside = tin == -INFINITY;
    if (s->inside) {
        s->t = 0.0f; s->cx = px; s->cy = py;
        inside_normal(px, py, xlo, xhi, ylo, yhi, &s->nx, &s->ny);
        return 1;
    }
    s->t = tin;
    if (xi > yi || (xi == yi && fabsf(dx) >= fabsf(dy))) { s->nx = dx > 0.0f ? -1.0f : 1.0f; s->ny = 0.0f; s->cx = dx > 0.0f ? xlo : xhi; s->cy = py + dy * tin; }
    else { s->nx = 0.0f; s->ny = dy > 0.0f ? -1.0f : 1.0f; s->cx = px + dx * tin; s->cy = dy > 0.0f ? ylo : yhi; }
    return 1;
}

void tc_boxes_move(const tc_box_list *b, uint32_t i, float gx, float gy, tc_box_hits *hits, float pos[2]) {
    uint32_t seen[TC_BOX_MAX / 32], looked = 0;
    rec m;
    geom(b, i, &m);
    float px = m.x, py = m.y, mw = m.w > 0.0f ? m.w : 0.0f, mh = m.h > 0.0f ? m.h : 0.0f;
    hits->n = 0; hits->full = 0;
    pos[0] = px; pos[1] = py;
    if (!isfinite(px + py + gx + gy)) { tc_algo_units(TC_ALGO_BOX_CALL); return; }
    memset(seen, 0, (size_t)((b->n + 31) / 32) * 4);
    for (uint32_t pass = 0; pass <= b->n; pass++) {
        float dx = gx - px, dy = gy - py, mcx = px + mw * 0.5f, mcy = py + mh * 0.5f, best_d2 = 0.0f;
        uint32_t best = 0;
        rec br = m;
        sweep bs = {0};
        int have = 0;
        if (dx == 0.0f && dy == 0.0f) break;
        /* Skipping far boxes avoids the four software divisions of sweep_box. */
        const float x0 = px < gx ? px : gx, x1 = px < gx ? gx : px, y0 = py < gy ? py : gy, y1 = py < gy ? gy : py;
        const float reach = 1.0f + (fabsf(px) + fabsf(gx) + fabsf(py) + fabsf(gy)) * 1e-5f;
        for (uint32_t k = 0; k < b->n; k++) {
            rec r;
            sweep s;
            if (k == i || seen[k >> 5] >> (k & 31) & 1) continue;
            looked++;
            if (!load(b, k, &r)) continue;
            if (r.type == TC_BOX_ONEWAY && !(dy > 0.0f && py <= r.y - mh + EPS)) continue;
            if (x1 < r.x - mw - reach || x0 > r.x + r.w + reach || y1 < r.y - mh - reach || y0 > r.y + r.h + reach) continue;
            if (!sweep_box(px, py, dx, dy, mw, mh, &r, &s) || (r.type == TC_BOX_ONEWAY && s.ny >= 0.0f)) continue;
            float ex = r.x + r.w * 0.5f - mcx, ey = r.y + r.h * 0.5f - mcy, d2 = ex * ex + ey * ey;
            if (!have || s.t < bs.t || (s.t == bs.t && d2 < best_d2)) { have = 1; best = k; br = r; bs = s; best_d2 = d2; }
        }
        if (!have) break;
        seen[best >> 5] |= 1u << (best & 31);
        int leaving = bs.inside && bs.nx * dx + bs.ny * dy > 0.0f;
        if (leaving && br.type != TC_BOX_CROSS) continue;
        put(hits, (int32_t)i, best, bs.t, bs.nx, bs.ny, bs.cx, bs.cy);
        if (leaving || br.type == TC_BOX_CROSS) continue;
        float rx = gx - bs.cx, ry = gy - bs.cy;
        px = bs.cx; py = bs.cy;
        if (br.type == TC_BOX_TOUCH) { gx = px; gy = py; }
        else if (br.type == TC_BOX_BOUNCE) { gx = px + (bs.nx != 0.0f ? -rx : rx); gy = py + (bs.nx != 0.0f ? ry : -ry); }
        else if (bs.nx != 0.0f) gx = px;
        else gy = py;
    }
    pos[0] = gx; pos[1] = gy;
    tc_algo_units(TC_ALGO_BOX_CALL + (uint64_t)looked * TC_ALGO_BOX_TEST + (hits->p ? (uint64_t)hits->n * TC_ALGO_BOX_HIT : 0));
}

void tc_box_query(const tc_box_list *b, float x, float y, float w, float h, tc_box_hits *hits) {
    hits->n = 0; hits->full = 0;
    if (isfinite(x + y + w + h)) {
        w = w > 0.0f ? w : 0.0f; h = h > 0.0f ? h : 0.0f;
        for (uint32_t k = 0; k < b->n; k++) {
            rec r;
            float nx, ny;
            if (!load(b, k, &r) || !(x < r.x + r.w && r.x < x + w && y < r.y + r.h && r.y < y + h)) continue;
            inside_normal(x, y, r.x - w, r.x + r.w, r.y - h, r.y + r.h, &nx, &ny);
            put(hits, -1, k, 0.0f, nx, ny, x, y);
        }
    }
    tc_algo_units(TC_ALGO_BOX_CALL + (uint64_t)b->n * TC_ALGO_BOX_SCAN + (hits->p ? (uint64_t)hits->n * TC_ALGO_BOX_HIT : 0));
}

typedef struct { float x, y, w, h; uint32_t i; } bent;

size_t tc_segs_boxes_scratch(uint32_t nb) { return (size_t)nb * sizeof(bent); }

static int by_x(const void *a, const void *b) {
    const bent *p = a, *q = b;
    if (p->x != q->x) return p->x < q->x ? -1 : 1;
    return p->i < q->i ? -1 : p->i > q->i;
}

static int slab(float p, float d, float lo, float hi, float *tin, float *tout) {
    if (d == 0.0f) {
        if (!(p > lo && p < hi)) return 0;
        *tin = -INFINITY; *tout = INFINITY;
        return 1;
    }
    float a = (lo - p) / d, c = (hi - p) / d;
    *tin = a < c ? a : c; *tout = a < c ? c : a;
    return 1;
}

static int seg_box(float x0, float y0, float dx, float dy, const bent *b, float *t, float *nx, float *ny, float *exit) {
    float xi, xo, yi, yo;
    if (!slab(x0, dx, b->x, b->x + b->w, &xi, &xo) || !slab(y0, dy, b->y, b->y + b->h, &yi, &yo)) return 0;
    float tin = xi > yi ? xi : yi, tout = xo < yo ? xo : yo;
    if (!(tin < tout && tout > 0.0f && tin <= 1.0f)) return 0;
    *exit = tout < 1.0f ? tout : 1.0f;
    if (tin < 0.0f) { *t = 0.0f; inside_normal(x0, y0, b->x, b->x + b->w, b->y, b->y + b->h, nx, ny); return 1; }
    *t = tin;
    *nx = xi >= yi ? (dx > 0.0f ? -1.0f : 1.0f) : 0.0f;
    *ny = xi >= yi ? 0.0f : (dy > 0.0f ? -1.0f : 1.0f);
    return 1;
}

static void insert_sorted(tc_box_hits *h, uint32_t first, const float rec8[TC_HIT_W]) {
    if (!h->p) { h->n++; return; }
    if (h->n >= h->cap) { h->full = 1; return; }
    uint32_t at = h->n++;
    float *r = h->p;
    while (at > first && (r[(size_t)(at - 1) * TC_HIT_W + TC_HIT_T] > rec8[TC_HIT_T] || (r[(size_t)(at - 1) * TC_HIT_W + TC_HIT_T] == rec8[TC_HIT_T] && r[(size_t)(at - 1) * TC_HIT_W + TC_HIT_B] > rec8[TC_HIT_B]))) {
        memcpy(r + (size_t)at * TC_HIT_W, r + (size_t)(at - 1) * TC_HIT_W, TC_HIT_W * sizeof(float));
        at--;
    }
    memcpy(r + (size_t)at * TC_HIT_W, rec8, TC_HIT_W * sizeof(float));
}

/* If order[0] is nb, order[1..nb] holds the order of the last call, which makes the sort by x cheap. */
enum { RESORT_SHIFTS_PER_BOX = 4 };

void tc_segs_boxes(const tc_view *segs, uint32_t ns, uint32_t sstride, const tc_box_list *boxes, int mode, tc_box_hits *hits, void *scratch, uint32_t *order) {
    bent *c = scratch;
    const uint32_t nb = boxes->n;
    uint32_t m = 0, skipped = 0, scanned = 0, tested = 0, shifts = 0;
    float wmax = 0.0f;
    const int memo = order && nb > 1 && order[0] == nb;
    hits->n = 0; hits->full = 0;
    for (uint32_t j = 0; j < nb; j++) {
        uint32_t k = memo ? order[1 + j] : j;
        rec r;
        const int usable = load(boxes, k, &r);
        bent e = {r.x, r.y, r.w, r.h, k};
        if (!usable) { c[nb - 1 - skipped++] = e; continue; }
        c[m++] = e;
        if (e.w > wmax) wmax = e.w;
    }
    if (memo) shifts = tc_resort(c, m, sizeof *c, by_x, RESORT_SHIFTS_PER_BOX * m);
    uint64_t sort_units;
    if (memo && shifts <= RESORT_SHIFTS_PER_BOX * m) sort_units = (uint64_t)shifts * TC_ALGO_SEGB_RESORT_SHIFT;
    else {
        qsort(c, m, sizeof *c, by_x);
        sort_units = (uint64_t)m * (m > 1 ? 32 - (uint32_t)__builtin_clz(m - 1) : 1) * TC_ALGO_SEGB_LOG2 + (memo ? (uint64_t)shifts * TC_ALGO_SEGB_RESORT_SHIFT : 0);
    }
    if (order) {
        for (uint32_t j = 0; j < m; j++) order[1 + j] = c[j].i;
        for (uint32_t j = 0; j < skipped; j++) order[1 + m + j] = c[nb - 1 - j].i;
        order[0] = nb;
    }
    for (uint32_t s = 0; s < ns && !hits->full; s++) {
        float x0 = tcv_rd(segs, sstride * s), y0 = tcv_rd(segs, sstride * s + 1), x1 = tcv_rd(segs, sstride * s + 2), y1 = tcv_rd(segs, sstride * s + 3);
        float dx = mode & TC_SEG_DELTA ? x1 : x1 - x0, dy = mode & TC_SEG_DELTA ? y1 : y1 - y0;
        if (!isfinite(x0 + y0 + dx + dy)) continue;
        x1 = x0 + dx; y1 = y0 + dy;
        float lox = x0 < x1 ? x0 : x1, hix = x0 < x1 ? x1 : x0, loy = y0 < y1 ? y0 : y1, hiy = y0 < y1 ? y1 : y0, best[TC_HIT_W];
        uint32_t lo = 0, hi = m, first = hits->n;
        int have = 0;
        while (lo < hi) { uint32_t mid = (lo + hi) / 2; if (c[mid].x < lox - wmax) lo = mid + 1; else hi = mid; }
        for (uint32_t k = lo; k < m && c[k].x <= hix; k++) {
            const bent *q = &c[k];
            scanned++;
            float h[TC_HIT_W] = {(float)s, (float)q->i, 0, 0, 0, 0, 0, 0};
            if (q->x + q->w < lox || q->y + q->h < loy || q->y > hiy) continue;
            tested++;
            if (!seg_box(x0, y0, dx, dy, q, &h[TC_HIT_T], &h[TC_HIT_NX], &h[TC_HIT_NY], &h[TC_HIT_AUX])) continue;
            h[TC_HIT_X] = x0 + dx * h[TC_HIT_T]; h[TC_HIT_Y] = y0 + dy * h[TC_HIT_T];
            if (mode & TC_SEG_ALL) insert_sorted(hits, first, h);
            else if (!have || h[TC_HIT_T] < best[TC_HIT_T] || (h[TC_HIT_T] == best[TC_HIT_T] && h[TC_HIT_B] < best[TC_HIT_B])) { memcpy(best, h, sizeof best); have = 1; }
            if (hits->full) break;
        }
        if (have) insert_sorted(hits, first, best);
    }
    tc_algo_units(TC_ALGO_SEGB_CALL + (uint64_t)nb * (TC_ALGO_SEGB_BOX + (boxes->stride >= 6 ? TC_ALGO_SEGB_LAYER : 0)) + sort_units + (uint64_t)ns * TC_ALGO_SEGB_SEG + (uint64_t)scanned * TC_ALGO_SEGB_SCAN + (uint64_t)tested * TC_ALGO_SEGB_TEST + (hits->p ? (uint64_t)hits->n * TC_ALGO_SEGB_HIT : 0));
}
