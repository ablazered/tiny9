#include <stdlib.h>
#include "cols_scene.h"
#include "blit.h"
#include "sheet.h"

enum { GW = 128, GH = 64 };
static uint8_t p_h[GW * GH], p_m[GW * GH];
static const float R = 60000.0f, LAT0 = 0.3f, LON0 = 0.5f, AZ = 0.4f, HS = 3.0f;

static int cell_of(float lat, float lon) {
    int j = (int)((lat + 1.57079633f) * (float)GH / 3.14159265f), i = (int)((lon + 3.14159265f) * (float)GW / 6.2831853f);
    return (j < 0 ? 0 : j >= GH ? GH - 1 : j) * GW + (i < 0 ? 0 : i >= GW ? GW - 1 : i);
}

static void body(void) {
    for (int j = 0; j < GH; j++) for (int i = 0; i < GW; i++) {
        p_m[j * GW + i] = (uint8_t)(1 + ((i / 2 + j / 2) & 1));
        p_h[j * GW + i] = (uint8_t)(100 + 30 * sinf((float)j * 0.4f) * cosf((float)i * 0.3f));
    }
}

/* what a game does once per frame: the local grid of cells of 50 m around the craft, from the global grids, on the sphere */
static void resample(void) {
    float sl = sinf(LAT0), cl = cosf(LAT0), so = sinf(LON0), co = cosf(LON0), sa = sinf(AZ), ca = cosf(AZ);
    float E0[3] = {-so, co, 0.0f}, N0[3] = {-sl * co, -sl * so, cl}, U[3] = {cl * co, cl * so, sl}, e[3], n[3];
    for (int k = 0; k < 3; k++) { e[k] = ca * E0[k] - sa * N0[k]; n[k] = ca * N0[k] + sa * E0[k]; }
    for (int z = 0; z < GN; z++) for (int x = 0; x < GN; x++) {
        float E = (float)(x - 128) * 50.0f, N = (float)(z - 128) * 50.0f, u = sqrtf(R * R - E * E - N * N), g[3];
        for (int k = 0; k < 3; k++) g[k] = (E * e[k] + N * n[k] + u * U[k]) / R;
        int c = cell_of(asinf(g[2]), atan2f(g[1], g[0]));
        g_h[z * GN + x] = HS * (float)p_h[c]; g_mat[z * GN + x] = p_m[c];
    }
}

static void planet_cam(float *v, float tilt_deg, float camh) {
    pose p = {128.0f, 128.0f, 50.0f, camh, 0.0f, tilt_deg, R};
    cam_set(v, &p);
    v[CAM_T0] = 20.0f; v[CAM_STEP] = 1.0f; v[CAM_REL] = 0.02f; v[CAM_YSTEP] = 1.0f;
    v[CAM_SUN_E] = 0.2f; v[CAM_SUN_N] = 0.3f; v[CAM_SUN_U] = 0.93f;
    v[CAM_LAT] = LAT0; v[CAM_LON] = LON0; v[CAM_AZ] = AZ; v[CAM_BLOCK] = 1.0f; v[CAM_HSCALE] = HS; v[CAM_GW] = GW; v[CAM_GH] = GH;
    v[CAM_FLAGS] = (float)COL_REFINE;
}

static int run_planet(const float *v) {
    tc_cam c;
    const char *why = "";
    tc_planet_in in = {{p_h, sizeof p_h}, {p_m, sizeof p_m}, PATS};
    if (cam_parse(v, &c)) return -1;
    int r = tc_planet(&in, &c, &why);
    if (r) printf("  planet: %s\n", why);
    return r;
}

static void snapshot(uint8_t *out) { for (int y = 0; y < 240; y++) for (int x = 0; x < 400; x++) out[y * 400 + x] = (uint8_t)tc_pget(x, y); }

