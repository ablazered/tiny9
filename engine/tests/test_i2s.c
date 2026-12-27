/* Tests of the picture converter (cli/src/i2s.c). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "i2s.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static uint8_t *flat(int w, int h, int v) { uint8_t *p = malloc((size_t)w * (size_t)h); memset(p, v, (size_t)w * (size_t)h); return p; }
static int bit(const I2sOut *o, int plane, int x, int y) { int stride = (o->w + 7) / 8; return (o->data[(size_t)plane * (size_t)stride * (size_t)o->h + (size_t)y * (size_t)stride + (size_t)(x >> 3)] >> (7 - (x & 7))) & 1; }
static int ink_count(const I2sOut *o) { int n = 0; for (int y = 0; y < o->h; y++) for (int x = 0; x < o->w; x++) n += bit(o, 0, x, y); return n; }
static I2sOpts base(int method, int w, int h) { I2sOpts o; i2s_defaults(&o); o.method = method; o.out_w = w; o.out_h = h; o.autolevel = 0; return o; }
static int run(const uint8_t *g, const uint8_t *a, int w, int h, const I2sOpts *o, I2sOut *out) { char err[200]; int rc = i2s_convert(g, a, w, h, o, out, err, sizeof err); if (rc) printf("  (%s)\n", err); return rc; }

static void flat_levels(void) {
    uint8_t *g = flat(32, 32, 128);
    I2sOpts o = base(I2S_BAYER, 32, 32); I2sOut r;
    CHECK(!run(g, NULL, 32, 32, &o, &r), "bayer converts");
    CHECK(ink_count(&r) == 32 * 32 / 2, "bayer on gray 128 inks half (%d)", ink_count(&r));
    CHECK(r.planes == 2 && r.len == 2 * 4 * 32 && r.tiles == 16, "bayer sheet 32x32: two planes of 128 bytes, 16 tiles (%zu, %d)", r.len, r.tiles);
    i2s_free(&r);
    o.bayer = 8; CHECK(!run(g, NULL, 32, 32, &o, &r) && ink_count(&r) == 32 * 32 / 2, "bayer 8x8 on gray 128 inks half"); i2s_free(&r);
    memset(g, 64, 32 * 32);
    o.bayer = 4; CHECK(!run(g, NULL, 32, 32, &o, &r) && ink_count(&r) == 32 * 32 * 3 / 4, "bayer on gray 64 inks 3/4 (%d)", ink_count(&r)); i2s_free(&r);
    o.method = I2S_FS; CHECK(!run(g, NULL, 32, 32, &o, &r) && abs(ink_count(&r) - 32 * 32 * 3 / 4) <= 24, "Floyd-Steinberg on gray 64 inks about 3/4 (%d)", ink_count(&r)); i2s_free(&r);
    o.method = I2S_THRESH; o.threshold = 100; CHECK(!run(g, NULL, 32, 32, &o, &r) && ink_count(&r) == 32 * 32, "threshold 100 inks gray 64 entirely"); i2s_free(&r);
    o.threshold = 64; CHECK(!run(g, NULL, 32, 32, &o, &r) && ink_count(&r) == 0, "threshold 64 leaves gray 64 paper (gray < threshold is ink)"); i2s_free(&r);
    o.threshold = 100; o.invert = 1; CHECK(!run(g, NULL, 32, 32, &o, &r) && ink_count(&r) == 0, "invert swaps ink and paper"); i2s_free(&r);
    free(g);
}
static void determinism_and_mask(void) {
    int w = 40, h = 30; uint8_t *g = malloc((size_t)w * (size_t)h), *a = malloc((size_t)w * (size_t)h);
    for (int i = 0; i < w * h; i++) { g[i] = (uint8_t)((i * 37) & 255); a[i] = (uint8_t)((i % w) < 10 ? 0 : 255); }
    for (int m = 0; m < 4; m++) {
        I2sOpts o = base(m, w, h); I2sOut x, y; o.transparent = I2S_T_ALPHA;
        CHECK(!run(g, a, w, h, &o, &x) && !run(g, a, w, h, &o, &y), "method %d converts twice", m);
        CHECK(x.len == y.len && !memcmp(x.data, y.data, x.len), "method %d gives the same bytes twice", m);
        int bad = 0, clear = 0;
        for (int yy = 0; yy < h; yy++) for (int xx = 0; xx < w; xx++) { bad += bit(&x, 0, xx, yy) > bit(&x, 1, xx, yy); clear += !bit(&x, 1, xx, yy); if (xx < 10 && bit(&x, 1, xx, yy)) bad++; if (xx >= 10 && !bit(&x, 1, xx, yy)) bad++; }
        CHECK(!bad && clear == 10 * h, "method %d: mask = alpha, ink inside the mask (bad %d, clear %d)", m, bad, clear);
        CHECK(x.clear == clear, "method %d: clear count %d", m, x.clear);
        i2s_free(&x); i2s_free(&y);
    }
    I2sOpts o = base(I2S_FS, w, h); I2sOut r;
    o.transparent = I2S_T_PAPER; CHECK(!run(g, a, w, h, &o, &r) && r.planes == 1 && r.len == 5 * 30, "paper mode: one plane of 5 x 30 bytes (%zu)", r.len); i2s_free(&r);
    o.transparent = I2S_T_NONE; CHECK(!run(g, a, w, h, &o, &r) && r.planes == 2 && r.clear == 0, "none mode: two planes, nothing clear"); i2s_free(&r);
    free(g); free(a);
}
static void white_flood(void) {
    int w = 12, h = 12; uint8_t *g = flat(w, h, 255);
    for (int y = 2; y < 10; y++) for (int x = 2; x < 10; x++) g[y * w + x] = 0;
    for (int y = 4; y < 8; y++) for (int x = 4; x < 8; x++) g[y * w + x] = 255;
    I2sOpts o = base(I2S_THRESH, w, h); I2sOut r; o.transparent = I2S_T_WHITE;
    CHECK(!run(g, NULL, w, h, &o, &r), "white flood converts");
    CHECK(!bit(&r, 1, 0, 0) && !bit(&r, 1, 11, 11) && bit(&r, 1, 5, 5) && !bit(&r, 0, 5, 5) && bit(&r, 0, 3, 3), "outside white is clear, the island stays paper, the ring stays ink"); i2s_free(&r);
    free(g);
}
static void geometry(void) {
    uint8_t *g = flat(100, 50, 0); I2sOut r; I2sOpts o = base(I2S_THRESH, 0, 0);
    CHECK(!run(g, NULL, 100, 50, &o, &r) && r.w == 400 && r.h == 200, "no size: fits 400x240 keeping the aspect (%dx%d)", r.w, r.h); i2s_free(&r);
    o.out_w = 50; CHECK(!run(g, NULL, 100, 50, &o, &r) && r.w == 50 && r.h == 25, "width only keeps the aspect (%dx%d)", r.w, r.h); i2s_free(&r);
    o.out_w = 60; o.out_h = 60; o.fit = I2S_FIT_CONTAIN; o.transparent = I2S_T_ALPHA;
    CHECK(!run(g, NULL, 100, 50, &o, &r) && r.w == 60 && r.h == 60, "contain in 60x60"); i2s_free(&r);
    o.transparent = I2S_T_NONE; CHECK(!run(g, NULL, 100, 50, &o, &r) && ink_count(&r) == 60 * 30 && !bit(&r, 0, 30, 5) && bit(&r, 0, 30, 30), "contain: the picture (60x30, black) is centered, the bars are paper"); i2s_free(&r);
    o.fit = I2S_FIT_COVER; CHECK(!run(g, NULL, 100, 50, &o, &r) && ink_count(&r) == 60 * 60, "cover fills the canvas"); i2s_free(&r);
    o.fit = I2S_FIT_STRETCH; CHECK(!run(g, NULL, 100, 50, &o, &r) && ink_count(&r) == 60 * 60, "stretch fills the canvas"); i2s_free(&r);
    o.out_w = 30; o.out_h = 0; o.fit = I2S_FIT_CONTAIN; o.tile_w = 16; o.tile_h = 16;
    CHECK(!run(g, NULL, 100, 50, &o, &r) && r.w == 32 && r.h == 16 && r.tiles == 2 && r.tw == 16, "a tile size rounds the canvas up (%dx%d, %d tiles)", r.w, r.h, r.tiles); i2s_free(&r);
    memset(&o, 0, sizeof o); i2s_defaults(&o); o.method = I2S_THRESH; o.crop[0] = 50; o.crop[2] = 50; o.crop[3] = 50; o.out_w = 10; o.out_h = 10;
    for (int y = 0; y < 50; y++) for (int x = 0; x < 50; x++) g[y * 100 + x] = 255;
    CHECK(!run(g, NULL, 100, 50, &o, &r) && ink_count(&r) == 100, "crop takes the right half only"); i2s_free(&r);
    o.crop[2] = 60; { char err[200]; CHECK(i2s_convert(g, NULL, 100, 50, &o, &r, err, sizeof err) == -1 && strstr(err, "crop"), "a crop outside the picture is refused: %s", err); }
    free(g);
}
static void grid(void) {
    int w = 40, h = 20; uint8_t *g = malloc((size_t)w * (size_t)h);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) g[y * w + x] = (uint8_t)((((x / 10) + 4 * (y / 10)) % 2) ? 255 : 0);
    I2sOpts o = base(I2S_THRESH, 0, 0); I2sOut r; o.grid_c = 4; o.grid_r = 2; o.tile_w = 8; o.tile_h = 8;
    CHECK(!run(g, NULL, w, h, &o, &r) && r.w == 32 && r.h == 16 && r.tw == 8 && r.tiles == 8, "grid 4x2 of 8x8 tiles: sheet 32x16, 8 tiles (%dx%d, %d)", r.w, r.h, r.tiles);
    int ok = 1;
    for (int k = 0; k < 8; k++) { int cx = (k % 4) * 8, cy = (k / 4) * 8, want = (k % 2) == 0; ok &= bit(&r, 0, cx + 4, cy + 4) == want && bit(&r, 0, cx, cy) == want; }
    CHECK(ok, "every cell lands in its tile, in reading order"); i2s_free(&r);
    o.tile_w = o.tile_h = 0; { char err[200]; CHECK(i2s_convert(g, NULL, w, h, &o, &r, err, sizeof err) == -1, "a grid with no tile size is refused: %s", err); }
    free(g);
}
int main(void) {
    flat_levels(); determinism_and_mask(); white_flood(); geometry(); grid();
    if (fails) { printf("%d failure(s)\n", fails); return 1; }
    puts("test_i2s: all ok");
    return 0;
}
