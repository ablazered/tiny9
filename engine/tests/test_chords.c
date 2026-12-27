#include "test.h"
#include "hib.h"
#include "tc_state.h"

static int updates, seen_mask, can_hibernate;
static uint32_t now;

int tc_host_can_hibernate(void) { return can_hibernate; }

static void p_update(void) {
    updates++;
    seen_mask = 0;
    for (int b = 0; b < TC_BTN_COUNT; b++) seen_mask |= tc_btn(1 << b) << b;
}
static void p_draw(void) { tc_cls(0); tc_pset(1, 1, 1); }
static const tc_program prog = { NULL, p_update, p_draw };

static void start(void) {
    tc_set_buttons(0);
    tc_input_latch();
    tc_run(&prog);
    tc_set_volume(10);
    tc_set_user_invert(0);
    now = 1000;
    tc_advance(now);
    tc_advance(now += 17);
    tc_hibernate_requested();
    updates = 0;
}
static void step(uint32_t ms) { now += ms; tc_advance(now); }

static long caption_ink(void) {
    long n = 0;
    const int stride = tc_phys_stride(), w = tc_phys_w();
    for (int y = 0; y < TC_HINTS_ZONE_H; y++)
        for (int x = w / 4; x < w - w / 4; x++) n += tc_screen()[y * stride + (x >> 3)] >> (7 - (x & 7)) & 1;
    return n;
}

static void test_release_opens_menu(void) {
    start();
    tc_set_buttons(TC_BTN_MENU);
    step(17); step(17);
    CHECK_EQ(updates, 2);
    tc_set_buttons(0);
    step(17);
    CHECK_EQ(updates, 2);
    step(300);
    CHECK_EQ(updates, 2);
}

static void test_chord_hides_button(void) {
    start();
    tc_set_buttons(TC_BTN_MENU);
    step(17);
    tc_set_buttons(TC_BTN_MENU | TC_BTN_A);
    step(17); step(17);
    CHECK_EQ(seen_mask, 0);
    CHECK(updates >= 3);
    int u = updates;
    tc_set_buttons(TC_BTN_A);
    step(17); step(17);
    CHECK(updates >= u + 2);
    CHECK_EQ(seen_mask, 0);
    tc_set_buttons(0);
    step(17);
    tc_set_buttons(TC_BTN_A);
    step(17);
    CHECK_EQ(seen_mask, TC_BTN_A);
    tc_set_buttons(TC_BTN_RIGHT);
    step(17);
    tc_set_buttons(TC_BTN_RIGHT | TC_BTN_MENU);
    step(17);
    CHECK_EQ(seen_mask, TC_BTN_RIGHT);
    tc_set_buttons(TC_BTN_RIGHT);
    u = updates;
    step(17);
    CHECK_EQ(updates, u);
    tc_set_buttons(0);
    start();
}

static void test_volume_repeat(void) {
    start();
    tc_set_buttons(TC_BTN_MENU | TC_BTN_UP);
    step(17);
    CHECK_EQ(tc_volume(), 10);
    tc_set_buttons(TC_BTN_MENU);
    tc_set_buttons(TC_BTN_MENU | TC_BTN_DOWN);
    step(0);
    CHECK_EQ(tc_volume(), 9);
    step(380);
    CHECK_EQ(tc_volume(), 9);
    step(40);
    CHECK_EQ(tc_volume(), 8);
    step(100);
    CHECK_EQ(tc_volume(), 8);
    step(30);
    CHECK_EQ(tc_volume(), 7);
    tc_set_buttons(TC_BTN_DOWN);
    step(500);
    CHECK_EQ(tc_volume(), 7);
    CHECK_EQ(seen_mask, 0);
    tc_set_buttons(0);
    for (int i = 0; i < 3; i++) step(17);
    tc_set_buttons(TC_BTN_MENU | TC_BTN_UP);
    step(17);
    tc_set_buttons(0);
    CHECK_EQ(tc_volume(), 8);
    for (int i = 0; i < 4; i++) step(17);
    CHECK(updates > 20);
}

