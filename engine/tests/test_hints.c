#include "phys.h"
#include "hints_test.h"
#include "hib.h"

int fake_mv = -1;
int tc_host_battery_mv(void) { return fake_mv; }
static int fake_menu_hint;                           /* With 1, the host is a console that a person plays on. Other tests keep the value 0 and get no notice. */
int tc_host_menu_hint(void) { return fake_menu_hint; }

static void test_zone_layout(void) {
    for (int b = 0; b < TB_COUNT; b++) {
        select_board(b);
        run(GAME);
        step(0, 2);
        int h = tc_phys_h(), w = tc_phys_w();
        CHECK_EQ(tc_hints_zone(), STRIP);
        CHECK_EQ(tc_game_h(), h - STRIP);
        CHECK_EQ(tc_height(), h - STRIP);
        CHECK_EQ(tc_width(), w);
        CHECK_EQ(slot(0), (float)(h - STRIP));
        CHECK_EQ(slot(1), 0.0f);
        CHECK(tc_hints_visible());
        CHECK_EQ(differs_from_hatch(0, h - STRIP), 0);
        CHECK(strip_ink() > 60);
        for (int y = h - STRIP; y < h; y++) CHECK_EQ(screen_px(0, y), 0);
        CHECK_EQ(screen_px(0, h - STRIP - 1), 1);
        CHECK_EQ(tc.h, h - STRIP);
        char name[40];
        snprintf(name, sizeof name, "hints-%s", tb(b)->id);
        save_bin(name);
        step(TC_BTN_B, tc_frame() + 2);
        step(0, tc_frame() + 2);
        snprintf(name, sizeof name, "hints-%s-start", tb(b)->id);
        save_bin(name);
        step(TC_BTN_B, tc_frame() + 2);
        step(0, tc_frame() + 2);
        snprintf(name, sizeof name, "hints-%s-pin", tb(b)->id);
        save_bin(name);
    }
    select_board(TB_LS027B7DH01);
}

static void test_zone_untouched(void) {
    static const char FILL[] = "-- hints: yes\nfunction _update60() hints{A = 'go', B = 'back'} end function _draw() rectfill(-1000, -1000, 1000, 1000, 7) end\n";
    static const char CLEAR[] = "-- hints: yes\nfunction _update60() hints{A = 'go', B = 'back'} end function _draw() cls() end\n";
    static const char SHIFT[] = "-- hints: yes\nfunction _update60() hints{A = 'go', B = 'back'} end function _draw() camera(0, -300) clip(0, 0, 400, 500) rectfill(0, 0, 400, 500, 7) end\n";
    uint8_t seen[3][T_PHYS_STRIDE * STRIP];
    const char *const src[3] = { FILL, CLEAR, SHIFT };
    for (int i = 0; i < 3; i++) {
        select_board(TB_LS027B7DH01);
        run(src[i]);
        step(0, 2);
        memcpy(seen[i], tc_screen() + (tc_phys_h() - STRIP) * tc_phys_stride(), (size_t)(STRIP * tc_phys_stride()));
    }
    CHECK(!memcmp(seen[0], seen[1], (size_t)(STRIP * tc_phys_stride())));
    CHECK(!memcmp(seen[0], seen[2], (size_t)(STRIP * tc_phys_stride())));
    CHECK(strip_ink() > 0);
}

static void test_without_and_small_screen(void) {
    select_board(TB_LS027B7DH01);
    run(PLAIN);
    step(0, 2);
    CHECK_EQ(tc_hints_zone(), 0);
    CHECK_EQ(tc_height(), 240);
    CHECK_EQ(slot(0), 240.0f);
    CHECK_EQ(differs_from_hatch(0, 240), 0);
    CHECK_EQ(tc_hints_visible(), 0);
    CHECK_EQ(tc_hints_called(), 1);
    run("-- hints: yes\nfunction _init() screen(200, 100) end function _draw() rectfill(0, 0, 199, 99, 7) end\n");
    step(0, 2);
    CHECK_EQ(tc_scale(), 2);
    CHECK_EQ(tc_hints_zone(), 2 * STRIP);
    CHECK_EQ(ink(0, 0, 400, 8), 0);
    CHECK_EQ(ink(0, 8, 400, 208), 400 * 200);
    CHECK_EQ(ink(0, 208, 400, 216), 0);
    run("-- hints: yes\nfunction _init() screen(200, 100, 7) end function _update60() hints{A = 'go'} end function _draw() cls() end\n");
    step(0, 2);
    CHECK_EQ(ink(0, 0, 400, 8), 400 * 8);
    CHECK_EQ(ink(0, 8, 400, 208), 0);
    CHECK_EQ(ink(0, 208, 400, 216), 400 * 8);
    CHECK(ink(0, 216, 400, 240) > 400 * 24 / 2 && ink(0, 216, 400, 240) < 400 * 24);
}

static void test_scaled_strip(void) {
    select_board(TB_LS027B7DH01);
    run("-- hints: yes\nfunction _init() screen(120, 60) end function _update60() hints{A = 'place', B = 'delete'} end function _draw() rectfill(-50, -50, 600, 500, 7) end\n");
    step(0, 2);
    CHECK_EQ(tc_scale(), 3);
    CHECK_EQ(tc_hints_zone(), 3 * STRIP);
    CHECK_EQ(tc_height(), 60);
    CHECK_EQ(ink(0, 0, 400, 12), 0);
    CHECK_EQ(ink(0, 12, 400, 192), 360 * 180);
    CHECK_EQ(ink(0, 192, 400, 204), 0);
    CHECK(ink(0, 204, 400, 240) > 0);
}

