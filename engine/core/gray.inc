#include "gray.h"
#include "pic.h"
#include "cols.h"
#include "algo_cost.h"
#if defined(__GNUC__) && !defined(__clang__)
#define GRAY_COLD __attribute__((noinline, optimize("Os")))
#else
#define GRAY_COLD __attribute__((noinline))
#endif
#define LO7 0x7F7F7F7Fu
#define HI1 0x80808080u
#define ONES 0x01010101u

static tc_dots dots_now; static uint32_t dots_key;
GRAY_COLD const tc_dots *tc_dots_of(int mode, int lo, int hi, int ax, int flat) {
    const uint32_t key = 1u | (uint32_t)mode << 1 | (uint32_t)lo << 5 | (uint32_t)hi << 12 | (uint32_t)(ax & 3) << 19 | (uint32_t)flat << 21;
    if (key == dots_key) return &dots_now;
    dots_key = key;
    if (mode == TC_PIC_CONTRAST && !flat) { const int s = hi - lo; hi = lo + s * TC_CONTRAST_HI / 255; lo += s * TC_CONTRAST_LO / 255; }
    const int span = hi - lo;
#define LEVEL_AT(c) (1 + lo + (c) * span / 256)
    for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) {
        const int X = (x + ax) & 3, odd = (X & 1) + 2 * (y & 1), first = mode == TC_PIC_TONES && odd == 0;
        const int c = mode == TC_PIC_TONES ? (odd == 0 ? 51 : odd == 3 ? 204 : 102) : mode == TC_PIC_THRESHOLD ? 95 : tc_bayer4[y][X] * 16 + 8;
        ((uint8_t *)&dots_now.t[y])[x] = (uint8_t)(128 - LEVEL_AT(c));
        if (y < 2) for (int k = 0; k < 2; k++) ((uint8_t *)&dots_now.x[y][k])[x] = (uint8_t)(first ? 128 - LEVEL_AT(k ? 153 : 102) : 0);
    }
    return &dots_now;
}
static inline uint32_t twice(uint32_t g) { g = (g | g << 8) & 0x00FF00FFu; return g * 0x101u; }
static inline unsigned white8(uint32_t a, uint32_t b, uint32_t t) { a = (a + t) >> 7 & ONES; b = (b + t) >> 7 & ONES; return (a << 4 | b) * 0x08040201u >> 24; }
static __attribute__((noinline)) void tones_row(uint8_t *q, int n, const uint32_t *g, const tc_dots *d, int y, int sh, int half) {
    const uint32_t t = d->t[y & 3], v0 = d->x[y & 1][0], v1 = d->x[y & 1][1];
    for (; n > 0; n--) {
        uint32_t a = *g++ >> sh & LO7, b;
        if (half) { b = twice(a >> 16); a = twice(a & 0xFFFF); } else b = *g++ >> sh & LO7;
        *q++ = (uint8_t)~(white8(a, b, t) ^ white8(a, b, v0) ^ white8(a, b, v1));
    }
}
__attribute__((noinline)) void tc_dots_row(uint8_t *q, int n, const uint32_t *g, const tc_dots *d, int y, int sh, int half) {
    const uint32_t t = d->t[y & 3];
    if (d->x[0][0] | d->x[1][0]) { tones_row(q, n, g, d, y, sh, half); return; }
    if (half) {
        const uint32_t e = (t & 0xFF) | (t >> 8 & 0xFF00), o = (t >> 8 & 0xFF) | (t >> 16 & 0xFF00), te = e | e << 16, to = o | o << 16;
        for (; n > 0; n--) { const uint32_t a = *g++ >> sh & LO7; *q++ = (uint8_t)~((((a + te) >> 7 & ONES) * 2 + ((a + to) >> 7 & ONES)) * 0x40100401u >> 24); }
    } else for (; n > 0; n--, g += 2) *q++ = (uint8_t)~white8(g[0] >> sh & LO7, g[1] >> sh & LO7, t);
}

