/* Tests of the system layer (sys.c, input.c). */
#include "test.h"
#include "tc_state.h"
#include "boards.h"

static int updates, draws, inits, seen_mask, exit_at, exit_calls, exit_in_update, in_update, vol_stored = -1;
static uint32_t now;

void tc_host_exit_to_shell(void) { exit_calls++; exit_in_update += in_update; }
void tc_host_volume_store(int v) { vol_stored = v; }

static void p_init(void) { inits++; }
static void p_update(void) {
    in_update = 1;
    updates++;
    seen_mask = 0;
    for (int b = 0; b < TC_BTN_COUNT; b++) seen_mask |= tc_btn(1 << b) << b;
    if (exit_at && updates == exit_at) tc_request_exit();
    in_update = 0;
}
static void p_draw(void) { draws++; tc_cls(0); tc_pset(1, 1, 1); }
static const tc_program prog = { p_init, p_update, p_draw };

static void start(void) {
    updates = draws = inits = exit_calls = exit_in_update = exit_at = 0;
    tc_set_buttons(0);
    tc_input_latch();
    tc_run(&prog);
    now = 1000;
    tc_advance(now);
}

static int step(uint32_t ms) { now += ms; return tc_advance(now); }
static void tap(uint32_t mask) { tc_set_buttons(mask); tc_set_buttons(0); }
static int bar_pixel(void) { return tc_screen()[226 * tc_phys_stride() + 150 / 8] >> (7 - 150 % 8) & 1; }

static void open_menu(void) {
    tc_set_buttons(TC_BTN_START | TC_BTN_SELECT);
    step(0);
    step(1000);
    tc_set_buttons(0);
    step(17);
}

static void test_gesture(void) {
    start();
    tc_set_buttons(TC_BTN_START | TC_BTN_SELECT);
    step(0);
    for (int i = 0; i < 5; i++) step(198);
    int u = updates;
    CHECK(u > 1);
    CHECK_EQ(seen_mask, TC_BTN_START | TC_BTN_SELECT);
    CHECK_EQ(bar_pixel(), 1);
    CHECK_EQ(step(10), 1);
    CHECK_EQ(bar_pixel(), 0);
    CHECK_EQ(updates, u);
    CHECK_EQ(step(17), 0);
    int d = draws;
    step(500);
    CHECK_EQ(draws, d);
    CHECK_EQ(updates, u);

    start();
    tc_set_buttons(TC_BTN_START | TC_BTN_SELECT);
    step(0);
    step(290);
    CHECK_EQ(bar_pixel(), 0);
    step(20);
    CHECK_EQ(bar_pixel(), 1);
    tc_set_buttons(TC_BTN_START);
    step(17);
    tc_set_buttons(TC_BTN_START | TC_BTN_SELECT);
    step(17);
    u = updates;
    step(900);
    CHECK(updates > u);
}

static void test_menu_flow(void) {
    start();
    open_menu();
    int u = updates, d = draws, fr = (int)tc_frame();
    step(3000);
    CHECK_EQ(updates, u); CHECK_EQ(draws, d); CHECK_EQ((int)tc_frame(), fr);
    tc_set_buttons(TC_BTN_A);
    CHECK_EQ(step(17), 1);
    CHECK_EQ(updates, u);
    CHECK_EQ(step(1), 0);
    CHECK_EQ(step(17), 1);
    CHECK_EQ(updates, u + 1);
    step(17);
    CHECK_EQ(seen_mask, 0);
    step(17);
    CHECK_EQ(seen_mask, 0);
    tc_set_buttons(0);
    step(17);
    tc_set_buttons(TC_BTN_A);
    step(17);
    CHECK_EQ(seen_mask, TC_BTN_A);
}

