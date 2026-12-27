#include "hints_test.h"

static void test_battery_levels(void) {
    static const struct { int mv, percent, segs, low; } T[] = {
        { 4200, 100, 4, 0 }, { 5000, 100, 4, 0 }, { 3900, 66, 3, 0 }, { 3750, 50, 2, 0 }, { 3600, 33, 2, 0 }, { 3560, 28, 2, 0 }, { 3500, 22, 1, 1 }, { 3312, 1, 1, 1 }, { 3300, 0, 0, 1 }, { 3000, 0, 0, 1 },
    };
    select_board(TB_LS027B7DH01);
    for (size_t i = 0; i < sizeof T / sizeof T[0]; i++) {
        fake_mv = T[i].mv;
        run(GAME);
        step(0, 2);
        CHECK_EQ(tc_battery_percent(), T[i].percent);
        CHECK_EQ(tc_battery_low(), T[i].low);
        CHECK_EQ(icon_ink(2, 9), ICON_INK + 6 * T[i].segs);
        CHECK_EQ(icon_ink(0, 2) + icon_ink(9, 12), 0);
        CHECK(tc_hints_zone() == STRIP);
        if (T[i].low) {
            step(0, 32);
            CHECK_EQ(icon_ink(2, 9), ICON_INK);
            step(0, 62);
            CHECK_EQ(icon_ink(2, 9), ICON_INK + 6 * T[i].segs);
        }
        if (T[i].mv == 3750) save_bin("battery-3750");
    }
    fake_mv = -1;
    run(GAME);
    step(0, 2);
    CHECK_EQ(tc_battery_percent(), -1);
    CHECK_EQ(icon_ink(0, 12), 0);
    select_board(TB_SMALL);
    fake_mv = 4000;
    run(GAME);
    step(0, 2);
    CHECK_EQ(tc_battery_percent(), -1);
    fake_mv = -1;
    select_board(TB_LS027B7DH01);
}

static void test_toast_and_menu(void) {
    select_board(TB_LS027B7DH01);
    static const char CLEAR[] = "function _update60() end function _draw() cls() end";
    int w = tc_phys_w();
    fake_mv = 3800;
    run(CLEAR);
    step(0, 2);
    CHECK_EQ(ink(w - 120, 0, w, STRIP), 0);
    fake_mv = 3400;
    run(CLEAR);
    step(0, 2);
    CHECK(ink(w - 120, 0, w, STRIP) > 50);
    save_bin("battery-toast");
    step(0, 4 * 60 - 2);
    CHECK(ink(w - 120, 0, w, STRIP) > 0);
    step(0, 4 * 60 + 4);
    CHECK_EQ(ink(w - 120, 0, w, STRIP), 0);
    step(0, 60 * 60 - 4);
    CHECK_EQ(ink(w - 120, 0, w, STRIP), 0);
    step(0, 60 * 60 + 4);
    CHECK(ink(w - 120, 0, w, STRIP) > 50);
    run("-- hints: yes\nfunction _update60() end function _draw() cls() end");
    step(0, 2);
    CHECK_EQ(ink(w - 120, 0, w, STRIP), 0);
    fake_mv = 3800;
    run(CLEAR);
    step(0, 2);
    tc_set_buttons(TC_BTN_MENU);
    tc_advance(100000);
    tc_set_buttons(0);
    tc_advance(100020);
    CHECK_EQ(ink(w - 18, 0, w - 1, 9), ICON_INK + 6 * 3);
    save_bin("battery-menu");
    tc_set_buttons(TC_BTN_MENU);
    tc_advance(100040);
    tc_set_buttons(0);
    tc_advance(100060);
    fake_mv = -1;
}

static tc_board powered;

static void test_charging(void) {
    powered = *tb(TB_LS027B7DH01);
    powered.batt_charging_mv = 4150;
    CHECK_EQ(tc_board_set(&powered), 0);
    static const struct { int mv, charging, percent, ink; } T[] = {
        { 4300, 1, -1, 13 }, { 4200, 1, -1, 13 }, { 4150, 1, -1, 13 }, { 4149, 0, 94, 6 * 4 }, { 3400, 0, 11, 6 * 1 },
    };
    for (size_t i = 0; i < sizeof T / sizeof T[0]; i++) {
        fake_mv = T[i].mv;
        run(GAME);
        step(0, 2);
        CHECK_EQ(tc_battery_charging(), T[i].charging);
        CHECK_EQ(tc_battery_percent(), T[i].percent);
        CHECK_EQ(tc_battery_low(), T[i].mv == 3400);
        CHECK_EQ(icon_ink(2, 9), ICON_INK + T[i].ink);
        if (T[i].mv == 4200) save_bin("battery-charging");
    }
    fake_mv = 4200;
    select_board(TB_LS027B7DH01);
    run(GAME);
    step(0, 2);
    CHECK_EQ(tc_battery_charging(), 0);
    CHECK_EQ(tc_battery_percent(), 100);
    fake_mv = -1;
}

static int sound_peak(int mv) {
    int16_t pcm[1024];
    fake_mv = mv;
    run("local n = 0 function _update60() n = n + 1 if n == 2 then sfx(\"coin\") end end function _draw() cls() end");
    step(0, 3);
    tc_audio_peak();
    tc_audio_render(pcm, 1024);
    return tc_audio_peak();
}

static void test_audio_cap(void) {
    select_board(TB_LS027B7DH01);
    tc_set_volume(10);
    int full = sound_peak(3800);
    CHECK(full > 1000);
    powered.audio_cap_pm = 562;
    CHECK_EQ(tc_board_set(&powered), 0);
    int capped = sound_peak(3800), low = sound_peak(3400);
    CHECK(abs(capped * 1000 - full * 562) <= full * 562 / 50);
    CHECK(abs(low * 1000 - capped * 708) <= capped * 708 / 50);
    CHECK_EQ(sound_peak(-1), capped);
    tc_set_volume(5);
    CHECK(abs(sound_peak(3800) * 1000 - capped * 500) <= capped * 500 / 50);
    tc_set_volume(10);
    fake_mv = -1;
    select_board(TB_LS027B7DH01);
    run(GAME);
}

void test_battery(void) {
    test_battery_levels();
    test_charging();
    test_audio_cap();
    test_toast_and_menu();
}