/* Atkinson dithering. near is the sum of the shares of the two previous pixels. Arguments after d are constant per call: no extra loop tests. */
static inline __attribute__((always_inline)) void diffuse(uint8_t *q, int w, const uint8_t *g, tc_diffusion *d, int table, int mask, int flat0, int flat1, int half) {
    int16_t *const e0 = d->e[0], *const e1 = d->e[1], *const e2 = d->e[2];
    const int16_t *in = e0 + 2;
    int16_t *below = e1 + 1, *below2 = e2 + 2;
    const uint8_t *const lut = d->lut;
    int last = 0, near = 0;
    for (int i0 = 0; i0 < w; i0 += 8) {
        const int n = w - i0 < 8 ? w - i0 : 8;
        unsigned ink = 0;
        for (int k = 0; k < n; k++) {
            const int c = half ? g[(i0 + k) >> 1] & mask : *g++ & mask, lum = table ? lut[c] : c;
            int white, p = 0;
            if (c < flat0 || c >= flat1) white = lum >= 128;
            else {
                const int v = lum + *in + near;
                white = v >= 128;
                p = (v - (white ? 255 : 0)) / 8;
            }
            in++;
            *below = (int16_t)(*below + near + p);
            below++;
            *below2++ = (int16_t)p;
            near = last + p;
            last = p;
            ink = ink << 1 | !white;
        }
        q[i0 >> 3] = (uint8_t)(ink << (8 - n));
    }
    *below = (int16_t)(*below + near);
    d->e[0] = e1; d->e[1] = e2; d->e[2] = e0;
}
void tc_diffuse_row(uint8_t *q, int w, const uint8_t *g, tc_diffusion *d, int half) { diffuse(q, w, g, d, d->lut != NULL, d->mask, d->flat0, d->flat1, half); }

static struct { int x, y, scale, mode, lo, hi, w, h; } cv;
GRAY_COLD int tc_gray_begin(uint8_t *g, int stride, int x, int y, int w, int h, int scale, int prefer, int lo, int hi) {
    tc_gray_show();
    tc_surface_end();
    const int whole = !x && !y && w * scale == tc.w && h * scale == tc.h;
    if (((uintptr_t)g | (uintptr_t)stride) & 3 || scale < 1 || scale > 2 || w < 1 || h < 1 || stride < w || x < 0 || y < 0 || x + w * scale > tc.w || y + h * scale > tc.h || (!whole && ((x | (w * scale)) & 7))) return -1;
    lo = lo < 0 ? 0 : lo > 127 ? 127 : lo; hi = hi < lo ? lo : hi > 127 ? 127 : hi;
    cv.x = x; cv.y = y; cv.scale = scale; cv.lo = lo; cv.hi = hi; cv.w = tc.w; cv.h = tc.h; cv.mode = tc_pic_use(prefer);
    tc.gp = g; tc.gstride = stride; tc.mark = 0; tc.w = w; tc.h = h; tc.tone = 127;
    if (!whole || scale > 1) { tc.cam_x = tc.cam_y = 0; tc_clip_reset(); }
    tc_modes(16, TC_DRAW_INK);
    return 0;
}
void tc_gray_stop(void) { if (tc.gp) { tc_surface_end(); tc.gp = NULL; tc.w = cv.w; tc.h = cv.h; tc_modes(tc.dither, tc.drawmode); } }

void tc_gray_moved(uintptr_t from, size_t n, const void *to) { const uintptr_t at = (uintptr_t)tc.gp; if (tc.gp && at - from < n) tc.gp = (uint8_t *)(uintptr_t)to + (at - from); }

