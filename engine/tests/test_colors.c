/* The contrast ratio uses WCAG relative luminance. */
#include <math.h>
#include "test.h"
#include "tc_state.h"
#include "board.h"

static int stored(void) { return tc_host_setting_load("colors", 99); }

static double lin(unsigned c) { const double v = c / 255.0; return v <= 0.04045 ? v / 12.92 : pow((v + 0.055) / 1.055, 2.4); }
static double luminance(uint32_t c) { return 0.2126 * lin(c >> 16 & 255) + 0.7152 * lin(c >> 8 & 255) + 0.0722 * lin(c & 255); }
static double contrast(uint32_t a, uint32_t b) { const double x = luminance(a), y = luminance(b); return x > y ? (x + 0.05) / (y + 0.05) : (y + 0.05) / (x + 0.05); }

static uint32_t now;
static void p_update(void) {}
static void p_draw(void) { tc_cls(0); }
static const tc_program prog = { NULL, p_update, p_draw };
static uint32_t tap(uint32_t m) { tc_set_buttons(m); now += 17; tc_advance(now); tc_set_buttons(0); now += 17; return tc_advance(now); }

static void test_presets(void) {
    CHECK_EQ(tc_color_count(), 14);
    for (int i = 1; i < tc_color_count(); i++) {
        uint32_t ink, paper;
        tc_color_entry(i, &ink, &paper);
        CHECK(luminance(ink) < luminance(paper));
        if (contrast(ink, paper) < 4.0) { printf("preset %d (%s): contrast %.2f\n", i, tc_color_name(i, TC_LANG_EN), contrast(ink, paper)); CHECK(0); }
        for (int l = 0; l < TC_LANGS; l++) CHECK(tc_color_name(i, l)[0] != 0);
    }
    for (int l = 0; l < TC_LANGS; l++) CHECK(tc_color_name(0, l)[0] != 0);
}

static void test_boards(void) {
    for (int i = 0; i < TC_CATALOG_COUNT; i++) {
        const tc_board *b = &tc_catalog[i];
        CHECK_EQ(tc_board_set(b), 0);
        CHECK_EQ(tc_colors_available(), b->color != 0);
        if (b->color) { CHECK(luminance(b->ink) < luminance(b->paper)); CHECK(contrast(b->ink, b->paper) >= 4.0); }
        tc_set_colors(1);
        if (!b->color) { CHECK_EQ(tc_color_ink(), b->ink); CHECK_EQ(tc_color_paper(), b->paper); }
        tc_set_colors(0);
    }
}

static void test_menu(void) {
    const tc_board *b = tc_catalog_find("esp32s3-axs15231b-480x320");
    CHECK(b != NULL);
    if (!b) return;
    CHECK_EQ(tc_board_set(b), 0);
    tc_set_colors(2);
    tc_run(&prog);
    now = 1000;
    tc_advance(now);
    CHECK_EQ(tc_colors(), 2);
    uint32_t ink, paper;
    tc_color_entry(2, &ink, &paper);
    CHECK_EQ(tc_color_ink(), ink);
    CHECK_EQ(tc_color_paper(), paper);
    tc_set_colors(0);
    CHECK_EQ(tc_color_ink(), b->ink);
    tc_host_menu_request();
    now += 17; tc_advance(now);
    for (int i = 0; i < 3; i++) tap(TC_BTN_DOWN);
    tap(TC_BTN_A);
    for (int i = 0; i < 7; i++) tap(TC_BTN_DOWN);
    tap(TC_BTN_RIGHT);
    CHECK_EQ(tc_colors(), 1);
    CHECK_EQ(stored(), 1);
    tap(TC_BTN_LEFT); tap(TC_BTN_LEFT);
    CHECK_EQ(tc_colors(), tc_color_count() - 1);
    tap(TC_BTN_A);
    CHECK_EQ(tc_colors(), 0);
    CHECK_EQ(stored(), 0);
    tc_set_colors(99);
    CHECK_EQ(tc_colors(), 0);
}

static void test_no_row(void) {
    CHECK_EQ(tc_board_set(&tc_catalog[0]), 0);
    CHECK_EQ(tc_colors_available(), 0);
    tc_set_colors(3);
    CHECK_EQ(tc_color_ink(), tc_catalog[0].ink);
    CHECK_EQ(tc_color_paper(), tc_catalog[0].paper);
    tc_set_colors(0);
}

void test_colors(void) { test_presets(); test_boards(); test_menu(); test_no_row(); tc_board_set(&tc_catalog[0]); }
