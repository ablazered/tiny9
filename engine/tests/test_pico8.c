#define _POSIX_C_SOURCE 200809L
#include <string.h>
#include "run_host.h"

static uint32_t clk = 1000000;

static void tick(uint32_t mask) { tc_set_buttons(mask); clk += 34; tc_advance(clk); }
static void tap(uint32_t mask) { tick(mask); tick(0); tick(0); }

static void absent_names(void) {
    run("function _update()\n"
        " for i = 1, 3 do\n"
        "  peek(0) poke(0, 1) peek2(0) poke2(0, 1) peek4(0) poke4(0, 1) memcpy(0, 0, 1) memset(0, 0, 1) reload(0, 0, 1) cstore(0, 0, 1)\n"
        "  save('x') folder() ls() info() resume() serial(0, 0, 1) load('x') trace('x')\n"
        " end\nend\nfunction _draw() end");
    step(0, 4);
}

static void include_line(void) { run("#include other.lua\nfunction _update() dset(0, 7) end function _draw() end"); step(0, 2); }

static void absent_syntax(void) {
    run("function _update() local a, b, c = @0x6000, %0x6000, $0x6000 dset(0, (a or 0) + (b or 0) + (c or 0) + 7) end function _draw() end");
    step(0, 3);
}

static void absent_options(void) {
    run("function _update()\n"
        " for i = 1, 3 do\n"
        "  pal(1, 2, 1) pal(1, 2, 2) extcmd('screen') extcmd('rec') printh('x', 'file.txt') sfx(3) stat(46) stat(80) stat(30)\n"
        "  print('\\^x5 a') print('\\^o801b') print('\\^w c') print('\\^1d') print('\\ve') menuitem(9, 'x', print)\n"
        " end\nend\nfunction _draw() end");
    step(0, 4);
}

static void loop_frames(void) {
    run("n = 0\nwhile true do\n n += 1\n dset(0, n)\n cls(0) print(n, 0, 0, 7)\n flip()\nend\n");
    step(0, 6);
    CHECK(tc_run_error() == NULL);
    CHECK(slot(0) >= 5);
    run("::top:: dset(0, (dget(0) or 0) + 1) flip() goto top");
    step(0, 5);
    CHECK(slot(0) >= 4);
    run("for i = 1, 3 do dset(0, i) flip() end dset(1, 9)\nfunction _update() end");
    step(0, 8);
    CHECK_EQ((int)slot(0), 3); CHECK_EQ((int)slot(1), 9);
    run("function _update() flip() dset(0, 5) end function _draw() flip() end");
    step(0, 3);
    CHECK_EQ((int)slot(0), 5);
    run("function f() flip() end n = 0 while true do n += 1 dset(0, n) f() end");
    step(0, 5);
    CHECK(slot(0) >= 3);
}

static void loop_error(void) {
    run("n = 0 while true do n += 1 if n == 3 then error('loop broke') end dset(0, n) flip() end");
    step(0, 8);
}

static void loop_time(void) {
    CHECK(tc_run_lua("while true do end", 17) != 0);
}

static void stop_case(void) {
    run("function _update() n = (n or 0) + 1 dset(0, n) if n == 3 then stop('bye') end end function _draw() end");
    step(0, 3);
    for (int i = 0; i < 10; i++) tick(0);
}

static void restart_and_stop(void) {
    run("function _init() dset(40, dget(40) + 1) end function _update() if dget(40) < 3 then run() end end function _draw() end");
    step(0, 2); step(0, 1); step(0, 1);
    for (int i = 0; i < 20; i++) tick(0);
    CHECK_EQ((int)slot(40), 3);
    run("function _update() if not done then done = true reset() camera(5, 5) end n = (n or 0) + 1 dset(0, n) if n == 2 then extcmd('pause') end end function _draw() end");
    for (int i = 0; i < 6; i++) tick(0);
    uint32_t fr = tc_frame();
    for (int i = 0; i < 6; i++) tick(0);
    CHECK_EQ(tc_frame(), fr);
    CHECK_EQ((int)slot(0), 2);
}

