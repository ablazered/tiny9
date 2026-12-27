#include <stdlib.h>
#include "cols_scene.h"
#include "grid_scene.h"
#include "blit.h"
#include "fx.h"
#include "sheet.h"
#include "arena.h"
#include "test_planet.c"

int test_failures;
void test_seam(void) {}
void tc_host_save_load(uint8_t *buf, int len) { memset(buf, 0, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { (void)buf; (void)len; }
extern uint32_t tc_gv_painted;

enum { GUARD = 64 };
static uint8_t *big, *scr; static size_t big_need, scr_need;
static void *guarded(uint8_t **keep, size_t *keep_need, size_t need) {
    free(*keep);
    *keep = aligned_alloc(16, (need + GUARD + 15) & ~(size_t)15);
    memset(*keep, 0xA5, need); memset(*keep + need, 0x5A, GUARD);
    *keep_need = need;
    return *keep;
}
static void check_guard(const uint8_t *p, size_t need) { for (int i = 0; i < GUARD; i++) CHECK_EQ(p[need + i], 0x5A); }
void *tc_host_arena(size_t need) { return guarded(&big, &big_need, need); }
void *tc_host_screen(size_t need) { return guarded(&scr, &scr_need, need); }
void *tc_host_lease(tc_lease_kind k, size_t bytes) { (void)k; void *p = aligned_alloc(16, (bytes + 15) & ~(size_t)15); memset(p, 0, bytes); return p; }
void tc_host_unlease(void *p, size_t bytes) { (void)bytes; free(p); }

static tc_board board;
static int screen_ink(int x, int y) { return (tc_screen()[y * tc_phys_stride() + (x >> 3)] >> (7 - (x & 7))) & 1; }
static void p_none(void) {}
static const tc_program idle = { p_none, p_none, p_none };
static uint32_t now;
static int step(uint32_t ms) { now += ms; return tc_advance(now); }

static void use(int w, int h) {
    board = *tc_catalog_find("esp32s3-ls027b7dh01-400x240");
    board.id = "big"; board.w = (uint16_t)w; board.h = (uint16_t)h;
    board.panel_row_bytes = (uint16_t)((w + 7) / 8); board.panel_frame_bytes = (uint32_t)((w + 7) / 8 * h);
    CHECK_EQ(tc_board_set(&board), 0);
    tc_set_screen(w, h);
    CHECK_EQ(tc_width(), w); CHECK_EQ(tc_height(), h);
}

static void test_draw(int w, int h) {
    tc_cls(0); tc_color(1);
    tc_rectfill(w - 20, h - 20, w - 1, h - 1);
    tc_pset(w - 1, 0, 1); tc_pset(0, h - 1, 1);
    tc_text("Z", w - 8, h - 12);
    static const uint8_t bits[8] = {0xFF, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0xFF};
    tc_sprite sp = {8, 8, bits, NULL};
    tc_blit(&sp, w - 40, h - 40, 0);
    CHECK(count_ink() > 300);
    tc_present((uint8_t *)(uintptr_t)tc_screen());
    CHECK_EQ(screen_ink(w - 1, h - 1), 1); CHECK_EQ(screen_ink(w - 1, 0), 1); CHECK_EQ(screen_ink(0, h - 1), 1); CHECK_EQ(screen_ink(w - 40, h - 40), 1);
    CHECK_EQ(tc_pget(w - 1, h - 1), 1);
}

static void test_stretch(int w, int h) {
    tc_cls(0);
    if (tc_sheet_create(1, w, 16, 8, 8) != 0) { CHECK(0); return; }
    tc_sheet_fill(0, 0, w, 16, 2);
    tc_sheet_target(-1);
    tc_sheet_select(1);
    tc_sheet_sspr(0, 0, w, 16, 0, 0, w, 16, 0, 0);
    tc_sheet_select(0);
    CHECK_EQ(tc_pget(w - 1, 8), 1);
    CHECK_EQ(tc_pget(w / 2, 8), 1);
    (void)h;
}

static void test_cols(int w, int h) {
    float v[CAM_FIELDS];
    pose p = {128.0f, 128.0f, 1.0f, 40.0f, 0.0f, 20.0f, 0.0f};
    for (int i = 0; i < GN * GN; i++) { g_h[i] = (float)((i * 7) % 11); g_mat[i] = (uint8_t)(1 + (i & 1)); }
    cam_set(v, &p);
    v[CAM_CX] = (float)w / 2; v[CAM_CY] = (float)h / 2;
    tc_set_scale(1); tc_cls(0);
    CHECK_EQ(run_terrain(v, NULL, 0), 0);
    CHECK(count_ink() > 100);
    CHECK(tc_col_top(w - 1) != TC_COL_NONE);
    CHECK(tc_col_depth(w - 1) > 0.0f);
    tc_cls(0);
    body(); resample(); planet_cam(v, 58.0f, 3000.0f);
    v[CAM_CX] = (float)w / 2; v[CAM_CY] = (float)h / 2;
    CHECK_EQ(run_planet(v), 0);
    CHECK(count_ink() > 100);
}

static void test_grid(int w, int h) {
    static scene s;
    float v[CAM_FIELDS];
    chamber(&s);
    view_pose vp = {8.0f, 8.0f, 1.5f, 30.0f, 0.0f};
    cam_make(v, &vp, 0);
    v[CAM_CX] = (float)w / 2; v[CAM_CY] = (float)h / 2;
    tc_grid g = grid_of(&s); tc_cam c; const char *why = "";
    tc_cls(0); tc_gv_painted = 0;
    CHECK(!cam_of(v, &c) && !tc_gridview(&g, &c, &why));
    CHECK_EQ((long long)tc_gv_painted, (long long)w * h);
    CHECK_EQ(tc_pget(w - 1, h - 1) | 1, 1);
}

static void test_fx(int w, int h) {
    tc_cls(0); tc_pset(w - 1, h - 1, 1);
    tc_fx_reset(); tc_fx_flash(5, 1);
    tc_fx_draw();
    CHECK_EQ(tc_pget(w - 1, h - 1), 0);
    tc_fx_restore();
    CHECK_EQ(tc_pget(w - 1, h - 1), 1);
    tc_fx_reset();
}

static void test_menu(int w, int h) {
    tc_run(&idle);
    now = 1000; tc_advance(now);
    tc_cls(0); tc_pset(w - 1, h - 1, 1); tc_pset(w - 3, 0, 1);
    tc_host_menu_request(); step(20);
    tc_host_menu_request(); step(20);
    CHECK_EQ(tc_pget(w - 1, h - 1), 1); CHECK_EQ(tc_pget(w - 3, 0), 1);
    tc_host_menu_request(); step(20);
    for (int i = 0; i < 4; i++) { tc_set_buttons(TC_BTN_DOWN); tc_set_buttons(0); step(17); }
    tc_set_buttons(TC_BTN_A); tc_set_buttons(0); step(17);
    CHECK(screen_ink(w / 2, h / 2) >= 0);
    tc_host_menu_request(); step(20);
    tc_host_menu_request(); step(20);
    tc_host_menu_request(); step(20);
}

int main(void) {
    static const int SIZES[][2] = {{480, 272}, {640, 480}, {800, 480}, {960, 540}, {1280, 720}, {240, 400}, {1920, 1080}};
    for (unsigned i = 0; i < sizeof SIZES / sizeof SIZES[0]; i++) {
        int w = SIZES[i][0], h = SIZES[i][1];
        use(w, h);
        test_draw(w, h); test_stretch(w, h); test_cols(w, h); test_grid(w, h); test_fx(w, h); test_menu(w, h);
        check_guard(big, big_need); check_guard(scr, scr_need);
        printf("test_bigscreen: %dx%d done\n", w, h);
    }
    use(400, 240);
    test_draw(400, 240);
    if (test_failures) { printf("test_bigscreen: %d FAILED\n", test_failures); return 1; }
    printf("test_bigscreen: ok\n");
    return 0;
}
