/* Test: the byte path of the terrain() run writer must give the same pixels as the column-by-column path. */
#include "run_host.h"
#include "terrain_run.h"

enum { FB = 50 * 240, CASES = 400 };
static uint32_t lcg(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }

void test_terrain_run(void) {
    static uint8_t byte_path[FB];
    uint32_t seed = 7, units = 0;
    view v;
    memset(&v, 0, sizeof v);
    v.x1 = 400; v.units = &units;
    bay_prepare();
    int blocks = 0;
    for (int cw = 1; cw <= 8; cw *= 2) for (int i = 0; i < CASES; i++) {
        int X = (int)(lcg(&seed) % (uint32_t)(400 / cw)) * cw, y0 = (int)(lcg(&seed) % 240), y1 = (int)(lcg(&seed) % 241);
        uint32_t code = (lcg(&seed) & 0xFFFFu) | (lcg(&seed) % 17u) << 16;
        tc_set_scale(1); tc_color(1); tc_dither(16); tc_drawmode(0); tc_clip_reset(); tc_camera(0, 0); tc_cls(0);
        for (int k = 0; k < FB; k++) tc.fb[k] = (uint8_t)(lcg(&seed) >> 3);
        static uint8_t under[FB];
        memcpy(under, tc.fb, FB);
        write_run(&v, X, cw, 1, y0, y1, code);
        memcpy(byte_path, tc.fb, FB);
        memcpy(tc.fb, under, FB);
        write_run(&v, X, cw, 0, y0, y1, code);
        CHECK(memcmp(byte_path, tc.fb, FB) == 0);
        blocks++;
    }
    printf("test_terrain_run: %d random blocks of 1, 2, 4 and 8 columns: byte path = column path\n", blocks);
}
