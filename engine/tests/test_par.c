#include <pthread.h>
#include <stdint.h>
#include "cols_scene.h"
#include "grid_scene.h"
#include "gfx_cost.h"
#include "pic.h"

static int threads;
typedef struct { tc_par_fn fn; void *ctx; int part; } thread_job;
static void *thread_main(void *a) { thread_job *j = a; j->fn(j->ctx, j->part); return NULL; }
void tc_host_parallel(tc_par_fn fn, void *ctx, int parts) {
    pthread_t t[TC_PAR_MAX];
    thread_job j[TC_PAR_MAX];
    for (int i = 1; i < parts; i++) { j[i] = (thread_job){fn, ctx, i}; if (!threads || pthread_create(&t[i], NULL, thread_main, &j[i])) fn(ctx, i), j[i].fn = NULL; }
    fn(ctx, 0);
    for (int i = 1; i < parts; i++) if (j[i].fn) pthread_join(t[i], NULL);
}

typedef struct { uint64_t frame, depth; uint32_t units, painted; } shot;
static uint64_t fnv(uint64_t h, uint32_t v) { return (h ^ v) * 1099511628211ull; }
static shot take(uint32_t units) {
    shot s = {1469598103934665603ull, 1469598103934665603ull, units, 0};
    for (int y = 0; y < 240; y++) for (int x = 0; x < 400; x++) s.frame = fnv(s.frame, (uint32_t)tc_pget(x, y));
    for (int x = 0; x < 400; x++) { s.depth = fnv(s.depth, (uint32_t)tc_col_top(x)); float d = tc_col_depth(x); uint32_t u; memcpy(&u, &d, 4); s.depth = fnv(s.depth, u); }
    return s;
}

typedef void (*scene_fn)(shot *out);
static int check_modes(const char *name, scene_fn draw) {
    shot one, two, thr;
    tc_par_set_max(1); draw(&one);
    tc_par_set_max(2); threads = 0; draw(&two);
    threads = 1; for (int i = 0; i < 3; i++) { draw(&thr); CHECK(thr.frame == two.frame && thr.depth == two.depth && thr.units == two.units && thr.painted == two.painted); }
    threads = 0;
    CHECK(count_ink() > 100);
    int same = one.frame == two.frame && one.depth == two.depth && one.painted == two.painted;
    CHECK(same);
    CHECK(two.units <= one.units + (uint32_t)TC_COST_PAR_JOIN);
    printf("test_par: %-34s frame %016llx, units one part %u, two parts %u (%.2fx)%s\n", name, (unsigned long long)one.frame, one.units, two.units, (double)one.units / (double)(two.units ? two.units : 1), same ? "" : "  DIFFERENT");
    return same;
}

static float t_cw, t_x0 = 0, t_w = 400, t_tilt = 8.0f, t_flags;
static void terrain_frame(shot *out) {
    float v[CAM_FIELDS];
    for (int z = 0; z < GN; z++) for (int x = 0; x < GN; x++) { g_h[z * GN + x] = 40.0f * sinf((float)x * 0.09f) * cosf((float)z * 0.05f); g_mat[z * GN + x] = (uint8_t)(1 + ((x + z) % 3)); }
    pose p = {128.0f, 4.0f, 10.0f, 150.0f, 0.0f, t_tilt, 0.0f};
    cam_set(v, &p);
    v[CAM_CW] = t_cw; v[CAM_FLAGS] = t_flags; v[CAM_T0] = 10.0f; v[CAM_STEP] = 4.0f; v[CAM_REL] = 0.0f; v[CAM_YSTEP] = 0.0f; v[CAM_TMAX] = 1500.0f;
    clear_screen(); tc_clip((int)t_x0, 0, (int)t_w, 240);
    tc_chip_acc.pixels = 0;
    CHECK_EQ(run_terrain(v, NULL, 0), 0);
    *out = take(tc_chip_acc.pixels);
    tc_clip_reset();
}

