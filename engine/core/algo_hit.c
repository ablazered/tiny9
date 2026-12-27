/* Boxes overlap when they share area: touching edges do not count, and an empty box overlaps nothing. */
#include <math.h>
#include <stdlib.h>
#include "algo.h"
#include "algo_cost.h"
#include "algo_resort.h"

typedef struct { float x; uint32_t i; } entry;

static int by_x(const void *a, const void *b) {
    const entry *p = a, *q = b;
    if (p->x != q->x) return p->x < q->x ? -1 : 1;
    return p->i < q->i ? -1 : p->i > q->i;
}

static int by_key(const void *a, const void *b) {
    uint64_t p = *(const uint64_t *)a, q = *(const uint64_t *)b;
    return p < q ? -1 : p > q;
}

size_t tc_overlaps_scratch(uint32_t n) { return (size_t)n * sizeof(entry); }

uint32_t tc_overlaps(const tc_box *r, uint32_t n, int64_t split, uint64_t *out, uint32_t max, void *scratch) {
    entry *e = scratch;
    uint32_t m = 0, found = 0;
    for (uint32_t i = 0; i < n; i++) if (r[i].w > 0 && r[i].h > 0) e[m++] = (entry){r[i].x, i};
    qsort(e, m, sizeof *e, by_x);
    for (uint32_t a = 0; a < m && found < max; a++) {
        const tc_box *p = &r[e[a].i];
        for (uint32_t b = a + 1; b < m && found < max; b++) {
            const tc_box *q = &r[e[b].i];
            if (q->x >= p->x + p->w) break;
            if (!(p->x < q->x + q->w && p->y < q->y + q->h && q->y < p->y + p->h)) continue;
            uint32_t i = e[a].i, j = e[b].i;
            if (split >= 0) {
                if ((i < split) == (j < split)) continue;
                if (i >= split) { uint32_t t = i; i = j; j = t; }
                j -= (uint32_t)split;
            } else if (i > j) { uint32_t t = i; i = j; j = t; }
            if (out) out[found] = (uint64_t)i << 32 | j;
            found++;
        }
    }
    if (out) qsort(out, found, sizeof *out, by_key);
    uint32_t lg = 1;
    for (uint32_t k = m; k > 2; k >>= 1) lg++;
    tc_algo_units((uint64_t)m * lg * TC_ALGO_OVERLAPS_BOX_LOG2 + (out ? (uint64_t)found * TC_ALGO_OVERLAPS_PAIR : 0));
    return found;
}

typedef struct { float x, y, r; uint32_t i; } circ;

size_t tc_segs_circles_scratch(uint32_t nc) { return (size_t)nc * sizeof(circ); }

static int by_cx(const void *a, const void *b) {
    const circ *p = a, *q = b;
    if (p->x != q->x) return p->x < q->x ? -1 : 1;
    return p->i < q->i ? -1 : p->i > q->i;
}

static float fld(const tc_view *v, uint32_t i) {
    if (v->kind == TC_AK_F32) return tcv_ld_f32(v->p, i);
    return (float)tcv_get(v, i);
}

static int seg_circle(float px, float py, float dx, float dy, const circ *c, float *t) {
    float fx = px - c->x, fy = py - c->y, a = dx * dx + dy * dy, b = 2.0f * (fx * dx + fy * dy), cc = fx * fx + fy * fy - c->r * c->r;
    if (cc <= 0) { *t = 0; return 1; }
    if (a == 0) return 0;
    float disc = b * b - 4.0f * a * cc;
    if (disc < 0) return 0;
    float u = (-b - sqrtf(disc)) / (2.0f * a);
    if (!(u >= 0 && u <= 1)) return 0;
    *t = u;
    return 1;
}

/* If order[0] == nc, order[1..nc] holds the previous sort order by x. */
enum { RESORT_SHIFTS_PER_CIRCLE = 4 };

static float gather(circ *c, const tc_view *circles, uint32_t nc, uint32_t cstride, const uint32_t *order, int *nan) {
    float rmax = 0;
    *nan = 0;
    for (uint32_t j = 0; j < nc; j++) {
        uint32_t k = order ? order[j] : j;
        c[j] = (circ){fld(circles, cstride * k), fld(circles, cstride * k + 1), fld(circles, cstride * k + 2), k};
        if (c[j].r > rmax) rmax = c[j].r;
        if (c[j].x != c[j].x) *nan = 1;
    }
    return rmax;
}

