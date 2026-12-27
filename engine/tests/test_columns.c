#include "run_host.h"
#include <stdlib.h>
#include "cols_scene.h"
#include "gfx_cost.h"

static void stripes(void) {
    for (int z = 0; z < GN; z++) for (int x = 0; x < GN; x++) { g_h[z * GN + x] = 0.0f; g_mat[z * GN + x] = (uint8_t)(1 + ((x / 6) & 1)); }
}

enum { SAMPLES = 400 };
typedef struct { float sx[SAMPLES], sy[SAMPLES]; int n; } curve;

static void project_line(const tc_cam *c, float gx, float z0, float z1, curve *k) {
    k->n = 0;
    for (int i = 0; i < SAMPLES; i++) {
        float z = z0 + (z1 - z0) * (float)i / (float)(SAMPLES - 1), sx, sy, d;
        if (!tc_cam_project(c, gx, z, 0.0f, &sx, &sy, &d) || sy > 239.0f || sy < 0.0f || sx < -50.0f || sx > 450.0f) continue;
        k->sx[k->n] = sx; k->sy[k->n] = sy; k->n++;
    }
}
typedef struct { int rows, found; float worst, vp_error, chord; } line_stats;

static int boundary(int vertical, int fixed, float p, int *b) {
    int best = 0, seen = 0;
    for (int d = -4; d <= 4; d++) {
        int c = (int)floorf(p) + d;
        if (vertical ? tc_pget(fixed, c - 1) != tc_pget(fixed, c) : tc_pget(c - 1, fixed) != tc_pget(c, fixed)) if (!seen || fabsf((float)c - p) < fabsf((float)best - p)) { best = c; seen = 1; }
    }
    *b = best;
    return seen;
}

static line_stats check_line(const float *v, float gx) {
    tc_cam c;
    curve k;
    line_stats s = {0, 0, 0, 0, 0};
    float fit_n = 0, fit_sx = 0, fit_sy = 0, fit_sxx = 0, fit_sxy = 0;
    cam_parse(v, &c);
    project_line(&c, gx, v[CAM_EZ] + 2.0f, v[CAM_EZ] + 200.0f, &k);
    if (k.n < 20) return s;
    for (int i = 0; i + 1 < k.n; i++) {
        float dx = k.sx[i + 1] - k.sx[i], dy = k.sy[i + 1] - k.sy[i], len = sqrtf(dx * dx + dy * dy);
        int steps = (int)len;
        for (int j = 0; j < steps; j++) {
            float px = k.sx[i] + dx * (float)j / (float)steps, py = k.sy[i] + dy * (float)j / (float)steps, e;
            int steep = fabsf(dy) >= fabsf(dx), b;
            if (px < 6.0f || px > 393.0f || py < 6.0f || py > 233.0f) continue;
            s.rows++;
            int line = steep ? (int)floorf(py) : (int)floorf(px);
            float at = steep ? px + dx / dy * ((float)line + 0.5f - py) : py + dy / dx * ((float)line + 0.5f - px);
            if (!boundary(!steep, line, at, &b)) continue;
            e = fabsf((float)b - at) * (steep ? fabsf(dy) : fabsf(dx)) / len;
            s.found++;
            if (e > s.worst) s.worst = e;
            if (steep) { float yy = (float)(int)floorf(py) + 0.5f; fit_n += 1; fit_sy += yy; fit_sx += (float)b; fit_sxx += yy * yy; fit_sxy += yy * (float)b; }
        }
    }
    {
        float x0 = k.sx[0], y0 = k.sy[0], x1 = k.sx[k.n - 1], y1 = k.sy[k.n - 1], len = sqrtf((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0));
        for (int i = 0; i < k.n; i++) { float d = fabsf((x1 - x0) * (y0 - k.sy[i]) - (x0 - k.sx[i]) * (y1 - y0)) / len; if (d > s.chord) s.chord = d; }
    }
    if (fit_n > 12) {
        float slope = (fit_n * fit_sxy - fit_sx * fit_sy) / (fit_n * fit_sxx - fit_sy * fit_sy), icpt = (fit_sx - slope * fit_sy) / fit_n;
        float flat[CAM_FIELDS], vx, vy, d;
        tc_cam f;
        memcpy(flat, v, sizeof flat); flat[CAM_R] = 0.0f; cam_parse(flat, &f);
        if (tc_cam_project(&f, gx, v[CAM_EZ] + 1.0e6f, v[CAM_H], &vx, &vy, &d)) s.vp_error = fabsf(icpt + slope * vy - vx);
    }
    return s;
}