enum { PW = 128, PH = 64 };
static uint8_t q_h[PW * PH], q_m[PW * PH];
static float p_block;
static void planet_frame(shot *out) {
    float v[CAM_FIELDS];
    for (int j = 0; j < PH; j++) for (int i = 0; i < PW; i++) { q_m[j * PW + i] = (uint8_t)(1 + ((i / 2 + j / 2) % 3)); q_h[j * PW + i] = (uint8_t)(100 + 30 * sinf((float)j * 0.4f) * cosf((float)i * 0.3f)); }
    pose p = {128.0f, 128.0f, 50.0f, 3000.0f, 0.0f, 58.0f, 60000.0f};
    cam_set(v, &p);
    v[CAM_T0] = 20.0f; v[CAM_STEP] = 1.0f; v[CAM_REL] = 0.02f; v[CAM_YSTEP] = 1.0f; v[CAM_SUN_E] = 0.2f; v[CAM_SUN_N] = 0.3f; v[CAM_SUN_U] = 0.93f;
    v[CAM_LAT] = 0.3f; v[CAM_LON] = 0.5f; v[CAM_AZ] = 0.4f; v[CAM_BLOCK] = p_block; v[CAM_HSCALE] = 3.0f; v[CAM_GW] = PW; v[CAM_GH] = PH; v[CAM_FLAGS] = (float)COL_REFINE;
    for (int z = 0; z < GN; z++) for (int x = 0; x < GN; x++) { g_h[z * GN + x] = 30.0f * sinf((float)x * 0.07f) * cosf((float)z * 0.06f); g_mat[z * GN + x] = 2; }
    clear_screen();
    tc_cam c;
    const char *why = "";
    tc_planet_in in = {{q_h, sizeof q_h}, {q_m, sizeof q_m}, PATS};
    tc_chip_acc.pixels = 0;
    float vt[CAM_FIELDS];
    memcpy(vt, v, sizeof v); vt[CAM_R] = 0.0f; vt[CAM_CW] = 4.0f; vt[CAM_TMAX] = 700.0f; vt[CAM_STEP] = 4.0f; vt[CAM_REL] = 0.0f; vt[CAM_YSTEP] = 0.0f; vt[CAM_H] = 40.0f; vt[CAM_TILT_S] = sinf(0.45f); vt[CAM_TILT_C] = cosf(0.45f);
    CHECK_EQ(run_terrain(vt, NULL, 0), 0);
    CHECK_EQ(cam_parse(v, &c), 0);
    CHECK_EQ(tc_planet(&in, &c, &why), 0);
    *out = take(tc_chip_acc.pixels);
}

static scene gs;
static float g_cw, g_flags, g_recurse;
static int g_world;
static void grid_frame(shot *out) {
    float v[CAM_FIELDS];
    view_pose pose = {8.5f, 3.5f, 1.5f, 15.0f, 4.0f};
    chamber(&gs);
    if (g_world == 1) { room(&gs, 14, 14, 21, 21, 0.0f, 3.0f); for (int i = 0; i < 3; i++) portal(&gs, 4 + i, 10, GRID_S, 13, 18 - i, GRID_E, 0); }
    if (g_world == 2) { room(&gs, 14, 14, 21, 21, 0.0f, 3.0f); portal(&gs, 5, 10, GRID_S, 17, 17, GRID_FLOOR, 0); portal_cell(&gs, 1.0f); pose = (view_pose){5.5f, 5.0f, 1.5f, 0.0f, 0.0f}; }
    cam_make(v, &pose, (int)g_recurse);
    v[CAM_CW] = g_cw; v[CAM_FLAGS] = g_flags;
    tc_grid g = grid_of(&gs);
    tc_cam c;
    const char *why = "";
    clear_screen();
    tc_chip_acc.pixels = 0;
    extern uint32_t tc_gv_painted;
    tc_gv_painted = 0;
    CHECK_EQ(cam_of(v, &c), 0);
    CHECK_EQ(tc_gridview(&g, &c, &why), 0);
    *out = take(tc_chip_acc.pixels);
    out->painted = tc_gv_painted;
}

