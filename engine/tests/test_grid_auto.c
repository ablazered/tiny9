#include "grid_scene.h"
#include "grid_int.h"

enum { PERIOD = 33333 };

static int simulate(float other, float g1, int n, int cls_per_frame, int own, int *widths, int *over) {
    gv_auto a = {0};
    float last_total = 0.0f;
    *over = 0;
    for (int f = 1; f <= n; f++) {
        for (int k = 0; k < cls_per_frame; k++) tc_cls(0);
        int w = gv_auto_step(&a, (uint32_t)f, last_total, (float)PERIOD);
        CHECK_EQ(gv_auto_step(&a, (uint32_t)f, 1.0e9f, (float)PERIOD), w);
        float call = g1 / (float)w;
        gv_auto_add(&a, call * (float)PERIOD);
        last_total = (own ? call : other + call) * (float)PERIOD;
        *over += other + call > 1.0f;
        widths[f - 1] = w;
    }
    return 0;
}

static int changes(const int *w, int n) { int c = 0; for (int i = 1; i < n; i++) c += w[i] != w[i - 1]; return c; }

void test_grid_auto(void) {
    static int widths[3][400], own[400];
    static scene s;
    static uint8_t a[96000], b[96000];
    int over[3], over_own;
    for (int cls = 0; cls <= 2; cls++) simulate(0.55f, 1.0f, 300, cls, 0, widths[cls], &over[cls]);
    simulate(0.55f, 1.0f, 300, 1, 1, own, &over_own);
    printf("test_grid_auto: game 55 %% of the frame, call 100 %% at cw 1: settles at cw %d / %d / %d with 0 / 1 / 2 cls a frame (%d / %d / %d frames over, %d changes); a rule told only the call's cost: cw %d\n",
           widths[0][299], widths[1][299], widths[2][299], over[0], over[1], over[2], changes(widths[1], 300), own[299]);
    for (int cls = 0; cls <= 2; cls++) { CHECK_EQ(widths[cls][299], 8); CHECK_EQ(over[cls], 0); CHECK(changes(widths[cls], 300) <= 2); }
    CHECK(own[299] < 8);
    for (int cls = 0; cls <= 2; cls++) { simulate(0.1f, 1.8f, 300, cls, 0, widths[cls], &over[cls]); CHECK_EQ(widths[cls][299], 4); CHECK_EQ(over[cls], 0); }
    for (int cls = 0; cls <= 2; cls++) { simulate(0.0f, 0.4f, 300, cls, 0, widths[cls], &over[cls]); CHECK_EQ(widths[cls][299], 1); }
    {
        gv_auto a = {0};
        int widened_at = -1, flips = 0, w_prev = 4, w = 4;
        float total = 0.0f;
        for (int f = 1; f <= 400; f++) {
            w = gv_auto_step(&a, (uint32_t)f, total, (float)PERIOD);
            float other = f >= 100 && f < 250 ? 0.7f : 0.1f, call = 1.0f / (float)w;
            gv_auto_add(&a, call * (float)PERIOD);
            total = (other + call) * (float)PERIOD;
            if (f >= 100 && widened_at < 0 && w > w_prev) widened_at = f;
            flips += w != w_prev; w_prev = w; widths[0][f - 1] = w;
        }
        printf("test_grid_auto: load jump at frame 100: widened at frame %d, back to cw %d, %d width changes in 400 frames\n", widened_at, widths[0][399], flips);
        CHECK(widened_at >= 101 && widened_at <= 102);
        CHECK_EQ(widths[0][399], 4);
        CHECK(flips <= 6);
    }
    {
        gv_auto a = {0};
        for (int f = 1; f <= 40; f++) { int w = gv_auto_step(&a, (uint32_t)f, 0.2f * PERIOD, (float)PERIOD); gv_auto_add(&a, 0.05f * PERIOD); (void)w; }
        CHECK_EQ(gv_auto_step(&a, 41, 0.2f * PERIOD, (float)PERIOD), 1);
        CHECK_EQ(gv_auto_step(&a, 43, 0.2f * PERIOD, (float)PERIOD), 4);
    }
    CHECK_EQ(gv_pick_width(0.0f, 0.0f, 2), 2);
    float v[CAM_FIELDS];
    view_pose pose = {8.0f, 3.0f, 1.5f, 5.0f, 0.0f};
    chamber(&s);
    cam_make(v, &pose, 1); v[CAM_CW] = 0.0f;
    render(&s, v, a, 0);
    v[CAM_CW] = 4.0f;
    render(&s, v, b, 0);
    int diff = 0;
    for (int i = 0; i < 96000; i++) diff += a[i] != b[i];
    printf("test_grid_auto: cw 0 on a first frame against cw 4: %d px differ\n", diff);
    CHECK_EQ(diff, 0);
}