static const pose POSES[5] = {{128.0f, 5.0f, 10.0f, 120.0f, 0.0f, 0.0f, 0.0f}, {128.0f, 5.0f, 10.0f, 150.0f, 8.0f, 6.0f, 0.0f}, {120.0f, 5.0f, 10.0f, 200.0f, -10.0f, 12.0f, 600000.0f},
                              {135.0f, 5.0f, 10.0f, 100.0f, 15.0f, 3.0f, 300000.0f}, {128.0f, 8.0f, 10.0f, 60.0f, -4.0f, 20.0f, 0.0f}};

static void test_straight_lines(void) {
    for (int p = 0; p < 5; p++) {
        float v[CAM_FIELDS];
        int checked = 0;
        float worst = 0, vp = 0, chord = 0;
        stripes();
        cam_set(v, &POSES[p]);
        clear_screen();
        CHECK_EQ(run_terrain(v, NULL, 0), 0);
        for (int k = 0; k < 40; k++) {
            float gx = 6.0f * (float)k - 0.5f;
            if (gx < 1.0f) continue;
            line_stats s = check_line(v, gx);
            if (s.rows < 25) continue;
            checked++;
            if (s.worst > worst) worst = s.worst;
            if (s.vp_error > vp) vp = s.vp_error;
            if (s.chord > chord) chord = s.chord;
            if (s.found * 10 < s.rows * 8 || s.worst > 1.0f || s.chord > 1.0f || s.vp_error > 2.0f)
                printf("  pose %d edge %.1f: rows %d found %d worst %.2f chord %.2f vp error %.2f\n", p, gx, s.rows, s.found, s.worst, s.chord, s.vp_error);
            CHECK(s.found * 10 >= s.rows * 8);
            CHECK(s.worst <= 1.0f);
            CHECK(s.chord <= 1.0f);
            CHECK(s.vp_error <= 2.0f);
        }
        CHECK(checked >= 3);
        printf("test_columns: pose %d: %d stripe edges, worst %.2f px from the projected line, vanishing point %.2f px, curve %.2f px from its chord\n", p, checked, worst, vp, chord);
    }
}

static void test_world_texture(void) {
    static uint8_t tex[64];
    static const uint16_t det_pats[4] = {0x0000, 0x0000, 0xFFFF, 0xFFFF};
    for (int i = 0; i < 64; i++) tex[i] = (i % 8) < 4 ? 0 : 255;
    memcpy((void *)g_pats + 0, det_pats, sizeof det_pats);
    memset(g_h, 0, sizeof g_h); memset(g_mat, 1, sizeof g_mat);
    int shot[2][240];
    for (int run = 0; run < 2; run++) {
        float v[CAM_FIELDS];
        pose p = POSES[1]; p.ex += 3.0f * (float)run;
        cam_set(v, &p);
        v[CAM_DTEX] = 20.0f; v[CAM_DAMP] = 2.5f;
        clear_screen();
        CHECK_EQ(run_terrain(v, tex, 8), 0);
        int checked = 0;
        for (int k = 3; k < 25; k++) {
            line_stats s = check_line(v, 8.0f * (float)k - 0.5f + 0.5f);
            if (s.rows < 25) continue;
            checked++;
            if (s.found * 10 < s.rows * 7 || s.worst > 1.0f) printf("  texture boundary %d run %d: rows %d found %d worst %.2f\n", k, run, s.rows, s.found, s.worst);
            CHECK(s.found * 10 >= s.rows * 7);
            CHECK(s.worst <= 1.0f);
        }
        CHECK(checked >= 2);
        for (int y = 0; y < 240; y++) { int c = 0; for (int x = 0; x < 400; x++) c += x * tc_pget(x, y); shot[run][y] = c; }
    }
    int moved = 0;
    for (int y = 130; y < 240; y++) moved += shot[0][y] != shot[1][y];
    CHECK(moved > 80);
    printf("test_columns: world-anchored detail texture: boundaries follow the projection of the moved camera (%d of 110 rows changed)\n", moved);
    memcpy((void *)g_pats + 0, (const uint16_t[4]){0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF}, 8);
}