static void menu_lines(void) {
    run("function _init()\n"
        " dset(1, 0) dset(3, 0) dset(5, 0)\n"
        " menuitem(1, 'first', function(b) dset(1, dget(1) + 1) dset(2, b) end)\n"
        " menuitem(2, 'second', function(b) dset(3, dget(3) + 1) dset(4, b) return true end)\n"
        " menuitem(3 | 0x300, 'masked', function(b) dset(5, dget(5) + 1) end)\n"
        "end\nfunction _update() end\nfunction _draw() end");
    for (int i = 0; i < 4; i++) tick(0);
    tc_host_menu_request(); tick(0);
    for (int i = 0; i < 6; i++) tap(TC_BTN_DOWN);
    tap(TC_BTN_A);
    CHECK_EQ((int)slot(1), 1); CHECK_EQ((int)slot(2), 16);
    uint32_t fr = tc_frame();
    tick(0); tick(0); tick(0);
    CHECK(tc_frame() > fr);
    tc_host_menu_request(); tick(0);
    for (int i = 0; i < 7; i++) tap(TC_BTN_DOWN);
    tap(TC_BTN_LEFT);
    CHECK_EQ((int)slot(3), 1); CHECK_EQ((int)slot(4), 1);
    fr = tc_frame();
    tick(0); tick(0); tick(0);
    CHECK_EQ(tc_frame(), fr);
    tap(TC_BTN_RIGHT);
    CHECK_EQ((int)slot(3), 2); CHECK_EQ((int)slot(4), 2);
    tap(TC_BTN_DOWN);
    tap(TC_BTN_LEFT); tap(TC_BTN_RIGHT);
    CHECK_EQ((int)slot(5), 0);
    tap(TC_BTN_A);
    CHECK_EQ((int)slot(5), 1);
    run("function _init() menuitem(1, 'x', function() end) end function _update() end function _draw() end");
    for (int i = 0; i < 4; i++) tick(0);
    run("function _update() end function _draw() end");
    for (int i = 0; i < 4; i++) tick(0);
    tc_host_menu_request(); tick(0);
    for (int i = 0; i < 6; i++) tap(TC_BTN_DOWN);
    tap(TC_BTN_A);
    fr = tc_frame();
    for (int i = 0; i < 3; i++) tick(0);
    CHECK(tc_frame() > fr);
}

void test_pico8(void) {
    static const char *const gone[] = {"peek", "poke", "peek2", "poke2", "peek4", "poke4", "memcpy", "memset", "reload", "cstore", "save", "folder", "ls", "info", "resume", "serial", "load", "trace"};
    capture(absent_names);
    CHECK(tc_run_error() == NULL);
    for (size_t i = 0; i < sizeof gone / sizeof gone[0]; i++) {
        char key[40];
        snprintf(key, sizeof key, "[tiny9] %s() is not available on Tiny9", gone[i]);
        CHECK_EQ(occurrences(key), 1);
        if (occurrences(key) != 1) printf("  %s\n", key);
    }
    capture(include_line);
    CHECK_EQ(occurrences("#include has nothing to include"), 1);
    CHECK_EQ((int)slot(0), 7);
    capture(absent_syntax);
    CHECK_EQ(occurrences("peek() is not available"), 1); CHECK_EQ(occurrences("peek2() is not available"), 1); CHECK_EQ(occurrences("peek4() is not available"), 1);
    CHECK_EQ((int)slot(0), 7);
    capture(absent_options);
    CHECK(tc_run_error() == NULL);
    static const char *const once[] = {"pal(c0, c1, 1): there is no display palette", "pal(c0, c1, 2): there is no secondary palette", "extcmd(\"screen\") is not available",
        "extcmd(\"rec\") is not available", "printh(s, file, ...): there are no files", "sfx(n) has no sound bank", "stat(16..26, 46..56): there is no sfx bank",
        "stat(80..95): Tiny9 has no real-time clock", "no mouse on Tiny9", "print(\"\\^x\"): this P8SCII code does not exist", "print(\"\\^o\")", "print(\"\\^w\")",
        "print(\"\\^1\")", "print(\"\\v\")", "menuitem(i, label, f): i is 1..8"};
    for (size_t i = 0; i < sizeof once / sizeof once[0]; i++) {
        CHECK_EQ(occurrences(once[i]), 1);
        if (occurrences(once[i]) != 1) printf("  %s: %d\n", once[i], occurrences(once[i]));
    }
    CHECK(!strstr(console, "error in"));
    loop_frames();
    capture(loop_error);
    CHECK_EQ(occurrences("error in _draw, frame skipped: prog:1: loop broke"), 1);
    CHECK_EQ((int)slot(0), 2);
    CHECK(tc_run_error() == NULL);
    loop_time();
    capture(stop_case);
    CHECK_EQ((int)slot(0), 3);
    CHECK_EQ(occurrences("stop: bye"), 1);
    restart_and_stop();
    menu_lines();
    CHECK(tc_run_error() == NULL);
    printf("test_pico8: absent commands, flip loops, run/stop/extcmd, menuitem\n");
}
