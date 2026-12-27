#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "tc.h"
#include "tc_state.h"
#include "gfx_cost.h"
#include "terrain_scene.h"

int test_failures;
uint64_t tc_host_entropy(void) { return 0x5EED; }
void tc_host_save_load(uint8_t *buf, int len) { memset(buf, 0, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { (void)buf; (void)len; }

static double now_ns(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec * 1e9 + (double)t.tv_nsec; }
static uint64_t frame_hash(void) {
    uint64_t h = 1469598103934665603ull;
    for (int y = 0; y < 240; y++) for (int x = 0; x < 400; x++) h = (h ^ (uint32_t)tc_pget(x, y)) * 1099511628211ull;
    return h;
}
static void dump(const char *name) {
    FILE *f = fopen(name, "wb");
    if (!f) return;
    fprintf(f, "P1\n400 240\n");
    for (int y = 0; y < 240; y++) { for (int x = 0; x < 400; x++) fputc(tc_pget(x, y) ? '1' : '0', f); fputc('\n', f); }
    fclose(f);
}
static long ground_pixels(void) { long n = 0; for (int x = 0; x < 400; x++) { int t = tc_col_top(x); if (t != TC_COL_NONE) n += 240 - t; } return n; }

int main(void) {
    static const float widths[] = {0, 1, 2, 4, 8};
    for (int w = 0; w < 5; w++) for (int parts = 2; parts >= 1; parts--) {
        ts_build(6.0f, 74.0f, 8.0f, 0.16f, widths[w]);
        if (getenv("YSTEP")) ts_cam[CAM_YSTEP] = (float)atof(getenv("YSTEP"));
        tc_par_set_max(parts);
        tc_set_scale(1); tc_color(1); tc_dither(16); tc_drawmode(0); tc_clip_reset(); tc_camera(0, 0);
        tc_cls(0); tc_chip_acc.pixels = 0;
        if (ts_draw()) { printf("terrain failed\n"); return 1; }
        uint32_t u = tc_chip_acc.pixels;
        long gp = ground_pixels();
        if (getenv("DUMP") && parts == 2) { char nm[256]; snprintf(nm, sizeof nm, "%s-cw%d.pbm", getenv("DUMP"), (int)widths[w]); dump(nm); }
        uint64_t hash = frame_hash();
        double t = now_ns();
        for (int i = 0; i < 20; i++) { tc_cls(0); ts_draw(); }
        t = (now_ns() - t) / 20;
        printf("cw %s%d parts %d: %8u units = %6.2f ms of the model, ground %ld px, hash %016llx, native %.0f us\n", widths[w] == 0 ? "auto->" : "", widths[w] == 0 ? 0 : (int)widths[w], parts, u, (double)u * (double)tc_chip_coeff_ns(TC_CHIP_PIXEL) / 1e6, gp, (unsigned long long)hash, t / 1000);
    }
    return 0;
}
