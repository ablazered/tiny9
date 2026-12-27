#include <stdlib.h>
#include "grid_scene.h"
#include "gfx_cost.h"
#include "sheet.h"

static int row_boundary(const uint8_t *s, int y, float x, int *b) {
    int best = 0, seen = 0;
    for (int d = -5; d <= 5; d++) {
        int c = (int)floorf(x) + d;
        if (c < 1 || c > 399 || s[y * 400 + c - 1] == s[y * 400 + c]) continue;
        if (!seen || fabsf((float)c - x) < fabsf((float)best - x)) { best = c; seen = 1; }
    }
    *b = best;
    return seen;
}

static void test_edges(void) {
    static scene s;
    static uint8_t snap[400 * 240];
    static const view_pose poses[3] = {{8.0f, 3.0f, 1.5f, 0.0f, 0.0f}, {7.2f, 2.5f, 1.2f, 12.0f, 8.0f}, {8.6f, 4.0f, 1.7f, -10.0f, -6.0f}};
    memset(&s, 0, sizeof s);
    room(&s, 6, 1, 9, 20, 0.0f, 3.0f);
    mats_flat(&s, 2, 1, 1);
    for (int p = 0; p < 3; p++) {
        float v[CAM_FIELDS], worst = 0.0f;
        tc_cam c;
        tc_vcam cam;
        int found = 0, total = 0;
        cam_make(v, &poses[p], 0);
        v[CAM_SUN_E] = v[CAM_SUN_N] = 0.0f;
        render(&s, v, snap, 0);
        cam_of(v, &c); tc_vcam_make(&c, &cam);
        for (int k = 0; k < 4; k++) {
            float wx = k < 2 ? 6.0f : 10.0f, wh = (k & 1) ? 3.0f : 0.0f;
            for (int i = 0; i < 300; i++) {
                float z = 4.0f + 16.0f * (float)i / 299.0f, sx, sy, d, nx, ny, nd;
                int b;
                if (!tc_vcam_project(&c, &cam, wx, z, wh, &sx, &sy, &d) || sy < 6.0f || sy > 233.0f || sx < 8.0f || sx > 390.0f || !tc_vcam_project(&c, &cam, wx, z + 0.02f, wh, &nx, &ny, &nd)) continue;
                float dx = nx - sx, dy = ny - sy, len = sqrtf(dx * dx + dy * dy);
                if (!(len > 1e-4f) || fabsf(dy) < 0.35f * len) continue;
                int row = (int)floorf(sy);
                float at = sx + dx / (dy != 0.0f ? dy : 1e-6f) * ((float)row + 0.5f - sy);
                total++;
                if (!row_boundary(snap, row, at, &b)) continue;
                found++;
                float e = fabsf((float)b - at) * fabsf(dy) / len;
                if (e > worst) worst = e;
            }
        }
        printf("test_grid: pose %d: %d of %d edge points found, worst error %.2f px\n", p, found, total, worst);
        CHECK(total > 300 && found * 10 > total * 9);
        CHECK(worst <= 1.0f);
    }
}

static void test_chamber(void) {
    static scene s;
    static uint8_t a[400 * 240], b[400 * 240];
    static const view_pose poses[5] = {{3.5f, 3.5f, 1.5f, 45.0f, 0.0f}, {9.5f, 3.2f, 2.4f, 100.0f, 10.0f}, {13.5f, 13.5f, 1.0f, 230.0f, -8.0f}, {7.0f, 12.0f, 1.6f, 0.0f, 0.0f}, {5.5f, 5.0f, 2.8f, 20.0f, 25.0f}};
    chamber(&s);
    for (int p = 0; p < 5; p++) {
        float v[CAM_FIELDS];
        cam_make(v, &poses[p], 0);
        uint32_t n = render(&s, v, a, 0);
        render(&s, v, b, 1);
        int gaps = 0;
        for (int i = 0; i < 400 * 240; i++) gaps += a[i] != b[i];
        printf("test_grid: chamber pose %d: %u pixels painted of 96000, %d gaps\n", p, n, gaps);
        CHECK_EQ(n, 96000);
        CHECK_EQ(gaps, 0);
    }
}