uint32_t tc_segs_circles(const tc_view *segs, uint32_t ns, uint32_t sstride, const tc_view *circles, uint32_t nc, uint32_t cstride, int mode, tc_seg_hit *out, uint32_t cap, void *scratch, int *full, uint32_t *order) {
    circ *c = scratch;
    uint32_t found = 0, tested = 0, shifts = 0;
    uint64_t sort_units;
    int nan, resort = order && nc > 1 && order[0] == nc;
    *full = 0;
    float rmax = gather(c, circles, nc, cstride, resort ? order + 1 : NULL, &nan);
    if (nan && resort) { resort = 0; rmax = gather(c, circles, nc, cstride, NULL, &nan); }
    if (resort) shifts = tc_resort(c, nc, sizeof *c, by_cx, RESORT_SHIFTS_PER_CIRCLE * nc);
    if (resort && shifts <= RESORT_SHIFTS_PER_CIRCLE * nc) sort_units = (uint64_t)nc * TC_ALGO_SEGS_RESORT + (uint64_t)shifts * TC_ALGO_SEGS_RESORT_SHIFT;
    else {
        qsort(c, nc, sizeof *c, by_cx);
        sort_units = (uint64_t)nc * (nc > 1 ? 32 - (uint32_t)__builtin_clz(nc - 1) : 1) * TC_ALGO_SEGS_CIRCLE_LOG2 + (resort ? (uint64_t)nc * TC_ALGO_SEGS_RESORT + (uint64_t)shifts * TC_ALGO_SEGS_RESORT_SHIFT : 0);
    }
    if (order) { for (uint32_t j = 0; j < nc; j++) order[1 + j] = c[j].i; order[0] = nc; }
    for (uint32_t s = 0; s < ns && !*full; s++) {
        float x0 = fld(segs, sstride * s), y0 = fld(segs, sstride * s + 1), x1 = fld(segs, sstride * s + 2), y1 = fld(segs, sstride * s + 3);
        float dx = mode & TC_SEG_DELTA ? x1 : x1 - x0, dy = mode & TC_SEG_DELTA ? y1 : y1 - y0;
        x1 = x0 + dx; y1 = y0 + dy;
        float lox = x0 < x1 ? x0 : x1, hix = x0 < x1 ? x1 : x0, loy = y0 < y1 ? y0 : y1, hiy = y0 < y1 ? y1 : y0;
        uint32_t lo = 0, hi = nc, first = found;
        while (lo < hi) { uint32_t mid = (lo + hi) / 2; if (c[mid].x < lox - rmax) lo = mid + 1; else hi = mid; }
        int have = 0;
        tc_seg_hit best = {0, 0, 0};
        for (uint32_t k = lo; k < nc && c[k].x <= hix + rmax; k++) {
            const circ *q = &c[k];
            if (q->x + q->r < lox || q->x - q->r > hix || q->y + q->r < loy || q->y - q->r > hiy) continue;
            float t;
            tested++;
            if (!seg_circle(x0, y0, dx, dy, q, &t)) continue;
            if (mode & TC_SEG_ALL) {
                if (found >= cap) { *full = 1; break; }
                uint32_t at = found++;
                while (at > first && (out[at - 1].t > t || (out[at - 1].t == t && out[at - 1].circle > q->i))) { out[at] = out[at - 1]; at--; }
                out[at] = (tc_seg_hit){s, q->i, t};
            } else if (!have || t < best.t || (t == best.t && q->i < best.circle)) { best = (tc_seg_hit){s, q->i, t}; have = 1; }
        }
        if (have) { if (found >= cap) { *full = 1; break; } out[found++] = best; }
    }
    tc_algo_units(TC_ALGO_SEGS_CALL + sort_units + (uint64_t)ns * TC_ALGO_SEGS_SEG + (uint64_t)tested * TC_ALGO_SEGS_TEST + (uint64_t)found * TC_ALGO_SEGS_HIT);
    return found;
}