static void test_sound_toggle(void) {
    start();
    tc_set_volume(7);
    tc_set_buttons(TC_BTN_MENU | TC_BTN_B);
    step(17);
    CHECK_EQ(tc_volume(), 0);
    tc_set_buttons(TC_BTN_MENU);
    step(17);
    tc_set_buttons(TC_BTN_MENU | TC_BTN_B);
    step(17);
    CHECK_EQ(tc_volume(), 7);
    tc_set_buttons(0);
    step(17);
    CHECK_EQ(seen_mask, 0);
}

static void test_chord_invert(void) {
    start();
    tc_set_buttons(TC_BTN_MENU | TC_BTN_X);
    step(17);
    CHECK_EQ(tc_user_invert(), 1);
    CHECK_EQ(seen_mask, 0);
    tc_set_buttons(TC_BTN_MENU);
    step(17);
    tc_set_buttons(TC_BTN_MENU | TC_BTN_X);
    step(17);
    CHECK_EQ(tc_user_invert(), 0);
    tc_set_buttons(0);
    step(17);
}

static void test_caption(void) {
    start();
    CHECK_EQ(caption_ink(), 0);
    tc_set_buttons(TC_BTN_MENU | TC_BTN_DOWN);
    step(17);
    CHECK(caption_ink() > 40);
    CHECK_EQ(count_ink(), 1);
    tc_set_buttons(0);
    for (int i = 0; i < 40; i++) step(17);
    CHECK(caption_ink() > 40);
    for (int i = 0; i < 40; i++) step(17);
    CHECK_EQ(caption_ink(), 0);
    tc_set_buttons(TC_BTN_MENU | TC_BTN_LEFT);
    step(17);
    CHECK(caption_ink() > 10);
}

static int hook_slot;
static int line_hook(int slot, int buttons) { (void)buttons; hook_slot = slot; return 0; }
static void pick_from_end(int ups) {
    tc_host_menu_request();
    step(17);
    for (int i = 0; i < ups; i++) { tc_set_buttons(TC_BTN_UP); step(17); tc_set_buttons(0); step(17); }
    tc_set_buttons(TC_BTN_A);
    step(17);
    tc_set_buttons(0);
    step(17);
    step(17);
}
static void test_turn_off_is_last(void) {
    start();
    can_hibernate = 1;
    tc_menu_item(1, "One", 0);
    tc_menu_item(2, "Two", 0);
    tc_menu_item_hook = line_hook;
    pick_from_end(1);
    CHECK(tc_hibernate_requested() == 1 && hook_slot == 0);
    pick_from_end(2);
    CHECK(tc_hibernate_requested() == 0 && hook_slot == 2);
    pick_from_end(3);
    CHECK(tc_hibernate_requested() == 0 && hook_slot == 1);
    tc_menu_item_hook = NULL;
    tc_menu_clear();
    can_hibernate = 0;
}

static void test_long_hold(void) {
    start();
    can_hibernate = 1;
    tc_set_buttons(TC_BTN_MENU);
    step(0);
    step(1400);
    CHECK_EQ(tc_hibernate_requested(), 0);
    step(150);
    CHECK_EQ(tc_hibernate_requested(), 1);
    tc_set_buttons(0);
    step(17);
    int u = updates;
    step(17);
    CHECK(updates > u);
    tc_set_buttons(TC_BTN_MENU | TC_BTN_UP);
    step(0);
    for (int i = 0; i < 20; i++) step(100);
    CHECK_EQ(tc_hibernate_requested(), 0);
    tc_set_buttons(0);
    step(17);
    can_hibernate = 0;
    tc_set_buttons(TC_BTN_MENU);
    step(0);
    step(2000);
    CHECK_EQ(tc_hibernate_requested(), 0);
    tc_set_buttons(0);
    u = updates;
    step(17);
    step(17);
    CHECK_EQ(updates, u);
}

void test_chords(void) {
    test_release_opens_menu();
    test_chord_hides_button();
    test_volume_repeat();
    test_sound_toggle();
    test_chord_invert();
    test_caption();
    test_long_hold();
    test_turn_off_is_last();
}