static void test_walk(void) {
    static scene s;
    static uint8_t prev[400 * 240], cur[400 * 240];
    float diffs[80];
    chamber(&s);
    for (int f = 0; f < 80; f++) {
        float v[CAM_FIELDS];
        view_pose p = {3.5f + 0.05f * (float)f * 0.7071f, 3.5f + 0.05f * (float)f * 0.7071f, 1.5f, 45.0f, 0.0f};
        cam_make(v, &p, 0);
        render(&s, v, f ? cur : prev, 0);
        if (f) { int d = 0; for (int i = 0; i < 400 * 240; i++) d += prev[i] != cur[i]; diffs[f - 1] = (float)d / 96000.0f; memcpy(prev, cur, sizeof prev); }
    }
    float mx = 0.0f, mean = 0.0f;
    for (int i = 0; i < 79; i++) { mean += diffs[i] / 79.0f; if (diffs[i] > mx) mx = diffs[i]; }
    printf("test_grid: walk of 79 frames: mean change %.2f %%, worst %.2f %%\n", mean * 100.0f, mx * 100.0f);
    CHECK(mx < 0.12f && mx < 3.0f * mean + 0.02f);
}

static void put_sprite(float *r, int bits, float key, float x, float z, float h0, float w, float h) {
    float t[GRID_SPR_FIELDS] = {(float)bits, key, 1, 0, 0, 16, 16, x, z, h0, w, h, 1.0f, 0.0f};
    memcpy(r, t, sizeof t);
}
static void test_sprites(void) {
    static scene s;
    static uint8_t snap[400 * 240];
    float v[CAM_FIELDS], rec[GRID_SPR_FIELDS];
    tc_cam c;
    const view_pose pose = {5.5f, 4.0f, 1.5f, 0.0f, 0.0f};
    memset(&s, 0, sizeof s);
    room(&s, 3, 3, 8, 14, 0.0f, 3.0f);
    room(&s, 3, 8, 8, 8, 1.0f, 3.0f);
    mats_flat(&s, 1, 1, 1);
    tc_sheet_create(1, 16, 16, 8, 8);
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) tc_sheet_set(x, y, 7);
    cam_make(v, &pose, 0);
    cam_of(v, &c);
    render(&s, v, snap, 0);
    printf("test_grid: column buffer at x = 200: top %d, depth %.2f\n", tc_col_top(200), tc_col_depth(200));
    CHECK(tc_col_top(200) == 147 && fabsf(tc_col_depth(200) - 4.0f) < 1e-3f);
    for (int k = 0; k < 2; k++) {
        float z = k == 0 ? 6.5f : 10.5f;
        render(&s, v, snap, 0);
        put_sprite(rec, 0, 0, 5.5f, z, 0.0f, 1.0f, 1.8f);
        tc_gridspr(rec, 1, &c);
        int top = 400, bot = -1, ink = 0;
        for (int y = 0; y < 240; y++) for (int x = 150; x < 250; x++) if (tc_pget(x, y)) { ink++; if (y < top) top = y; if (y > bot) bot = y; }
        float edge = 120.0f + 220.0f * 0.5f / 4.0f;
        printf("test_grid: sprite %d: %d ink pixels, rows %d..%d (ledge edge row %.1f)\n", k, ink, top, bot, edge);
        if (k == 0) CHECK(ink > 1000 && bot > (int)edge + 20);
        else CHECK(ink > 300 && bot <= (int)edge);
    }
    render(&s, v, snap, 0);
    put_sprite(rec, 0, 0, 5.5f, 20.0f, 0.0f, 1.0f, 1.8f);
    tc_gridspr(rec, 1, &c);
    CHECK_EQ(count_ink(), 0);
}

void test_grid(void) {
    test_edges();
    test_chamber();
    test_walk();
    test_sprites();
}
