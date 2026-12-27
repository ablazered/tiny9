#include <stdio.h>
#include <stdlib.h>
#include "run_host.h"
#include "store.h"
#include "boards.h"


static int phys_bit(int x, int y) { return (tc_screen()[y * tc_phys_stride() + (x >> 3)] >> (7 - (x & 7))) & 1; }

static long phys_ink(void) {
    long n = 0;
    for (int y = 0; y < tc_phys_h(); y++)
        for (int x = 0; x < tc_phys_w(); x++) n += phys_bit(x, y);
    return n;
}

static void select_board(int i) { CHECK_EQ(tb_use(i), 0); }

static void test_fit_math(void) {
    static const struct { int pw, ph, w, h, k; } t[] = {
        { 400, 240, 128, 128, 1 }, { 400, 240, 160, 144, 1 }, { 400, 240, 200, 120, 2 }, { 128, 64, 128, 64, 1 },
        { 400, 240, 400, 240, 1 }, { 240, 240, 400, 240, 0 }, { 400, 240, 100, 60, 4 }, { 400, 240, 1, 1, 240 },
        { 400, 240, 133, 80, 3 },  { 400, 240, 0, 5, 0 },     { 128, 64, 129, 10, 0 },   { 400, 240, 401, 1, 0 },
        { 400, 240, 120, 120, 2 }, { 240, 240, 120, 120, 2 }, { 240, 240, 128, 128, 1 }, { 128, 64, 64, 32, 2 },
        { 128, 64, 128, 65, 0 },   { 400, 240, 64, 240, 1 },  { 400, 240, 200, 241, 0 }, { 128, 64, 42, 21, 3 },
    };
    for (size_t i = 0; i < sizeof t / sizeof t[0]; i++) {
        CHECK_EQ(tc_fit_scale(t[i].pw, t[i].ph, t[i].w, t[i].h), t[i].k);
        if (t[i].k) {
            CHECK(t[i].w * t[i].k <= t[i].pw && t[i].h * t[i].k <= t[i].ph);
            CHECK(t[i].w * (t[i].k + 1) > t[i].pw || t[i].h * (t[i].k + 1) > t[i].ph);
        }
    }
}

static void check_fit(int board, int w, int h, int k, int ox, int oy) {
    select_board(board);
    CHECK_EQ(tc_set_screen(w, h), 0);
    CHECK_EQ(tc_scale(), k);
    CHECK_EQ(tc_width(), w);
    CHECK_EQ(tc_height(), h);
    tc_cls(0);
    tc_color(1);
    tc_pset(0, 0, 1); tc_pset(w - 1, 0, 1); tc_pset(0, h - 1, 1); tc_pset(w - 1, h - 1, 1);
    tc_present((uint8_t *)tc_screen());
    long expect = 4L * k * k;
    CHECK_EQ(phys_ink(), expect);
    CHECK_EQ(phys_bit(ox, oy), 1);
    CHECK_EQ(phys_bit(ox + k - 1, oy + k - 1), 1);
    CHECK_EQ(phys_bit(ox + (w - 1) * k, oy + (h - 1) * k), 1);
    CHECK_EQ(phys_bit(ox + w * k - 1, oy + h * k - 1), 1);
    CHECK_EQ(phys_bit(ox - 1, oy), 0);
    CHECK_EQ(phys_bit(ox, oy - 1), 0);
    if (ox + w * k < tc_phys_w()) CHECK_EQ(phys_bit(ox + w * k, oy), 0);
    if (oy + h * k < tc_phys_h()) CHECK_EQ(phys_bit(ox, oy + h * k), 0);
}

static void test_present_fit(void) {
    check_fit(TB_LS027B7DH01, 128, 128, 1, 136, 56);
    check_fit(TB_LS027B7DH01, 160, 144, 1, 120, 48);
    check_fit(TB_LS027B7DH01, 200, 120, 2, 0, 0);
    check_fit(TB_LS027B7DH01, 400, 240, 1, 0, 0);
    check_fit(TB_LS027B7DH01, 133, 80, 3, 0, 0);
    check_fit(TB_LCD, 120, 120, 2, 0, 0);
    check_fit(TB_LCD, 100, 100, 2, 20, 20);
    check_fit(TB_LCD, 128, 128, 1, 56, 56);
    check_fit(TB_SMALL, 128, 64, 1, 0, 0);
    check_fit(TB_SMALL, 64, 32, 2, 0, 0);
    check_fit(TB_SMALL, 50, 30, 2, 14, 2);
    check_fit(TB_SMALL, 128, 50, 1, 0, 7);
    select_board(TB_LCD);
    CHECK_EQ(tc_phys_stride(), 30);
    CHECK_EQ(tc_phys_bytes(), 30 * 240);
    select_board(TB_SMALL);
    CHECK_EQ(tc_phys_stride(), 16);
    CHECK_EQ(tc_phys_bytes(), 16 * 64);
    select_board(TB_LS027B7DH01);
    CHECK_EQ(tc_phys_bytes(), tc_phys_bytes());
}