enum { BW = 256, BH = 225 };
static uint8_t b_pix[BW * BH / 2], b_pal[16 * 4];
static int b_mode, b_flags, b_x, b_y, b_clip;
static void pal_frame(shot *out) {
    for (int i = 0; i < (int)sizeof b_pix; i++) b_pix[i] = (uint8_t)((i * 7 + (i / 128) * 13) ^ (i >> 5));
    for (int i = 0; i < 16; i++) { b_pal[4 * i] = (uint8_t)(i * 17); b_pal[4 * i + 1] = (uint8_t)(i * 16); b_pal[4 * i + 2] = (uint8_t)(i * 29); }
    clear_screen();
    if (b_clip) tc_clip(13, 7, 301, 200);
    tc_chip_acc.pixels = 0;
    CHECK_EQ(tc_blit_pal(b_pix, sizeof b_pix, BW, BH, BW / 2, b_x, b_y, b_pal, sizeof b_pal, TC_PAL_BPP4 | b_flags | TC_PAL_PREFER(b_mode)), 0);
    CHECK_EQ(tc_pic_mode(), b_mode);
    *out = take(tc_chip_acc.pixels);
    tc_clip_reset();
}

void test_par(void) {
    char name[64];
    for (int i = 0; i < 5; i++) {
        static const float CW[5] = {1, 2, 4, 8, 3};
        t_cw = CW[i]; t_x0 = 0; t_w = 400; t_flags = (float)(COL_HAZE | COL_RIDGE);
        snprintf(name, sizeof name, "terrain cw %d", (int)t_cw);
        check_modes(name, terrain_frame);
    }
    t_cw = 2; t_x0 = 12; t_w = 301; t_flags = 0; check_modes("terrain cw 2, clip x 12..313", terrain_frame);
    t_cw = 2; t_x0 = 13; t_w = 300; t_flags = 0; check_modes("terrain cw 2, clip x 13 (one part)", terrain_frame);
    t_cw = 0; t_x0 = 0; t_w = 400; t_flags = 0; check_modes("terrain cw chosen by the call", terrain_frame);
    for (int i = 0; i < 4; i++) { static const float B[4] = {1, 2, 4, 8}; p_block = B[i]; snprintf(name, sizeof name, "planet block %d over ground", (int)p_block); check_modes(name, planet_frame); }
    for (int w = 0; w < 3; w++) {
        static const char *const WN[3] = {"chamber", "chamber, 3 portals", "chamber, wall-floor pair"};
        for (int e = 0; e < 2; e++) for (int i = 0; i < 4; i++) {
            static const float CW[4] = {1, 2, 4, 8};
            g_world = w; g_cw = CW[i]; g_flags = e ? (float)COL_EDGES : 0.0f; g_recurse = 3;
            if (w == 2 && i > 1) continue;
            snprintf(name, sizeof name, "%s, cw %d%s", WN[w], (int)g_cw, e ? ", edges" : "");
            check_modes(name, grid_frame);
        }
    }
    static const char *const MN[TC_PIC_MODES] = {"threshold", "tones", "bayer", "contrast", "atkinson"};
    for (int m = 0; m < TC_PIC_MODES; m++) for (int v = 0; v < 2; v++) {
        b_mode = m; b_flags = v ? TC_PAL_BACKDROP : 0; b_x = v ? -9 : 72; b_y = v ? 3 : 7; b_clip = v;
        snprintf(name, sizeof name, "blit_pal %s%s", MN[m], v ? ", backdrop, clip" : "");
        check_modes(name, pal_frame);
    }
    tc_par_set_max(TC_PAR_MAX);
}