static void far_band(uint8_t *out) {
    for (int x = 0; x < 400; x++) { int top = tc_col_top(x); for (int d = 0; d < 30; d++) out[x * 30 + d] = (uint8_t)tc_pget(x, top + 1 + d); }
}

static void test_flight(void) {
    float v[CAM_FIELDS];
    static uint8_t band[2][400 * 30];
    int prev_top[20], worst_top = 0, worst_change = 0;
    for (int z = 0; z < GN; z++) for (int x = 0; x < GN; x++) {
        g_h[z * GN + x] = 60.0f * sinf((float)x * 0.05f) * cosf((float)z * 0.04f) + 25.0f * sinf((float)z * 0.2f);
        g_mat[z * GN + x] = (uint8_t)(1 + (((x / 5) + (z / 7)) & 1));
    }
    for (int f = 0; f < 60; f++) {
        pose p = {60.0f, 20.0f + 0.375f * (float)f, 8.0f, 200.0f + 0.2f * (float)f, 3.0f, 8.0f, 0.0f};
        cam_set(v, &p);
        clear_screen();
        CHECK_EQ(run_terrain(v, NULL, 0), 0);
        for (int i = 0; i < 20; i++) {
            int top = tc_col_top(10 + 20 * i);
            CHECK(top != TC_COL_NONE);
            if (f && abs(top - prev_top[i]) > worst_top) worst_top = abs(top - prev_top[i]);
            prev_top[i] = top;
        }
        if (f % 6 == 0) {
            int c = 0;
            far_band(band[0]);
            p.ez += 0.01f; cam_set(v, &p);
            clear_screen();
            CHECK_EQ(run_terrain(v, NULL, 0), 0);
            far_band(band[1]);
            for (int i = 0; i < 400 * 30; i++) c += band[0][i] != band[1][i];
            if (c * 1000 / (400 * 30) > worst_change) worst_change = c * 1000 / (400 * 30);
        }
    }
    printf("test_columns: 60-frame flight: ground top moves at most %d px a frame, a step of 8 cm changes at most %d.%d %% of the far band\n", worst_top, worst_change / 10, worst_change % 10);
    CHECK(worst_top <= 4);
    CHECK(worst_change <= 30);
}

static void test_depth_buffer(void) {
    float v[CAM_FIELDS];
    stripes();
    cam_set(v, &POSES[0]);
    clear_screen();
    CHECK_EQ(tc_col_top(200), TC_COL_NONE);
    CHECK(tc_col_depth(200) < 0.0f);
    CHECK_EQ(run_terrain(v, NULL, 0), 0);
    int top = tc_col_top(200);
    CHECK(top >= 100 && top < 240);
    float d = tc_col_depth(200);
    CHECK(d > 500.0f && d < 3000.0f);
    CHECK(tc_pget(200, top) == tc_pget(200, top + 1) && tc_pget(200, top - 1) == 0);
    tc_cls(0);
    CHECK_EQ(tc_col_top(200), TC_COL_NONE);
}