static void test_screen_refused(void) {
    select_board(TB_LCD);
    tc_set_screen(100, 100);
    tc_color(1);
    tc_pset(5, 5, 1);
    CHECK_EQ(tc_set_screen(400, 240), -1);
    CHECK_EQ(tc_set_screen(241, 10), -1);
    CHECK_EQ(tc_set_screen(0, 10), -1);
    CHECK_EQ(tc_width(), 100);
    CHECK_EQ(tc_pget(5, 5), 1);
    select_board(TB_SMALL);
    CHECK_EQ(tc_set_scale(2), 0);
    CHECK_EQ(tc_width(), 64);
    CHECK_EQ(tc_height(), 32);
    CHECK_EQ(tc_scale(), 2);
    CHECK_EQ(tc_set_scale(5), -1);
    select_board(TB_LCD);
    CHECK_EQ(tc_width(), 240);
    select_board(TB_LS027B7DH01);
}

static const char *const ok_prog = "function _init() end function _update() end function _draw() end";

static void test_lua_screen(void) {
    select_board(TB_LS027B7DH01);
    CHECK(!lua_fails("function _init() assert(screen(128, 128) == 0 and width() == 128 and height() == 128 and SCREEN_W == 128 and SCREEN_H == 128) end"
                     " function _update() end function _draw() end"));
    CHECK(!lua_fails("function _init() assert(width() == 400 and SCREEN_W == 400 and SCREEN_H == 240) end function _update() end function _draw() end"));
    select_board(TB_LCD);
    CHECK(!lua_fails("function _init() assert(width() == 240 and height() == 240 and SCREEN_W == 240 and SCREEN_H == 240) end function _update() end function _draw() end"));
    CHECK(lua_fails("function _init() screen(400, 240) end function _update() end function _draw() end"));
    CHECK(error_has("does not fit this display (240 x 240"));
    CHECK(!lua_fails("function _init() screen(128, 128) end function _update() end function _draw() end"));
    select_board(TB_SMALL);
    CHECK(!lua_fails(ok_prog));
    CHECK(lua_fails("function _init() screen(128, 128) end function _update() end function _draw() end"));
    select_board(TB_LS027B7DH01);
}

static void test_screen_border(void) {
    select_board(TB_LS027B7DH01);
    CHECK(!lua_fails("function _init() assert(screen(300, 200, 7) == 0 and screen(300, 200, 0) == 0 and screen(300, 200, 0x5A5A) == 0 and screen(300, 200) == 0) end"
                     " function _update() end function _draw() end"));
    CHECK(lua_fails("function _init() screen(300, 200, 70000) end function _update() end function _draw() end"));
    CHECK(error_has("border"));
    CHECK(lua_fails("function _init() screen(300, 200, -1) end function _update() end function _draw() end"));
    static const char white[] = "function _init() screen(300, 200, 7) end function _update() end function _draw() cls(0) end";
    CHECK_EQ(tc_run_lua(white, sizeof white - 1), 0);
    tc_advance(0);
    CHECK_EQ(phys_bit(0, 0), 1);
    CHECK_EQ(phys_bit(50, 20), 0);
    CHECK_EQ(phys_ink(), 400L * 240 - 300 * 200);
    static const char pat[] = "function _init() screen(300, 200, 0xAAAA) end function _update() end function _draw() cls(0) end";
    CHECK_EQ(tc_run_lua(pat, sizeof pat - 1), 0);
    tc_advance(0);
    CHECK_EQ(phys_ink(), (400L * 240 - 300 * 200) / 2);     /* A 1 bit in the fillp pattern is paper. */
    static const char gray[] = "function _init() screen(300, 200, 5) end function _update() end function _draw() cls(0) end";
    CHECK_EQ(tc_run_lua(gray, sizeof gray - 1), 0);
    tc_advance(0);
    CHECK(phys_ink() > 0 && phys_ink() < 400L * 240 - 300 * 200);
    CHECK_EQ(tc_run_lua(ok_prog, strlen(ok_prog)), 0);
    tc_advance(0);
    CHECK_EQ(phys_ink(), 0L);
    uint32_t n;
    uint8_t *wasm = slurp("build/launch/screen_border_prog.wasm", &n);
    CHECK_EQ(tc_run_wasm(wasm, n), 0);
    tc_advance(0);
    CHECK_EQ(tc_width(), 300);
    CHECK_EQ(phys_ink(), 400L * 240 - 300 * 200);
    free(wasm);
}

