/* Tests that terrain() and planet() shade flat ground the same on both sides of the seam where the terrain grid ends. */
#include "cols_scene.h"

enum { GW = 128, GH = 64, CELL = 50, WIN = 8 };
static const float R = 60000.0f;
static uint8_t p_h[GW * GH], p_m[GW * GH];

static void ground(void) {
    for (int i = 0; i < GN * GN; i++) { g_h[i] = 300.0f; g_mat[i] = 3; }
    for (int i = 0; i < GW * GH; i++) { p_h[i] = 100; p_m[i] = 3; }
    static const uint16_t four[4] = {0xFFFF, 0xEEEE, 0xAAAA, 0x8888};
    memcpy(&g_pats[8], four, sizeof four);
}

static void camera(float *v, float sun_up, float flags, float haze0, float hazen, float damp) {
    pose p = {128.0f, 128.0f, (float)CELL, 3000.0f, 0.0f, 40.0f, R};
    cam_set(v, &p);
    v[CAM_T0] = 20.0f; v[CAM_STEP] = 1.0f; v[CAM_REL] = 0.02f; v[CAM_YSTEP] = 1.0f;
    v[CAM_SUN_N] = sqrtf(1.0f - sun_up * sun_up); v[CAM_SUN_U] = sun_up;
    v[CAM_LAT] = 0.3f; v[CAM_LON] = 0.5f; v[CAM_BLOCK] = 1.0f; v[CAM_HSCALE] = 3.0f; v[CAM_GW] = GW; v[CAM_GH] = GH;
    v[CAM_FLAGS] = flags; v[CAM_HAZE0] = haze0; v[CAM_HAZEN] = hazen;
    if (damp > 0.0f) { v[CAM_DTEX] = 12.5f; v[CAM_DAMP] = damp; }
}

static int run_planet(const float *v) {
    tc_cam c;
    const char *why = "";
    tc_planet_in in = {{p_h, sizeof p_h}, {p_m, sizeof p_m}, PATS};
    if (cam_parse(v, &c)) return -1;
    return tc_planet(&in, &c, &why);
}

static float ink(int y) {
    int n = 0;
    for (int j = y; j < y + WIN; j++) for (int x = 100; x < 300; x++) n += tc_pget(x, j);
    return (float)n / (float)(WIN * 200);
}

static float worst(const float *a, const float *b, int first, int last) {
    float w = 0.0f;
    for (int y = first; y < last && y + WIN <= 240; y += WIN) { float d = a[y] - b[y]; w = d > w ? d : -d > w ? -d : w; }
    return w;
}

static void rows_of(float *out) { for (int y = 0; y + WIN <= 240; y++) out[y] = ink(y); }

void test_seam(void) {
    static const float SUN[3] = {0.3f, 0.5f, 0.6f};
    static const float HAZE[3][3] = {{0, 0, 0}, {2, 4000, 4000}, {2, 5000, 1000}};
    static uint8_t det[64 * 64];
    static float a[240], b[240], c[240];
    uint16_t saved[4];
    uint32_t q = 1;
    for (int i = 0; i < 64 * 64; i++) { q = q * 1664525u + 1013904223u; det[i] = (uint8_t)(q >> 24); }
    memcpy(saved, &g_pats[8], sizeof saved);
    ground();
    for (int d = 0; d < 2; d++) for (int s = 0; s < 3; s++) for (int h = 0; h < 3; h++) {
        float v[CAM_FIELDS];
        camera(v, SUN[s], 8.0f + HAZE[h][0], HAZE[h][1], HAZE[h][2], d ? 0.6f : 0.0f);
        clear_screen(); CHECK_EQ(run_terrain(v, d ? det : NULL, d ? 64 : 0), 0);
        int top = tc_col_top(200);
        rows_of(a);
        clear_screen(); CHECK_EQ(run_planet(v), 0);
        rows_of(b);
        clear_screen(); CHECK_EQ(run_terrain(v, d ? det : NULL, d ? 64 : 0), 0); CHECK_EQ(run_planet(v), 0);
        rows_of(c);
        int last = d ? top + 2 + WIN : 240;
        float wt = worst(a, b, top + 2, last), wc = worst(c, b, top - 16, last);
        printf("test_seam: detail %d sun %.1f haze %.0f+%.0f: terrain ends at row %d; ink of 8 rows differs from planet by at most %.3f (terrain alone), %.3f (both in one frame)\n", d, SUN[s], HAZE[h][1], HAZE[h][2], top, wt, wc);
        CHECK(top > 40 && top < 120);
        CHECK(wt <= 0.03f);
        CHECK(wc <= 0.03f);
    }
    memcpy(&g_pats[8], saved, sizeof saved);
}
