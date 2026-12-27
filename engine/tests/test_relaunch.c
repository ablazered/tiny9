#include <malloc.h>
#include <stdlib.h>
#include "run_host.h"

static uint8_t *cart[2];
static uint32_t cart_len[2];
static int armed, next_cart, exits;
static uint32_t clock_ms;

static void launch_next(void) {
    next_cart ^= 1;
    CHECK_EQ(tc_cart_launch(cart[next_cart], cart_len[next_cart]), 0);
}

void tc_host_exit_to_shell(void) {
    if (!armed) return;
    exits++;
    launch_next();
}

static void frames(int n) { while (n-- > 0) tc_advance(clock_ms += 17); }
static void tap(uint32_t mask) { tc_set_buttons(mask); frames(1); tc_set_buttons(0); frames(1); }

static void menu_to(int downs) {
    tc_host_menu_request();
    frames(1);
    for (int i = 0; i < downs; i++) tap(TC_BTN_DOWN);
    tap(TC_BTN_A);
}

static void leave(int how, int bare) {            /* bare: the emulator is started with no game, and the menu has only To menu, Settings and About */
    switch (how) {
    case 0: tc_request_exit(); frames(1); break;
    case 1: menu_to(bare ? 0 : 2); break;
    case 2: tc_run_abort("test", "boom"); frames(2); tap(TC_BTN_B); break;
    case 3: menu_to(1); frames(2); tc_request_exit(); frames(1); break;
    }
}

static size_t heap_in_use(void) { return mallinfo2().uordblks; }

static void test_cycles(void) {
    size_t warm = 0;
    armed = 1;
    next_cart = 1;
    launch_next();
    for (int i = 0; i < 1000; i++) {
        const char *id = next_cart ? "cartprog" : "starter-lua";
        frames(3);
        CHECK(tc_run_error() == NULL);
        CHECK(tc_frame() > 0);
        CHECK(strcmp(tc_program_id(), id) == 0);
        int before = exits;
        leave(i % 4, next_cart);
        CHECK_EQ(exits, before + 1);
        if (i == 399) warm = heap_in_use();       /* the Lua heap settles only after a few hundred cycles */
    }
    long grew = (long)heap_in_use() - (long)warm;
    printf("relaunch: 1000 cycles, %d exits, heap %+ld bytes after the 400th\n", exits, grew);
    CHECK(grew > -4096 && grew < 4096);
    armed = 0;
    tc_set_buttons(0);
    frames(2);
}

static void test_program_exit(void) {
    uint32_t n;
    uint8_t *w = slurp("build/launch/exit_prog.wasm", &n);
    static const char lua[] = "function _init() end function _update() exit() end function _draw() end";
    static const char crash[] = "function _update( end";            /* must fail to load: a fault inside a frame only skips the frame and does not stop the program */
    armed = 1;
    int before = exits;
    CHECK_EQ(tc_run_lua(lua, sizeof lua - 1), 0);
    frames(1);
    CHECK_EQ(exits, before + 1);
    CHECK_EQ(tc_run_wasm(w, n), 0);
    frames(1);
    CHECK_EQ(exits, before + 1);
    frames(1);
    CHECK_EQ(exits, before + 2);
    CHECK(tc_run_lua(crash, sizeof crash - 1) != 0);
    frames(3);
    CHECK(tc_run_error() != NULL);
    CHECK_EQ(exits, before + 2);
    tap(TC_BTN_A);
    CHECK_EQ(exits, before + 3);
    armed = 0;
    free(w);
}

void test_relaunch(void) {
    cart[0] = slurp("build/launch/prog_lua.t9", &cart_len[0]);
    cart[1] = slurp("build/launch/prog_wasm.t9", &cart_len[1]);
    tc_set_scale(1);
    test_program_exit();
    test_cycles();
    free(cart[0]);
    free(cart[1]);
}
