#include <stdio.h>
#include <stdlib.h>
#include "run_host.h"
#include "store.h"
#include "boards.h"

static void select_board(int i) { CHECK_EQ(tb_use(i), 0); }

static int boot(const char *name) {
    char path[96];
    snprintf(path, sizeof path, "build/launch/%s.t9", name);
    uint32_t n;
    uint8_t *cart = slurp(path, &n);
    tc_set_scale(1);
    int r = tc_cart_launch(cart, n);
    for (uint32_t now = 0; now < 70; now += 17) tc_advance(now);
    free(cart);
    return r;
}

static void test_cart_needs(void) {
    select_board(TB_LS027B7DH01);
    CHECK_EQ(boot("need_400"), 0);
    CHECK_EQ(boot("need_128"), 0);
    CHECK_EQ(boot("need_heap"), 0);
    CHECK_EQ(boot("need_pool"), 0);
    CHECK_EQ(boot("pool_100k"), 0);
    CHECK_EQ(boot("prog_plain"), 0);
    select_board(TB_LCD);
    CHECK_EQ(boot("need_400"), TC_LAUNCH_NO_SCREEN);
    CHECK(error_has("This game is for a 400×240 screen, but the device has 240×240"));
    CHECK_EQ(boot("need_min_400"), TC_LAUNCH_NO_SCREEN);
    CHECK(error_has("This game needs a screen of at least 400×240, but the device has 240×240"));
    CHECK_EQ(boot("need_128"), 0);
    CHECK_EQ(boot("need_heap"), 0);
    CHECK_EQ(boot("prog_lua"), 0);
    CHECK_EQ(boot("prog_sample"), 0);
    select_board(TB_SMALL);
    CHECK_EQ(boot("need_400"), TC_LAUNCH_NO_SCREEN);
    CHECK_EQ(boot("need_128"), TC_LAUNCH_NO_SCREEN);
    CHECK(error_has("This game is for a 128×128 screen, but the device has 128×64"));
    CHECK_EQ(boot("need_heap"), TC_LAUNCH_NO_MEMORY);
    CHECK(error_has("This game needs 1500 KB of memory, the device has 224 KB"));
    CHECK_EQ(boot("need_pool"), TC_LAUNCH_NO_MEMORY);
    CHECK_EQ(boot("pool_100k"), TC_LAUNCH_NO_ROOM);
    CHECK(error_has("TC_CART_NO_ROOM"));
    CHECK_EQ(boot("prog_plain"), TC_LAUNCH_NO_RUNTIME);
    CHECK(error_has("WASM does not run"));
    CHECK_EQ(boot("prog_lua"), 0);
    CHECK_EQ(boot("prog_sample"), 0);
    CHECK_EQ(boot("blob_1100k"), TC_LAUNCH_NO_ROOM);
    select_board(TB_LS027B7DH01);
    CHECK_EQ(boot("blob_1100k"), 0);
    CHECK_EQ(boot("blob_huge"), TC_LAUNCH_NO_ROOM);
}

static int shown_ink(int x, int y) { return (tc_screen()[y * tc_phys_stride() + (x >> 3)] >> (7 - (x & 7))) & 1; }
static void check_started_screen(const char *cart, int want_h) {
    CHECK_EQ(boot(cart), 0);
    CHECK_EQ(tc_width(), 400);
    CHECK_EQ(tc_height(), want_h);
    tc_cls(0); tc_color(1); tc_rectfill(0, 0, 400, want_h);
    tc_present((uint8_t *)(uintptr_t)tc_screen());
    int top = (300 - want_h) / 2;
    CHECK_EQ(shown_ink(200, top), shown_ink(200, 150));
    CHECK_EQ(shown_ink(200, top + want_h - 1), shown_ink(200, 150));
    if (top) {
        CHECK(shown_ink(200, top - 1) != shown_ink(200, 150));
        CHECK(shown_ink(200, top + want_h) != shown_ink(200, 150));
    }
}

