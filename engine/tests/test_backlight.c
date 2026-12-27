#include <stdio.h>
#include "test.h"
#include "tc_state.h"

static int steps, level_set = -1, sets;
int tc_host_backlight_steps(void) { return steps; }
void tc_host_backlight_set(int level) { level_set = level; sets++; }

static int updates, seen;
static uint32_t now;
static void p_update(void) {
    updates++;
    seen = 0;
    for (int b = 0; b < TC_BTN_COUNT; b++) seen |= tc_btn(1 << b) << b;
}
static void p_draw(void) { tc_cls(0); }
static const tc_program prog = { NULL, p_update, p_draw };

static void step(uint32_t ms) { now += ms; tc_advance(now); }
static void press(uint32_t mask) { tc_set_buttons(mask); step(17); tc_set_buttons(0); step(17); }
static void start(void) {
    tc_set_buttons(0);
    tc_input_latch();
    tc_run(&prog);
    now += 1000;
    step(17);
    step(17);
}
static int stored(void) { return tc_host_setting_load("backlight", 9); }

static void settings_row4(uint32_t b) {
    tc_host_menu_request();
    step(17);
    for (int i = 0; i < 3; i++) press(TC_BTN_DOWN);
    press(TC_BTN_A);
    for (int i = 0; i < 4; i++) press(TC_BTN_DOWN);
    press(b);
    tc_host_menu_request();
    step(17);
}

static void test_no_backlight(void) {
    steps = 0;
    start();
    sets = 0;
    const int lang = tc_lang();
    tc_host_setting_store("backlight", 3);
    tc_set_buttons(TC_BTN_MENU); step(17);
    tc_set_buttons(TC_BTN_MENU | TC_BTN_Y); step(17);
    tc_set_buttons(TC_BTN_MENU); step(17);
    tc_set_buttons(0); step(17);
    CHECK_EQ(sets, 0);
    CHECK_EQ(stored(), 3);
    CHECK_EQ(tc_backlight(), 0);
    settings_row4(TC_BTN_RIGHT);
    CHECK(tc_lang() != lang);
    CHECK_EQ(stored(), 3);
    tc_set_lang(lang);
    step(TC_BACKLIGHT_IDLE_MS + 1000);
    CHECK_EQ(sets, 0);
    CHECK(!tc_backlight_dimmed());
}

static void chord_y(void) {
    tc_set_buttons(TC_BTN_MENU); step(17);
    tc_set_buttons(TC_BTN_MENU | TC_BTN_Y); step(17);
}
static void chord_end(void) { tc_set_buttons(TC_BTN_MENU); step(17); tc_set_buttons(0); step(17); }

static void shot(void) {
    char path[96];
    snprintf(path, sizeof path, "build/backlight/caption-%s-%dx%d.bin", tc_lang_code(tc_lang()), tc_phys_w(), tc_phys_h());
    FILE *f = fopen(path, "wb");
    if (f) { fwrite(tc_screen(), 1, (size_t)tc_phys_bytes(), f); fclose(f); }
}

static void test_levels(void) {
    steps = 5;
    tc_host_setting_store("backlight", 2);
    start();
    CHECK_EQ(tc_backlight(), 2);
    CHECK_EQ(level_set, 2);
    const int u = updates, lang = tc_lang();
    tc_set_lang(TC_LANG_RU);
    chord_y();
    CHECK_EQ(tc_backlight(), 3);
    CHECK_EQ(level_set, 3);
    CHECK_EQ(stored(), 3);
    CHECK(!(seen & TC_BTN_Y));
    CHECK(updates > u);
    shot();
    chord_end();
    tc_set_lang(TC_LANG_EN);
    chord_y();
    shot();
    chord_end();
    tc_set_lang(lang);
    chord_y(); chord_end();
    CHECK_EQ(tc_backlight(), 0);
    CHECK_EQ(level_set, 0);
    settings_row4(TC_BTN_RIGHT);
    CHECK_EQ(tc_backlight(), 1);
    CHECK_EQ(stored(), 1);
    settings_row4(TC_BTN_LEFT);
    settings_row4(TC_BTN_LEFT);
    CHECK_EQ(tc_backlight(), 0);
    tc_set_backlight(4);
    CHECK_EQ(level_set, 4);
}

static void test_idle(void) {
    steps = 5;
    start();
    tc_set_backlight(3);
    press(TC_BTN_A);
    for (int t = 0; t < TC_BACKLIGHT_IDLE_MS - 1000; t += 500) step(500);
    CHECK(!tc_backlight_dimmed());
    tc_set_buttons(TC_BTN_B);
    for (int t = 0; t < 2000; t += 500) step(500);
    CHECK(!tc_backlight_dimmed());
    tc_set_buttons(0);
    for (int t = 0; t < TC_BACKLIGHT_IDLE_MS + 500; t += 500) step(500);
    CHECK(tc_backlight_dimmed());
    CHECK_EQ(level_set, 0);
    CHECK_EQ(tc_backlight(), 3);
    int u = updates;
    tc_set_buttons(TC_BTN_A);
    step(17); step(17);
    CHECK(!tc_backlight_dimmed());
    CHECK_EQ(level_set, 3);
    CHECK(updates > u);
    CHECK(!(seen & TC_BTN_A));
    tc_set_buttons(0); step(17);
    tc_set_buttons(TC_BTN_A); step(17);
    CHECK(seen & TC_BTN_A);
    tc_set_buttons(0); step(17);
    for (int t = 0; t < TC_BACKLIGHT_IDLE_MS + 500; t += 500) step(500);
    CHECK(tc_backlight_dimmed());
    tc_set_buttons(TC_BTN_MENU); step(17);
    tc_set_buttons(0); step(17);
    CHECK(!tc_backlight_dimmed());
    u = updates;
    step(17); step(17);
    CHECK(updates > u);
}

void test_backlight(void) {
    test_no_backlight();
    test_levels();
    test_idle();
    steps = 0;
    start();
}