static void test_cost(void) {
    float v[CAM_FIELDS];
    tc_par_set_max(1);
    for (int z = 0; z < GN; z++) for (int x = 0; x < GN; x++) { g_h[z * GN + x] = 30.0f * sinf((float)x * 0.07f) * cosf((float)z * 0.06f); g_mat[z * GN + x] = (uint8_t)(1 + ((x + z) % 3)); }
    pose p = {128.0f, 4.0f, 10.0f, 150.0f, 0.0f, 8.0f, 600000.0f};
    static const int STEPS[3] = {64, 100, 128};
    for (int i = 0; i < 3; i++) {
        cam_set(v, &p);
        v[CAM_T0] = 10.0f; v[CAM_STEP] = 2000.0f / (float)STEPS[i]; v[CAM_REL] = 0.0f; v[CAM_YSTEP] = 0.0f; v[CAM_TMAX] = 2000.0f;
        clear_screen();
        tc_chip_acc.pixels = 0;
        CHECK_EQ(run_terrain(v, NULL, 0), 0);
        double ms = (double)tc_chip_acc.pixels * (double)tc_chip_coeff_ns(TC_CHIP_PIXEL) / 1.0e6;
        printf("test_columns: 400 columns x %d samples: %u pixel units = %.2f ms on the chip model (measured on an ESP32-S3, one core: 84 ms for 64 samples, 166 for 128)\n", STEPS[i], tc_chip_acc.pixels, ms);
        if (STEPS[i] == 64) CHECK(ms > 65.0 && ms < 105.0);
    }
    cam_set(v, &p);
    clear_screen();
    tc_chip_acc.pixels = 0;
    CHECK_EQ(run_terrain(v, NULL, 0), 0);
    printf("test_columns: 400 columns, a sample a row (ystep 1): %u pixel units = %.2f ms on the chip model\n", tc_chip_acc.pixels, (double)tc_chip_acc.pixels * (double)tc_chip_coeff_ns(TC_CHIP_PIXEL) / 1.0e6);
    tc_par_set_max(TC_PAR_MAX);
}

static void test_options(void) {
    float v[CAM_FIELDS];
    for (int z = 0; z < GN; z++) for (int x = 0; x < GN; x++) { g_h[z * GN + x] = 40.0f * sinf((float)x * 0.09f) * cosf((float)z * 0.05f); g_mat[z * GN + x] = 1; }
    cam_set(v, &POSES[1]);
    clear_screen(); CHECK_EQ(run_terrain(v, NULL, 0), 0);
    CHECK_EQ(count_ink(), 0);
    v[CAM_FLAGS] = (float)COL_RIDGE;
    clear_screen(); CHECK_EQ(run_terrain(v, NULL, 0), 0);
    long ridges = count_ink();
    CHECK(ridges > 300 && ridges < 8000);
    for (int z = 0; z < GN; z++) for (int x = 0; x < GN; x++) g_mat[z * GN + x] = 2;
    cam_set(v, &POSES[0]);
    clear_screen(); CHECK_EQ(run_terrain(v, NULL, 0), 0);
    int top = tc_col_top(200), far0 = 0, near0 = 0;
    for (int x = 100; x < 300; x++) { for (int y = top; y < top + 8; y++) far0 += tc_pget(x, y); for (int y = 232; y < 240; y++) near0 += tc_pget(x, y); }
    v[CAM_FLAGS] = (float)COL_HAZE; v[CAM_HAZE0] = 300.0f; v[CAM_HAZEN] = 400.0f;
    clear_screen(); CHECK_EQ(run_terrain(v, NULL, 0), 0);
    int far1 = 0, near1 = 0;
    for (int x = 100; x < 300; x++) { for (int y = top; y < top + 8; y++) far1 += tc_pget(x, y); for (int y = 232; y < 240; y++) near1 += tc_pget(x, y); }
    printf("test_columns: haze: far ground %d of %d ink pixels left, near ground %d of %d; ridge lines: %ld pixels\n", far1, far0, near1, near0, ridges);
    CHECK(far0 > 1500 && far1 * 4 < far0);
    CHECK_EQ(near1, near0);
    v[CAM_FLAGS] = 0.0f; v[CAM_CW] = 8.0f;
    clear_screen(); CHECK_EQ(run_terrain(v, NULL, 0), 0);
    int differ = 0;
    for (int b = 0; b < 400; b += 8) for (int i = 1; i < 8; i++) { CHECK_EQ(tc_col_top(b + i), tc_col_top(b)); for (int y = 150; y < 240; y++) differ += tc_pget(b, y) != tc_pget(b + i, y); }
    CHECK_EQ(differ, 0);
}

void test_columns(void) {
    test_straight_lines();
    test_world_texture();
    test_flight();
    test_depth_buffer();
    test_options();
    test_cost();
}