typedef struct { const uint8_t *g; const tc_dots *d; tc_diffusion *e; int w, h, stride; } show_job;
static void show_rows(void *ctx, int part) {
    const show_job *const j = ctx; const int s = cv.scale, half = s >> 1, rows = j->h * s, w = j->w * s, n = (w + 7) >> 3, mid = j->e ? rows : rows / 2, y1 = part ? rows : mid;
    for (int y = part ? mid : 0; y < y1; y++) {
        const uint8_t *g = j->g + (size_t)(y >> half) * (size_t)j->stride; uint8_t *q = tc.fb + (size_t)(cv.y + y) * (size_t)tc.stride + (cv.x >> 3);
        if (j->e) tc_diffuse_row(q, w, g, j->e, half);
        else if (!(w & 7)) tc_dots_row(q, n, (const uint32_t *)(const void *)g, j->d, cv.y + y, 0, half);
        else {                                                                              /* The row ends inside a byte. The last pixels come from a copy to avoid a read past the end of the last row. */
            uint32_t end[2] = {0, 0}; const int k = (n - 1) << (3 - half);
            memcpy(end, g + k, (size_t)(j->w - k));
            tc_dots_row(q, n - 1, (const uint32_t *)(const void *)g, j->d, y, 0, half);
            tc_dots_row(q + n - 1, 1, end, j->d, y, 0, half);
        }
    }
}
GRAY_COLD static void show_diffused(show_job *j) {
    uint8_t lut[128]; const int w = j->w * cv.scale; int16_t e[3][w + 4]; memset(e, 0, sizeof e);
    for (int v = 0; v < 128; v++) lut[v] = (uint8_t)(v <= cv.lo ? 0 : v >= cv.hi ? 255 : (v - cv.lo) * 255 / (cv.hi - cv.lo));
    tc_diffusion d = { lut, 127, 1, 127, { e[0], e[1], e[2] } };
    j->e = &d; show_rows(j, 0);
}
void tc_gray_show(void) {
    if (!tc.gp) return;
    show_job j = { tc.gp, NULL, NULL, 0, 0, tc.gstride };
    tc_surface_end();
    j.w = tc.w; j.h = tc.h;
#ifdef TC_TRUE_TONES
    if (tc.over) for (int y = 0; y < j.h * cv.scale; y++) for (int x = 0; x < j.w * cv.scale; x++) {
        const int v = tc.gp[y / cv.scale * tc.gstride + x / cv.scale] & 127; tc_tone_px(cv.x + x, cv.y + y, (uint32_t)(v <= cv.lo ? 0 : v >= cv.hi ? 255 : (v - cv.lo) * 255 / (cv.hi - cv.lo)) * 0x010101u);
    }
#endif
    tc.gp = NULL; tc.w = cv.w; tc.h = cv.h; tc_modes(16, TC_DRAW_INK);
    if (cv.scale > 1 || j.w != cv.w || j.h != cv.h) tc_clip_reset();
    uint32_t units[TC_PAR_MAX] = { (uint32_t)(j.w * j.h) * (uint32_t)(cv.scale * cv.scale) * TC_COST_DRAW3_SHOW_16THS / 16u };
    if (cv.mode == TC_PIC_ATKINSON) { show_diffused(&j); units[0] = TC_PAL_UNITS(TC_PIC_ATKINSON, (uint32_t)(j.w * j.h * cv.scale * cv.scale)); tc_par_charge(units, 1); return; }
    j.d = tc_dots_of(cv.mode, cv.lo, cv.hi, 0, 0);
    const int parts = tc_par_parts();
    if (parts > 1) units[0] = units[1] = units[0] / 2;
    if (parts > 1) tc_par_run(show_rows, &j, parts); else { show_rows(&j, 0); show_rows(&j, 1); }
    tc_par_charge(units, parts);
}

