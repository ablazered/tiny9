#include "boards.h"
#include "run_host.h"
#include "cols_scene.h"
#include "gfx_cost.h"

static void snap(uint8_t *out) { for (int y = 0; y < 240; y++) for (int x = 0; x < 400; x++) out[y * 400 + x] = (uint8_t)tc_pget(x, y); }
void test_columns_auto(void) {
    static uint8_t a[96000], b[96000];
    float v[CAM_FIELDS];
    for (int z = 0; z < GN; z++) for (int x = 0; x < GN; x++) { g_h[z * GN + x] = 30.0f * sinf((float)x * 0.07f) * cosf((float)z * 0.06f); g_mat[z * GN + x] = (uint8_t)(1 + ((x + z) % 3)); }
    pose p = {128.0f, 4.0f, 10.0f, 150.0f, 0.0f, 8.0f, 600000.0f};
    cam_set(v, &p);
    v[CAM_T0] = 10.0f; v[CAM_STEP] = 2000.0f / 64.0f; v[CAM_REL] = 0.0f; v[CAM_YSTEP] = 0.0f; v[CAM_TMAX] = 2000.0f;
    v[CAM_CW] = 0.0f;
    clear_screen(); CHECK_EQ(run_terrain(v, NULL, 0), 0); snap(a);
    int match = 0;
    for (int cw = 1; cw <= 8; cw++) {
        v[CAM_CW] = (float)cw;
        clear_screen(); CHECK_EQ(run_terrain(v, NULL, 0), 0); snap(b);
        if (!memcmp(a, b, sizeof a)) match = cw;
    }
    printf("test_columns: auto width for 400 columns x 64 samples (budget %d us, %d parts): the picture of width %d\n", (int)TC_TERRAIN_BUDGET_US, tc_par_parts(), match);
    CHECK_EQ(match, 2);
    tc_auto st = {0, 0};
    const float B = (float)TC_TERRAIN_BUDGET_US * 1000.0f / (float)tc_chip_coeff_ns(TC_CHIP_PIXEL);
    static const float W[] = {0.9f, 0.95f, 1.05f, 1.05f, 0.95f, 0.8f, 0.76f, 0.7f, 0.9f, 1.4f};
    static const int WANT[] = {1, 1, 2, 2, 2, 2, 2, 1, 1, 2};
    for (unsigned i = 0; i < sizeof W / sizeof W[0]; i++) {
        tc_cls(0);
        int n = tc_col_auto(&st, W[i] * B, 0.0f, TC_TERRAIN_BUDGET_US, 1, 1);
        CHECK_EQ(n, WANT[i]);
    }
    tc_cls(0); tc_cls(0);                                                  /* A frame without a call resets the hysteresis, so the narrow width is taken at once. */
    CHECK_EQ(tc_col_auto(&st, 0.9f * B, 0.0f, TC_TERRAIN_BUDGET_US, 1, 1), 1);
    tc_cls(0);
    CHECK_EQ(tc_col_auto(&st, 3.9f * B, 0.0f, TC_TERRAIN_BUDGET_US, 2, 1), 2);
    tc_cls(0);
    CHECK_EQ(tc_col_auto(&st, 8.5f * B, 0.0f, TC_TERRAIN_BUDGET_US, 2, 1), 4);
    tc_cls(0); tc_cls(0);
    CHECK_EQ(tc_col_auto(&st, 2.4f * B, 0.0f, TC_TERRAIN_BUDGET_US, 1, 1), 3);
    tc_cls(0); tc_cls(0);
    CHECK_EQ(tc_col_auto(&st, 2.4f * B, 0.0f, TC_TERRAIN_BUDGET_US, 1, 2), 2);
    tc_cls(0); tc_cls(0);
    CHECK_EQ(tc_col_auto(&st, 4.0f * B, 0.0f, TC_TERRAIN_BUDGET_US, 1, 2), 4);
    tc_cls(0); tc_cls(0);
    CHECK_EQ(tb_select(tb_find("test-small")), 0);
    CHECK_EQ(tc_par_parts(), 1);
    CHECK_EQ(tc_chip_coeff_ns(TC_CHIP_PIXEL), 2 * 4u);
    tc_auto c3 = {0, 0};
    CHECK_EQ(tc_col_auto(&c3, 0.4f * B, 0.0f, TC_TERRAIN_BUDGET_US, 1, tc_par_parts()), 1);
    tc_cls(0); tc_cls(0);
    CHECK_EQ(tc_col_auto(&c3, 1.9f * B, 0.0f, TC_TERRAIN_BUDGET_US, 1, tc_par_parts()), 4);
    tc_cls(0); tc_cls(0);
    const float BP = (float)TC_PLANET_BUDGET_US * 1000.0f / (float)tc_chip_coeff_ns(TC_CHIP_PIXEL);
    CHECK_EQ(tc_col_auto(&c3, 5.9f * BP, 0.0f, TC_PLANET_BUDGET_US, 2, tc_par_parts()), 4);
    CHECK_EQ(tb_select(0), 0);
}
