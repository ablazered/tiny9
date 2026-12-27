#include "test.h"
#include "tc_state.h"

static int stored = -1, stores;
void tc_host_invert_store(int on) { stored = on; stores++; }

static uint32_t now;
static void p_update(void) {}
static void p_draw(void) { tc_cls(0); tc_pset(1, 1, 1); }
static const tc_program prog = { NULL, p_update, p_draw };

static int bit(int x, int y) { return tc_screen()[y * tc_phys_stride() + (x >> 3)] >> (7 - (x & 7)) & 1; }
static long lit(void) {
    long n = 0;
    for (int i = 0; i < tc_phys_bytes(); i++) for (int b = 0; b < 8; b++) n += tc_screen()[i] >> b & 1;
    return n;
}
static void frame(void) { now += 17; tc_advance(now); }
static void start(void) {
    tc_set_user_invert(0);
    tc_set_buttons(0);
    tc_input_latch();
    tc_run(&prog);
    now = 1000;
    tc_advance(now);
}

static void test_polarity(void) {
    for (int scale = 1; scale <= 3; scale += 2) {
        for (int mask = 0; mask < 4; mask++) {
            start();
            tc_set_scale(scale);
            tc_invert(mask & 1);
            tc_set_user_invert(mask >> 1);
            frame();
            int shown = (mask & 1) ^ (mask >> 1);
            CHECK_EQ(tc_output_inverted(), shown);
            long ink = (long)scale * scale;
            CHECK_EQ(lit(), shown ? tc_phys_bytes() * 8L - ink : ink);
            int ox = (tc_phys_w() - tc_width() * scale) / 2, oy = (tc_phys_h() - tc_height() * scale) / 2;
            CHECK_EQ(bit(ox + scale, oy + scale), !shown);
            CHECK_EQ(bit(tc_phys_w() - 1, tc_phys_h() - 1), shown);
            CHECK_EQ(tc_pget(1, 1), 1);
            CHECK_EQ(tc_pget(0, 0), 0);
        }
    }
    tc_set_scale(1);
}

static void test_program_setting(void) {
    start();
    CHECK_EQ(tc_invert(-1), 1);
    CHECK_EQ(tc_invert(-1), 0);
    CHECK_EQ(tc_invert(9), 1);
    CHECK_EQ(tc_invert(0), 0);
    tc_invert(1);
    tc_set_user_invert(1);
    CHECK_EQ(tc_output_inverted(), 0);
    tc_run(&prog);
    CHECK_EQ(tc_output_inverted(), 1);
    CHECK_EQ(tc_user_invert(), 1);
    tc_advance(now += 17);
    CHECK_EQ(bit(1, 1), 0);
    tc_set_user_invert(0);
}

static void test_user_setting(void) {
    start();
    stores = 0;
    frame();
    CHECK_EQ(bit(1, 1), 1);
    tc_set_user_invert(1);
    CHECK_EQ(stored, 1);
    CHECK_EQ(stores, 1);
    CHECK_EQ(bit(1, 1), 0);
    CHECK_EQ(bit(0, 0), 1);
    tc_set_user_invert(7);
    CHECK_EQ(tc_user_invert(), 1);
    tc_set_user_invert(0);
    CHECK_EQ(stored, 0);
    CHECK_EQ(bit(1, 1), 1);
}

static void test_cost_unchanged(void) {
    start();
    frame();
    tc_chip_cost off = tc_chip_frame_cost();
    tc_chip_work offw = tc_chip_frame_counts();
    tc_set_user_invert(1);
    frame();
    tc_chip_cost on = tc_chip_frame_cost();
    tc_chip_work onw = tc_chip_frame_counts();
    CHECK_EQ(onw.present_bytes, offw.present_bytes);
    CHECK_EQ(onw.pixels, offw.pixels);
    CHECK_EQ(on.pixel_us, off.pixel_us);
    CHECK_EQ(on.present_us, off.present_us);
    CHECK(on.panel_us > off.panel_us);
    tc_set_user_invert(0);
}

static uint32_t tap(uint32_t m) { tc_set_buttons(m); now += 17; tc_advance(now); tc_set_buttons(0); now += 17; return tc_advance(now); }

static void test_menu(void) {
    start();
    frame();
    tc_host_menu_request();
    frame();
    CHECK_EQ(bit(0, 0), 0);
    for (int i = 0; i < 3; i++) tap(TC_BTN_DOWN);
    tap(TC_BTN_A);
    for (int i = 0; i < 3; i++) tap(TC_BTN_DOWN);
    tap(TC_BTN_A);
    CHECK_EQ(tc_user_invert(), 1);
    CHECK_EQ(stored, 1);
    CHECK_EQ(bit(0, 0), 1);
    tap(TC_BTN_B);
    tap(TC_BTN_B);
    CHECK_EQ(bit(1, 1), 0);
    CHECK_EQ(bit(0, 0), 1);
    tc_set_user_invert(0);
}

void test_invert(void) {
    test_polarity();
    test_program_setting();
    test_user_setting();
    test_cost_unchanged();
    test_menu();
}