static void test_menu_button(void) {
    start();
    tc_set_buttons(TC_BTN_ALL);
    step(17);
    CHECK_EQ(seen_mask, TC_BTN_ALL);
    CHECK(TC_BTN_ALL == 0x3FF && TC_BTN_X == 256 && TC_BTN_Y == 512 && TC_BTN_START == 64 && TC_BTN_SELECT == 128);
    CHECK_EQ(tc_input_used(), TC_BTN_ALL);
    tc_set_buttons(0);
    step(17);
    int u = updates;
    tc_set_buttons(TC_BTN_MENU);
    step(17);
    step(17);
    CHECK(updates > u);
    CHECK_EQ(seen_mask, 0);
    u = updates;
    tc_set_buttons(0);
    CHECK_EQ(step(17), 1);
    CHECK_EQ(updates, u);
    tc_set_buttons(TC_BTN_X);
    step(17);
    CHECK_EQ(updates, u);
    tc_set_buttons(0);
    step(17);
    tap(TC_BTN_MENU);
    step(17);
    step(17);
    CHECK(updates > u);
    for (int i = 0; i < 4; i++) { step(17); CHECK_EQ(seen_mask, 0); }
    u = updates;
    tc_set_buttons(TC_BTN_MENU);
    tc_set_buttons(TC_BTN_MENU);
    step(17);
    tc_set_buttons(0);
    step(17);
    step(17);
    CHECK_EQ(updates, u + 1);
    tc_set_buttons(0);
    step(17);
}

static void test_swallow_chord(void) {
    start();
    tc_set_buttons(TC_BTN_START | TC_BTN_SELECT);
    step(0);
    step(1000);
    tap(TC_BTN_B);
    tc_set_buttons(TC_BTN_START | TC_BTN_SELECT);
    step(17);
    int u = updates;
    for (int i = 0; i < 5; i++) { step(300); CHECK_EQ(seen_mask, 0); }
    CHECK(updates > u);
    tc_set_buttons(0);
    step(17);
    step(17);
    tc_set_buttons(TC_BTN_LEFT);
    step(17);
    CHECK_EQ(seen_mask, TC_BTN_LEFT);
}

static void test_audio_volume(void) {
    static int16_t pcm[256];
    start();
    tc_tone(440, 3000, TC_WAVE_SQ50, 200);
    open_menu();
    tc_audio_render(pcm, 256);
    int loud = 0;
    for (int i = 0; i < 256; i++) loud |= pcm[i] != 0;
    CHECK_EQ(loud, 0);
    for (int i = 0; i < 3; i++) { tap(TC_BTN_DOWN); step(17); }
    tap(TC_BTN_A); step(17);
    tap(TC_BTN_LEFT);
    step(17);
    CHECK_EQ(tc_volume(), 9);
    CHECK_EQ(vol_stored, 9);
    tap(TC_BTN_LEFT); step(17); tap(TC_BTN_LEFT); step(17);
    CHECK_EQ(tc_volume(), 7);
    tap(TC_BTN_B); step(17);
    for (int i = 0; i < 3; i++) { tap(TC_BTN_UP); step(17); }
    tap(TC_BTN_A);
    step(17);
    tc_audio_render(pcm, 256);
    int peak = 0;
    for (int i = 0; i < 256; i++) peak = pcm[i] > peak ? pcm[i] : pcm[i] < -peak ? -pcm[i] : peak;
    CHECK(peak > 0);
    tc_audio_peak();
    tc_set_volume(10);
    tc_audio_render(pcm, 256);
    int full = tc_audio_peak();
    tc_set_volume(5);
    tc_audio_render(pcm, 256);
    int half = tc_audio_peak();
    CHECK(full > 0 && half > 0 && half <= full * 5 / 10 + 1 && half >= full * 5 / 10 - 400);
    tc_set_volume(99);
    CHECK_EQ(tc_volume(), 10);
    tc_set_volume(-3);
    CHECK_EQ(tc_volume(), 0);
    tc_set_volume(10);
}

static void test_exit_restart(void) {
    start();
    exit_at = 4;
    step(17); step(17);
    CHECK_EQ(exit_calls, 0);
    step(100);
    CHECK_EQ(updates, 4);
    CHECK_EQ(exit_calls, 1);
    CHECK_EQ(exit_in_update, 0);
    step(17); step(17);
    CHECK_EQ(exit_calls, 1);
    CHECK(updates > 4);

    start();
    step(17); step(17);
    int fr = (int)tc_frame();
    CHECK(fr >= 2);
    open_menu();
    tap(TC_BTN_DOWN); step(17);
    tap(TC_BTN_A);
    step(17);
    CHECK_EQ(inits, 2);
    CHECK_EQ((int)tc_frame(), 0);
    CHECK_EQ(exit_calls, 0);
    tc_set_buttons(0);
    step(17);
    open_menu();
    tap(TC_BTN_DOWN); step(17); tap(TC_BTN_DOWN); step(17);
    tap(TC_BTN_START);
    step(17);
    CHECK_EQ(exit_calls, 1);
    CHECK_EQ(exit_in_update, 0);
}