static void test_screen_per_program(void) {
    static const char first[] = "function _init() screen(128, 128) end function _update() end function _draw() end";
    static const char next[] = "function _init() assert(width() == 400 and height() == 240) end function _update() end function _draw() end";
    select_board(TB_LS027B7DH01);
    CHECK_EQ(tc_run_lua(first, sizeof first - 1), 0);
    CHECK_EQ(tc_width(), 128);
    CHECK_EQ(tc_run_lua(next, sizeof next - 1), 0);
    tc_advance(0);
    CHECK(tc_run_error() == NULL);
    CHECK_EQ(tc_width(), 400);
}

static void test_limits(void) {
    static const char *const heap1m = "function _init() local s = string.rep('x', 524288) end function _update() end function _draw() end";
    static const char *const heap5m = "function _init() local s = string.rep('x', 5 * 1048576) end function _update() end function _draw() end";
    select_board(TB_LS027B7DH01);
    CHECK_EQ(tc_lua_mem_cap, tc_board_now()->heap);
    CHECK(!lua_fails(heap1m));
    CHECK(lua_fails(heap5m));
    select_board(TB_SMALL);
    CHECK_EQ(tc_lua_mem_cap, 224u << 10);
    CHECK(!lua_fails(ok_prog));
    CHECK(lua_fails(heap1m));
    CHECK(error_has("not enough memory"));
    select_board(TB_LS027B7DH01);
    CHECK_EQ(tc_lua_mem_cap, tc_board_now()->heap);
    CHECK_EQ(tc_save_size(), 64 * 1024);
    select_board(TB_SMALL);
    CHECK_EQ(tc_save_size(), 4096);
    uint8_t b[16] = {1};
    CHECK_EQ(tc_save_put(4096 - 16, b, 16), 0);
    CHECK_EQ(tc_save_put(4096 - 15, b, 16), -1);
    CHECK_EQ(tc_save_get(4090, b, 7), -1);
    select_board(TB_LCD);
    CHECK_EQ(tc_save_put(65536 - 16, b, 16), 0);
    CHECK_EQ(tc_save_put(65536 - 15, b, 16), -1);
    select_board(TB_LS027B7DH01);
}

static void test_memory_maps(void) {
    for (int i = 0; i < TC_CATALOG_COUNT; i++) {
        const tc_board *b = &tc_catalog[i];
        CHECK(!tc_board_why_not(b));
        CHECK(b->w % 8 == 0);
        CHECK(b->save >= 1024 && b->save <= TC_BOARD_MAX_SAVE);
        if (b->wasm) CHECK(b->heap >= 1u << 20);
        if (b->modem) CHECK(b->pool + b->file_max >= 459u * 1024);   /* The receiver's workspace overlaps the pool and file areas. */
    }
    CHECK_EQ(tb_find("nope"), -1);
    CHECK_EQ(tb_select(TB_COUNT), -1);
    CHECK_EQ(tb_select(-1), -1);
    tc_board big = *tb(TB_LS027B7DH01);
    big.w = 0;
    CHECK(tc_board_why_not(&big) != NULL);
    big.w = 640;
    big.h = 480;
    big.panel_frame_bytes = (uint32_t)big.panel_row_bytes * big.h;
    CHECK(tc_board_why_not(&big) == NULL);
    CHECK_EQ(tc_board_set(&big), -1);
    CHECK_EQ(tc_board_set(NULL), -1);
    big = *tb(TB_LS027B7DH01);
    big.pool = TC_BOARD_MAX_POOL + 16;
    CHECK_EQ(tc_board_set(&big), -1);
    CHECK(tb_find(tc_board_now()->id) >= 0);
}

static void p_none(void) {}
static const tc_program idle = { p_none, p_none, p_none };

static void test_menu(void) {
    for (int i = 0; i < TB_COUNT; i++) {
        select_board(i);
        tc_run(&idle);
        uint32_t now = 1000;
        tc_advance(now);
        tc_host_menu_request();
        CHECK_EQ(tc_advance(now += 20), 1);
        long ink = phys_ink();
        CHECK(ink > 200);
        CHECK_EQ(phys_bit(tc_phys_w() / 2, 0), i == TB_SMALL ? 1 : 0);
        CHECK_EQ(phys_bit(tc_phys_w() / 2, tc_phys_h() - 1), i == TB_SMALL ? 1 : 0);
        tc_host_menu_request();
        tc_advance(now += 20);
        tc_set_buttons(0);
        tc_advance(now += 20);
        tc_advance(now += 20);
    }
    select_board(TB_LS027B7DH01);
}

void test_board(void) {
    test_fit_math();
    test_present_fit();
    test_screen_refused();
    test_lua_screen();
    test_screen_border();
    test_screen_per_program();
    test_limits();
    test_board_carts();
    test_memory_maps();
    test_menu();
    select_board(TB_LS027B7DH01);
    tc_set_scale(1);
    printf("test_board: %d boards of the catalog, fit math, present with borders, limits, cart requirements checked\n", (int)TC_CATALOG_COUNT);
}