static void test_start_screen(void) {
    const tc_board *b = tc_catalog_find("esp32s3-st7305-400x300");
    CHECK(b != NULL);
    CHECK_EQ(tc_board_set(b), 0);
    CHECK_EQ(tc_phys_h(), 300);
    check_started_screen("need_400", 240);
    check_started_screen("need_400_wasm", 240);
    check_started_screen("prog_sample", 300);
    CHECK_EQ(boot("need_min_400"), 0);
    CHECK_EQ(tc_width(), 400); CHECK_EQ(tc_height(), 300);
    CHECK_EQ(boot("need_min_wasm"), 0);
    CHECK_EQ(tc_width(), 400); CHECK_EQ(tc_height(), 300);
    CHECK_EQ(boot("need_128"), 0);
    CHECK_EQ(tc_width(), 128); CHECK_EQ(tc_height(), 128);
    CHECK_EQ(boot("prog_sample"), 0);
    CHECK_EQ(tc_height(), 300);
}

static void test_store_fits(void) {
    char why[96];
    tc_store_entry e = { .type = TC_CART_LUA, .file_len = 3000, .raw_len = 9000, .need = { 400, 240, 0, 0, 0 } };
    select_board(TB_LS027B7DH01);
    CHECK_EQ(tc_store_fits(&e, why, sizeof why), 0);
    select_board(TB_LCD);
    CHECK_EQ(tc_store_fits(&e, why, sizeof why), TC_LAUNCH_NO_SCREEN);
    CHECK(strstr(why, "400×240") && strstr(why, "240×240"));
    e.need.min = 1;
    CHECK_EQ(tc_store_fits(&e, why, sizeof why), TC_LAUNCH_NO_SCREEN);
    CHECK(strstr(why, "at least 400×240") && strstr(why, "240×240"));
    select_board(TB_LS027B7DH01);
    CHECK_EQ(tc_store_fits(&e, why, sizeof why), 0);
    e.need.w = 440; e.need.h = 260;
    CHECK_EQ(tc_store_fits(&e, why, sizeof why), TC_LAUNCH_NO_SCREEN);
    select_board(TB_LCD);
    e.need.min = 0;
    e.need.w = e.need.h = 0;
    e.raw_len = 100 * 1024;
    CHECK_EQ(tc_store_fits(&e, why, sizeof why), 0);
    select_board(TB_SMALL);
    CHECK_EQ(tc_store_fits(&e, why, sizeof why), TC_LAUNCH_NO_ROOM);
    e.raw_len = 20 * 1024;
    CHECK_EQ(tc_store_fits(&e, why, sizeof why), 0);
    e.type = TC_CART_WASM;
    CHECK_EQ(tc_store_fits(&e, why, sizeof why), TC_LAUNCH_NO_RUNTIME);
    e.type = TC_CART_LUA;
    e.flags = TC_CART_FLAG_BLOBS;
    e.raw_len = 1100u << 10;
    e.file_len = 300u << 10;
    CHECK_EQ(tc_store_fits(&e, why, sizeof why), TC_LAUNCH_NO_ROOM);
    select_board(TB_LS027B7DH01);
    CHECK_EQ(tc_store_fits(&e, why, sizeof why), 0);
}

static int install(const char *name) {
    char path[96];
    snprintf(path, sizeof path, "build/launch/%s.t9", name);
    uint32_t n;
    uint8_t *cart = slurp(path, &n);
    int r = tc_cart_install(cart, n);
    free(cart);
    return r;
}

static void test_install_limits(void) {
    select_board(TB_SMALL);
    CHECK_EQ(install("blob_1100k"), TC_INSTALL_TOO_BIG);
    CHECK_EQ(install("pool_100k"), TC_INSTALL_TOO_BIG);
    CHECK(tc_store_room() <= 2u << 20);
    select_board(TB_LS027B7DH01);
    CHECK_EQ(install("blob_1100k"), TC_INSTALL_PUT_FAILED);      /* All size checks pass. The failure comes from the test host's put. */
    CHECK_EQ(install("pool_100k"), TC_INSTALL_PUT_FAILED);
    CHECK(tc_store_room() <= 7u << 20);
}

void test_board_carts(void) {
    test_cart_needs();
    test_start_screen();
    test_store_fits();
    test_install_limits();
}