static void test_host_request(void) {
    start();
    tc_host_menu_request();
    CHECK_EQ(step(17), 1);
    int u = updates;
    step(500);
    CHECK_EQ(updates, u);
    tc_host_menu_request();
    CHECK_EQ(step(17), 1);
    step(17); step(17);
    CHECK(updates > u);
}

static int host_menu_key;
int tc_host_menu_key(void) { return host_menu_key; }

static void test_gesture_off(void) {
    const tc_board *own = tc_board_now();
    CHECK(own->has_menu_button);
    for (int how = 0; how < 2; how++) {
        static tc_board no_button;
        no_button = *own;
        no_button.has_menu_button = 0;
        host_menu_key = how;
        CHECK_EQ(tc_board_set(how ? &no_button : own), 0);
        start();
        tc_set_buttons(TC_BTN_START | TC_BTN_SELECT);
        step(0);
        for (int i = 0; i < 20; i++) step(198);
        CHECK_EQ(bar_pixel(), 0);
        CHECK_EQ(seen_mask, TC_BTN_START | TC_BTN_SELECT);
        int u = updates;
        step(198);
        CHECK(updates > u);
        tc_set_buttons(0);
        tc_host_menu_request();
        CHECK_EQ(step(17), 1);
        CHECK_EQ(tc_board_set(own), 0);
        host_menu_key = 0;
    }
}

static int item_slot, item_calls;
static int item_hook(int slot, int buttons) { (void)buttons; item_slot = slot; item_calls++; return 0; }
static void press(uint32_t mask) { tc_set_buttons(mask); step(17); tc_set_buttons(0); step(17); }
static void menu8_shot(int sel) {
    char path[64];
    snprintf(path, sizeof path, "build/menu8/menu8-%dx%d-%d.bin", tc_phys_w(), tc_phys_h(), sel);
    FILE *f = fopen(path, "wb");
    if (f) { fwrite(tc_screen(), 1, (size_t)tc_phys_bytes(), f); fclose(f); }
}
static void test_menu_slots(void) {
    static const int boards[] = { TB_LS027B7DH01, TB_SMALL };
    for (size_t b = 0; b < sizeof boards / sizeof boards[0]; b++) {
        tb_use(boards[b]);
        start();
        for (int slot = 1; slot <= TC_MENU_SLOTS; slot++) {
            char label[TC_MENU_LABEL + 1];
            snprintf(label, sizeof label, "Line %d", slot);
            tc_menu_item(slot, label, 0);
        }
        tc_menu_item_hook = item_hook;
        static const int ups[] = { 1, 8, 5, 3 };
        for (size_t u = 0; u < sizeof ups / sizeof ups[0]; u++) {
            const int want = TC_MENU_SLOTS + 1 - ups[u];
            tc_host_menu_request();
            step(17);
            for (int i = 0; i < ups[u]; i++) press(TC_BTN_UP);
            menu8_shot(want);
            item_calls = 0;
            press(TC_BTN_A);
            step(34);
            CHECK_EQ(item_calls, 1);
            CHECK_EQ(item_slot, want);
        }
        tc_menu_item_hook = NULL;
        tc_menu_clear();
    }
}

void test_system(void) {
    const tc_board *own = tc_board_now();
    static tc_board no_button;
    no_button = *own;
    no_button.has_menu_button = 0;
    CHECK_EQ(tc_board_set(&no_button), 0);
    test_gesture();
    test_menu_flow();
    test_menu_button();
    test_swallow_chord();
    test_audio_volume();
    test_exit_restart();
    test_host_request();
    CHECK_EQ(tc_board_set(own), 0);
    test_menu_slots();
    CHECK_EQ(tc_board_set(own), 0);
    tc_set_screen(tc_phys_w(), tc_phys_h());
    test_gesture_off();
}