static void test_switch(void) {
    static uint8_t a[400 * 240], b[400 * 240];
    float v[CAM_FIELDS];
    body(); resample();
    static const float TILT[2] = {58.0f, 52.0f}, ALT[2] = {3000.0f, 2000.0f};
    for (int k = 0; k < 2; k++) {
        planet_cam(v, TILT[k], ALT[k]);
        clear_screen();
        CHECK_EQ(run_terrain(v, NULL, 0), 0);
        snapshot(a);
        long ink_t = count_ink();
        clear_screen();
        CHECK_EQ(run_planet(v), 0);
        snapshot(b);
        int diff = 0;
        for (int i = 0; i < 400 * 240; i++) diff += a[i] != b[i];
        printf("test_planet: switch at %.0f m, tilt %.0f: terrain %ld ink pixels, planet %ld, %.2f %% of the 96000 pixels differ\n", ALT[k], TILT[k], ink_t, count_ink(), diff / 960.0);
        CHECK(diff <= 960);
    }
}

static void test_terminator(void) {
    float v[CAM_FIELDS];
    body();
    memset(p_m, 1, sizeof p_m);
    planet_cam(v, 58.0f, 3000.0f);
    v[CAM_SUN_E] = v[CAM_SUN_N] = 0.0f; v[CAM_SUN_U] = -1.0f; v[CAM_NIGHT] = 0.0f;
    clear_screen(); CHECK_EQ(run_planet(v), 0);
    CHECK(count_ink() > 96000 * 99 / 100);
    v[CAM_SUN_U] = 1.0f;
    clear_screen(); CHECK_EQ(run_planet(v), 0);
    CHECK(count_ink() < 96000 / 100);
    v[CAM_SUN_U] = -1.0f; v[CAM_NIGHT] = -1.0f;
    clear_screen(); CHECK_EQ(run_planet(v), 0);
    CHECK(count_ink() < 96000 / 100);
    printf("test_planet: night pattern on the dark side, day shade on the lit side\n");
}

static void test_shared_depth(void) {
    static uint8_t a[400 * 240], b[400 * 240];
    float v[CAM_FIELDS];
    body(); resample();
    planet_cam(v, 12.0f, 3000.0f);
    clear_screen();
    CHECK_EQ(run_terrain(v, NULL, 0), 0);
    snapshot(a);
    CHECK_EQ(run_planet(v), 0);
    snapshot(b);
    int below = 0, above = 0, tops = 0;
    for (int x = 0; x < 400; x++) {
        int top = tc_col_top(x);
        tops += top != TC_COL_NONE;
        for (int y = 0; y < 240; y++) {
            if (y >= top) below += a[y * 400 + x] != b[y * 400 + x]; else above += a[y * 400 + x] != b[y * 400 + x];
        }
    }
    CHECK(tops > 300);
    CHECK_EQ(below, 0);
    CHECK(above > 1000);
    tc_cls(0);
    CHECK_EQ(run_planet(v), 0);
    int full = (int)count_ink();
    clear_screen();
    CHECK_EQ(run_planet(v), 0);
    CHECK_EQ(count_ink(), full);
    printf("test_planet: planet leaves %d ground columns alone and draws %d pixels above them\n", tops, above);
}

static void test_blocks(void) {
    static uint8_t a[400 * 240], b[400 * 240];
    float v[CAM_FIELDS];
    body(); resample();
    planet_cam(v, 12.0f, 3000.0f);
    for (int blk = 1; blk <= 8; blk *= 2) {
        v[CAM_BLOCK] = (float)blk;
        tc_cls(0); clear_screen();
        CHECK_EQ(run_planet(v), 0);
        snapshot(a);
        int saved = tc.plain;
        tc.plain = 0;
        tc_cls(0); clear_screen();
        CHECK_EQ(run_planet(v), 0);
        snapshot(b);
        tc.plain = saved;
        int differ = 0;
        for (int i = 0; i < 400 * 240; i++) differ += a[i] != b[i];
        printf("test_planet: block %d: %d of %d pixels differ between the two writers\n", blk, differ, 400 * 240);
        CHECK_EQ(differ, 0);
        CHECK(count_ink() > 1000);
    }
}

