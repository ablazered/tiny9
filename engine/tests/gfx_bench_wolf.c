/* Benchmark of a Wolfenstein-like frame on the chip cost model. With a folder argument, the program also writes each frame as frame-N.pgm. */
#include <stdio.h>
#include "wolf_scene.h"
#include "gfx_cost.h"

int test_failures;
uint64_t tc_host_entropy(void) { return 0x5EED; }
void tc_host_save_load(uint8_t *buf, int len) { memset(buf, 0, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { (void)buf; (void)len; }

static double ms_of(uint32_t units) { return (double)units * (double)tc_chip_coeff_ns(TC_CHIP_PIXEL) / 1.0e6; }
typedef struct { float x, z, yaw; } pose;

static void clear_screen(void) { tc_set_scale(1); tc_color(1); tc_dither(16); tc_drawmode(0); tc_clip_reset(); tc_camera(0, 0); tc_cls(0); }

static void walk(const char *name, const wolf *w, const pose *ps, int n, int textured, int flat, int panels, const char *dump) {
    double sum[2] = {0, 0}, worst[2] = {0, 0};
    for (int i = 0; i < n; i++) for (int parts = 1; parts <= 2; parts++) {
        float v[CAM_FIELDS];
        tc_cam c;
        const char *why = "";
        wolf_cam(v, ps[i].x, ps[i].z, ps[i].yaw, textured, flat);
        tc_bytes raw = {(const uint8_t *)v, sizeof v};
        tc_cam_parse(&raw, &c, &why);
        tc_grid g = wolf_grid(w, panels);
        tc_par_set_max(parts);
        clear_screen();
        uint32_t u0 = tc_chip_acc.pixels;
        if (tc_gridview(&g, &c, &why)) { printf("gridview: %s\n", why); test_failures++; return; }
        double ms = ms_of(tc_chip_acc.pixels - u0);
        sum[parts - 1] += ms; if (ms > worst[parts - 1]) worst[parts - 1] = ms;
        if (dump && parts == 1 && textured == 1 && flat == 1 && panels == 1) {
            char path[256];
            snprintf(path, sizeof path, "%s/frame-%02d.pgm", dump, i);
            FILE *f = fopen(path, "wb");
            if (f) { fprintf(f, "P5\n400 240\n255\n"); for (int y = 0; y < 240; y++) for (int x = 0; x < 400; x++) fputc(tc_pget(x, y) ? 0 : 255, f); fclose(f); }
        }
    }
    printf("%-44s 1 core: mean %6.2f ms, worst %6.2f ms;  2 cores: mean %6.2f ms, worst %6.2f ms\n", name, sum[0] / n, worst[0], sum[1] / n, worst[1]);
}

int main(int argc, char **argv) {
    static wolf w;
    static pose walkp[48];
    wolf_level(&w);
    for (int i = 0; i < 48; i++) {
        walkp[i].x = 8.0f * (float)(i % 7) + 4.5f + 0.9f * sinf((float)i); walkp[i].z = 8.0f * (float)((i / 7) % 6) + 4.5f + 0.9f * cosf((float)i * 1.7f); walkp[i].yaw = 20.0f + 13.0f * (float)i;
    }
    printf("chip profile %s, %u ns a pixel unit\n", tc_chip_profile(), (unsigned)tc_chip_coeff_ns(TC_CHIP_PIXEL));
    walk("bitmap walls, doors, flat floor", &w, walkp, 48, 1, 1, 1, argc > 1 ? argv[1] : NULL);
    walk("bitmap walls, flat floor, no doors", &w, walkp, 48, 1, 1, 0, NULL);
    walk("bitmap walls, doors, world floor", &w, walkp, 48, 1, 0, 1, NULL);
    walk("4x4 patterns, no doors, flat floor", &w, walkp, 48, 0, 1, 0, NULL);
    walk("4x4 patterns, no doors, world floor", &w, walkp, 48, 0, 0, 0, NULL);
    return test_failures != 0;
}