static void test_timer_and_setting(void) {
    select_board(TB_LS027B7DH01);
    run(GAME);
    step(TC_BTN_UP, 230);
    CHECK(tc_hints_visible());
    CHECK(strip_ink() > 0);
    step(TC_BTN_UP, 250);
    CHECK_EQ(tc_hints_visible(), 0);
    CHECK_EQ(strip_ink(), 0);
    CHECK_EQ(tc_hints_zone(), STRIP);
    CHECK_EQ(tc_height(), 228);
    step(TC_BTN_UP, 600);
    CHECK_EQ(tc_hints_visible(), 0);
    uint32_t last = tc_frame();
    step(0, last + 6 * 60 - 10);
    CHECK_EQ(tc_hints_visible(), 0);
    step(0, last + 6 * 60 + 10);
    CHECK(tc_hints_visible());
    step(TC_BTN_UP, tc_frame() + 4);
    CHECK_EQ(tc_hints_visible(), 0);
    step(TC_BTN_B, tc_frame() + 2);
    CHECK(tc_hints_visible());
    step(0, tc_frame() + 2);
    step(TC_BTN_B, tc_frame() + 2);
    step(TC_BTN_UP, tc_frame() + 600);
    CHECK(tc_hints_visible());
    tc_set_hints_enabled(0);
    step(0, tc_frame() + 4);
    CHECK_EQ(tc_hints_visible(), 0);
    CHECK_EQ(strip_ink(), 0);
    CHECK_EQ(tc_height(), 228);
    tc_set_hints_enabled(1);
    step(0, tc_frame() + 6);
    CHECK(tc_hints_visible());
    CHECK_EQ(tc_hints_called(), 1);
    CHECK(tc_hints_long() == NULL);
    run("-- hints: yes\nfunction _update60() if frame() < 10 then hints{A = 'jump over the wall', b = '  fire  ', q = 'x'} else hints() end end function _draw() cls() end");
    step(0, 2);
    CHECK(tc_hints_long() && !strcmp(tc_hints_long(), "jump over the wall"));
    CHECK(tc_hints_visible());
    step(0, 12);
    CHECK_EQ(tc_hints_visible(), 0);
    CHECK_EQ(tc_hints_zone(), STRIP);
    tc_hints_begin();
    CHECK_EQ(tc_hints_add("SELECT", "\xd0\xba\xd0\xb0\xd1\x80\xd1\x82\xd0\xb0 \xd0\xbc\xd0\xb8\xd1\x80\xd0\xb0"), 0);
    CHECK_EQ(tc_hints_add("q", "x"), -1);
    CHECK_EQ(tc_hints_add("ab", "x"), -1);
    run("function _update60() end function _draw() cls() end");
    step(0, 2);
    CHECK_EQ(tc_hints_called(), 0);
    CHECK_EQ(tc_hints_zone(), 0);
}

static void test_menu_hint(void) {
    select_board(TB_LS027B7DH01);
    run(PLAIN);
    step(0, 20);
    CHECK_EQ(differs_from_hatch(0, STRIP), 0);
    release();
    fake_menu_hint = 1;
    CHECK_EQ(tc_run_lua(PLAIN, sizeof PLAIN - 1), 0);
    step(0, 20);
    CHECK(differs_from_hatch(0, STRIP) > 40);
    step(0, 170);
    CHECK(differs_from_hatch(0, STRIP) > 40);
    step(0, 190);
    CHECK_EQ(differs_from_hatch(0, STRIP), 0);
    run(PLAIN);
    step(0, 20);
    CHECK_EQ(differs_from_hatch(0, STRIP), 0);
    fake_menu_hint = 0;
}

static void test_save_refused(void) {
    select_board(TB_LS027B7DH01);
    run(PLAIN);
    step(0, 20);
    tc_save_refused();
    step(0, 22);
    CHECK(differs_from_hatch(0, STRIP) > 40);
    CHECK(differs_from_hatch(STRIP, 2 * STRIP) > 40);
    CHECK_EQ(differs_from_hatch(2 * STRIP, 3 * STRIP), 0);
    tc_hibernate_refused();
    step(0, 24);
    CHECK(differs_from_hatch(0, STRIP) > 40);
    CHECK_EQ(differs_from_hatch(STRIP, 2 * STRIP), 0);
    tc_save_refused();
    step(0, 100);
    run(PLAIN);
    step(0, 20);
    CHECK(differs_from_hatch(STRIP, 2 * STRIP) > 40);
    step(0, 200);
    CHECK_EQ(differs_from_hatch(0, 2 * STRIP), 0);
    run(PLAIN);
    step(0, 20);
    CHECK_EQ(differs_from_hatch(0, 2 * STRIP), 0);
}

void test_hints(void) {
    test_save_refused();
    test_zone_layout();
    test_zone_untouched();
    test_without_and_small_screen();
    test_scaled_strip();
    test_timer_and_setting();
    test_menu_hint();
}