static int ink_at(const uint8_t *s, int w, int h, int x, int y) { return x >= 0 && y >= 0 && x < w && y < h && ((s[y] >> (7 - x)) & 1); }

static void test_outline(void) {
    static const uint8_t cross[8] = {0x18, 0x18, 0xFF, 0x3C, 0x18, 0x24, 0x42, 0x00};
    static const char *const NAMES[4] = {"blit", "sspr", "rspr", "sprlist"};
    tc_sprite sp = {8, 8, cross, NULL};
    tc_sheet_palt_reset();
    tc_sheet_create(1, 8, 8, 8, 8);
    tc_sheet_select(1);
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) tc_sheet_set(x, y, ink_at(cross, 8, 8, x, y) ? 7 : 0);
    static float rec[TC_SPRLIST_FIELDS] = {1, 0, 0, 0, 8, 8, 100, 100, 8, 8, 0};
    for (int k = 0; k < 4; k++) {
        clear_screen();
        tc_rectfill(80, 80, 140, 140);
        CHECK_EQ(tc_sprite_outline(1), 0);
        if (k == 0) tc_blit(&sp, 100, 100, TC_OPAQUE * 0);
        if (k == 1) tc_sheet_sspr(0, 0, 8, 8, 100, 100, 8, 8, 0, 0);
        if (k == 2) { tc_image im = {cross, NULL, 1, 0, 0, 8, 8}; tc_rspr(&im, 104, 104, 0, 256, 256, TC_BLIT_SKIP_CLEAR | TC_BLIT_SKIP_PAPER, 1); }
        if (k == 3) tc_sheet_sprlist(rec, 1);
        CHECK_EQ(tc_sprite_outline(0), 1);
        int bad = 0;
        for (int y = -2; y < 10; y++) for (int x = -2; x < 10; x++) {
            int ink = ink_at(cross, 8, 8, x, y), ring = !ink && (ink_at(cross, 8, 8, x - 1, y) || ink_at(cross, 8, 8, x + 1, y) || ink_at(cross, 8, 8, x, y - 1) || ink_at(cross, 8, 8, x, y + 1));
            int expect = ring ? 0 : 1;
            if (tc_pget(100 + x, 100 + y) != expect) bad++;
        }
        printf("test_planet: sprite_outline through %s: %d pixels of 144 differ from ink + 4-neighbor ring\n", NAMES[k], bad);
        CHECK_EQ(bad, 0);
    }
    clear_screen();
    tc_rectfill(80, 80, 140, 140);
    tc_blit(&sp, 100, 100, 0);
    CHECK_EQ(tc_pget(99, 103), 1);
}

static void test_cost(void) {
    float v[CAM_FIELDS];
    tc_par_set_max(1);
    body();
    for (int b = 1; b <= 4; b *= 2) {
        planet_cam(v, 58.0f, 3000.0f);
        v[CAM_BLOCK] = (float)b; v[CAM_FLAGS] = 0.0f;
        clear_screen();
        tc_chip_acc.pixels = 0;
        CHECK_EQ(run_planet(v), 0);
        double ms = (double)tc_chip_acc.pixels * (double)tc_chip_coeff_ns(TC_CHIP_PIXEL) / 1.0e6;
        printf("test_planet: the full disc at %d px per ray: %u pixel units = %.1f ms on the chip model (measured: 309 ms at 1 px, 85 at 2, 27 at 4)\n", b, tc_chip_acc.pixels, ms);
        if (b == 4) CHECK(ms > 18.0 && ms < 40.0);
    }
    tc_par_set_max(TC_PAR_MAX);
}

void test_seam(void);

void test_planet(void) {
    test_blocks();
    test_switch();
    test_terminator();
    test_shared_depth();
    test_seam();
    test_cost();
    test_outline();
}