static inline uint32_t add4(uint32_t a, uint32_t b) { const uint32_t s = a + b, o = s & HI1; return (s | (o - (o >> 7))) & LO7; }
static inline uint32_t max4(uint32_t a, uint32_t b) { uint32_t m = (((a | HI1) - b) & HI1) >> 7; m *= 127; return (a & m) | (b & ~m & LO7); }
static inline float grayclamp(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

/* Adds amount (-255..255) in an ellipse: the full value in the middle, zero at the edge. */
GRAY_COLD void tc_glow(int x, int y, int rx, int ry, int amount) {
    if (!tc.gp || rx < 1 || ry < 1) return;
    x -= tc.cam_x; y -= tc.cam_y;
    const int x0 = imax(tc.clip_x0, x - rx), x1 = imin(tc.clip_x1, x + rx + 1), y0 = imax(tc.clip_y0, y - ry), y1 = imin(tc.clip_y1, y + ry + 1), kx = 65536 / rx, ky = 65536 / ry;
    if (x0 >= x1 || y0 >= y1) return;
    tc_chip_acc.pixels += (uint32_t)(x1 - x0) * (uint32_t)(y1 - y0) * TC_COST_GLOW_PIXEL;
    for (int r = y0; r < y1; r++) {
        uint8_t *d = tc.gp + (size_t)r * (size_t)tc.gstride + x0; const int dy = (r - y) * ky >> 8, fy = 65536 - dy * dy; int X = (x0 - x) * kx;
        for (int c = x0; c < x1; c++, d++, X += kx) {
            const int f = fy - (X >> 8) * (X >> 8); if (f <= 0) continue;
            const int v = (*d & 127) + ((f >> 8) * (f >> 8) * amount >> 17); *d = (uint8_t)((*d & 128) | (v < 0 ? 0 : v > 127 ? 127 : v));
        }
    }
}
/* Multiplies the picture by the light (in 1/256): ambient everywhere and lamp i (x, y, r, power) around its position. One value per 4 x 2 pixels. */
typedef struct { const int32_t *lamp; int ambient, n; } light_job;
static void light_rows(void *ctx, int part) {
    const light_job *const j = ctx; const int mid = tc.h / 4 * 2, y1 = part ? tc.h : mid;
    for (int y = part ? mid : 0; y < y1; y += 2) for (int x = 0; x < tc.w; x += 4) {
        int l = j->ambient;
        for (int i = 0; i < j->n; i++) { const int32_t *const p = j->lamp + 4 * i; const int dx = x + 2 - p[0], dy = y + 1 - p[1], f = p[2] - dx * dx - dy * dy; if (f > 0) l += (f >> 4) * p[3] >> 12; }
        if (l > 256) l = 256;
        for (int k = 0; k < 2 && y + k < tc.h; k++) { uint32_t *const d = (uint32_t *)(void *)(tc.gp + (size_t)(y + k) * (size_t)tc.gstride + x); const uint32_t v = *d; *d = (v & HI1) | (((v & 0x007F007Fu) * (uint32_t)l >> 8) & 0x007F007Fu) | (((v >> 8 & 0x007F007Fu) * (uint32_t)l) & 0x7F007F00u); }
    }
}
GRAY_COLD void tc_light(int ambient, const int32_t *lamp, int n) {
    int32_t p[TC_LIGHTS * 4]; if (!tc.gp || n < 0) return;
    if (n > TC_LIGHTS) n = TC_LIGHTS;
    for (int i = 0; i < n; i++) { const int r = imax(1, imin(1000, lamp[4 * i + 2])), r2 = r * r; p[4 * i] = lamp[4 * i] - tc.cam_x; p[4 * i + 1] = lamp[4 * i + 1] - tc.cam_y; p[4 * i + 2] = r2; p[4 * i + 3] = (int32_t)((int64_t)imax(0, imin(1024, lamp[4 * i + 3])) * 65536 / r2); }
    light_job j = { p, imax(0, imin(256, ambient)), n }; const int parts = tc_par_parts();
    if (parts > 1) tc_par_run(light_rows, &j, parts); else { light_rows(&j, 0); light_rows(&j, 1); }
    uint32_t u[TC_PAR_MAX]; for (int i = 0; i < TC_PAR_MAX; i++) u[i] = (uint32_t)(tc.w * tc.h / 8 * (TC_COST_LIGHT_CELL + n * TC_COST_LIGHT_LAMP) / parts);
    tc_par_charge(u, parts);
}

static inline uint32_t mix32(uint32_t a) { a *= 2654435761u; a ^= a >> 15; a *= 2246822519u; return a ^ a >> 13; }
typedef struct { int row, wet; const uint8_t *map; const float *v; } wet_job;
enum { WET_WORDS = 64 };
static void wet_part(void *ctx, int part) {
    const wet_job *const j = ctx; const int words = tc.w >> 2, mid = (words + 3) / 4 * 2, end = part ? words : mid, stride = tc.gstride, h = tc.h, h0 = j->row; uint32_t acc[WET_WORDS], refl[WET_WORDS + 1];
    for (int w0 = part ? mid : 0; w0 < end; w0 += WET_WORDS) {
        const int n = imin(WET_WORDS, end - w0); memset(acc, 0, sizeof acc);
        for (int y = h0; y < h; y += 2) {
            const int dy = y - h0 + 1, sy = h0 - 2 - dy;
            if (sy >= 0) {
                const uint32_t *s = (const uint32_t *)(const void *)(tc.gp + (size_t)sy * (size_t)stride) + w0, *s1 = s + (stride >> 2); const int jump = (int)(mix32((uint32_t)y + (uint32_t)(int)j->v[4] * 64u) & 2);
                for (int x = 0; x < n; x++) { const uint32_t a = acc[x], q = max4(s[x] & LO7, s1[x] & LO7); acc[x] = max4(a - (a >> 3 & 0x0F0F0F0Fu), jump ? q << 8 | (q & 255) : q); }
            } else for (int x = 0; x < n; x++) { const uint32_t a = acc[x]; acc[x] = a - (a >> 3 & 0x0F0F0F0Fu) - (a >> 5 & 0x03030303u); }
            const uint8_t *P = NULL; int X = 0, dX = 0;
            if (j->map) { const float z = j->v[2] * j->v[1] / (float)dy, wx = z / j->v[1] * 32; P = j->map + ((int)((j->v[3] + z) * 4) & 63) * 64; X = (int)((-j->v[0] / 8 * wx + 32) * 256); dX = (int)(wx * 256); X += dX * (w0 / 2); }
            for (int x = 0; x < n; x += 2, X += dX) { const int p = P ? P[X >> 8 & 63] : j->wet; for (int k = x; k < x + 2 && k < n; k++) { const uint32_t a = acc[k]; refl[k] = (p & 2 ? a >> 1 & 0x3F3F3F3Fu : 0) + (p & 1 ? a >> 2 & 0x1F1F1F1Fu : 0); } }
            for (int k = 0; k < 2 && y + k < h; k++) {
                uint32_t *const d = (uint32_t *)(void *)(tc.gp + (size_t)(y + k) * (size_t)stride) + w0;
                for (int x = 0; x < n; x++) { const uint32_t g = d[x], m = g & HI1; if (m) d[x] = add4(g & LO7, refl[x] & ((m >> 7) * 127)) | m; }
            }
        }
    }
}
/* wet (1..3) is the reflected light in quarters. map holds 64 x 64 such values (0..3) for ground cells of 25 cm, placed by v. */
GRAY_COLD int tc_reflect(int row, int wet, const uint8_t *map, const float v[5]) {
    if (!tc.gp) return -1;
    row = imax(0, row - tc.cam_y); if (row >= tc.h || (map && !(v[1] > 0))) return map && !(v[1] > 0) ? -1 : 0;
    const wet_job j = { row, wet, map, v }; const int parts = tc_par_parts();
    if (parts > 1) tc_par_run(wet_part, (void *)(uintptr_t)&j, parts); else { wet_part((void *)(uintptr_t)&j, 0); wet_part((void *)(uintptr_t)&j, 1); }
    uint32_t u[TC_PAR_MAX]; for (int i = 0; i < TC_PAR_MAX; i++) u[i] = (uint32_t)((tc.h - row) * tc.w / 4 * TC_COST_REFLECT_WORD / parts);
    tc_par_charge(u, parts);
    return 0;
}

enum { RINGS = 8 };
static inline int gfloor(float x) { const int i = (int)x; return i - ((float)i > x); }
typedef struct { const uint8_t *a; uint8_t *b; const uint8_t *ring; int sa, sb, last; float am, x, y; } smear_job;
static void smear_part(void *ctx, int part) {
    const smear_job *const j = ctx; const int w = tc.w & ~3, h = tc.h, mid = h / 2, y1 = part ? h : mid, words = w >> 2, last = j->last; const float cx = j->x, cy = j->y, up = 22 / (float)h; float zoom[RINGS]; int X0[RINGS], Z[RINGS];
    for (int q = 0; q < RINGS; q++) { const float z = 1 - j->am * (float)q; zoom[q] = z; Z[q] = (int)(z * 65536) * 4; X0[q] = (int)((cx + (2 - cx) * z - 1.5f) * 65536); }
    for (int y = part ? mid : 0; y < y1; y++) {
        const float dd = (float)y + 0.5f - cy; const int ry = (int)grayclamp((dd < 0 ? -dd : dd) * up - 1.4f, 0, 7); const uint8_t *row[RINGS];
        for (int q = ry; q < RINGS; q++) row[q] = j->a + (size_t)imax(0, imin(h - 1, gfloor(cy + dd * zoom[q]))) * (size_t)j->sa;
        const uint32_t *c = (const uint32_t *)(const void *)(j->a + (size_t)y * (size_t)j->sa); uint32_t *d = (uint32_t *)(void *)(j->b + (size_t)y * (size_t)j->sb);
        for (int x = 0; x < words; x++) {
            const int q = imax(ry, j->ring[x]); const uintptr_t at = (uintptr_t)(row[q] + imax(0, imin(w - 4, (X0[q] + Z[q] * x) >> 16)));
            const unsigned k = (at & 3) * 8; const uint32_t lo = *(const uint32_t *)(at & ~(uintptr_t)3), hi = *(const uint32_t *)((at + 3) & ~(uintptr_t)3);
            const uint32_t s = (lo >> k | hi << 1 << (31 - k)) & LO7, p = *c++ & LO7; uint32_t v = (p & s) + ((p ^ s) >> 1 & LO7);
            if (last) v = add4(v, v >> 2 & 0x1F1F1F1Fu);                                                     /* Averaging darkens small bright spots, so the last pass adds a quarter. */
            *d++ = v;
        }
    }
}
/* tmp is a scratch buffer of w * h bytes and is overwritten. The marks of the picture are lost. */
GRAY_COLD int tc_smear(uint8_t *tmp, int len, float x, float y, float amount) {
    const int w = tc.w & ~3; if (!tc.gp || (uintptr_t)tmp & 3 || len < w * tc.h) return -1;
    const int parts = tc_par_parts(); uint8_t ring[(w >> 2) + 1]; const float cx = x - (float)tc.cam_x;
    for (int i = 0; i < w >> 2; i++) { const float ax = (float)i * 4 + 2 - cx; ring[i] = (uint8_t)grayclamp((ax < 0 ? -ax : ax) * 22 / (float)w - 1.4f, 0, 7); }
    for (int k = 0; k < 2; k++) {
        const smear_job j = { k ? tmp : tc.gp, k ? tc.gp : tmp, ring, k ? w : tc.gstride, k ? tc.gstride : w, k, amount * (float)(1 << k) / 24, cx, y - (float)tc.cam_y };
        if (parts > 1) tc_par_run(smear_part, (void *)(uintptr_t)&j, parts); else { smear_part((void *)(uintptr_t)&j, 0); smear_part((void *)(uintptr_t)&j, 1); }
    }
    uint32_t u[TC_PAR_MAX]; for (int i = 0; i < TC_PAR_MAX; i++) u[i] = (uint32_t)(w * tc.h / 2 * TC_COST_SMEAR_WORD / parts);
    tc_par_charge(u, parts);
    return 0;
}
#undef LO7
#undef HI1
#undef ONES
