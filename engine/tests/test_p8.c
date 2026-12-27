#define _POSIX_C_SOURCE 200809L
#include <stdlib.h>
#include <unistd.h>
#include "run_host.h"
#include "lua_p8.h"
void p8_reset(void);
void p8_note(const char *key, const char *msg);
#include "stack_mark.h"

static uint32_t now;

float slot(int i) { float v = 0; tc_save_get(4 * i, &v, 4); return v; }

void release(void) {
    static const char blank[] = "function _draw() end";
    tc_set_scale(1);
    CHECK_EQ(tc_run_lua(blank, sizeof blank - 1), 0);
    tc_set_buttons(0);
    tc_advance(1000);
}

void run(const char *src) {
    release();
    CHECK_EQ(tc_run_lua(src, (uint32_t)strlen(src)), 0);
    if (tc_run_error()) printf("  error: %s\n", tc_run_error());
    now = 0;
}

int step(uint32_t mask, uint32_t target) {
    int peak = 0;
    static int16_t buf[1024];
    while (tc_frame() < target) {
        tc_set_buttons(mask);
        now += 34;
        tc_advance(now);
        tc_audio_render(buf, 735);
        for (int i = 0; i < 735; i++) peak = peak > abs(buf[i]) ? peak : abs(buf[i]);
    }
    return peak;
}

static long ink_in(int x0, int y0, int x1, int y1) {
    long n = 0;
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) n += tc_pget(x, y);
    return n;
}

char console[8192];
void capture(void (*f)(void)) {
    fflush(stdout);
    int saved = dup(1);
    FILE *tmp = tmpfile();
    dup2(fileno(tmp), 1);
    f();
    fflush(stdout);
    dup2(saved, 1);
    close(saved);
    rewind(tmp);
    size_t n = fread(console, 1, sizeof console - 1, tmp);
    console[n] = 0;
    fclose(tmp);
}

int occurrences(const char *needle) {
    int n = 0;
    for (const char *p = console; (p = strstr(p, needle)); p += strlen(needle)) n++;
    return n;
}

static const char *checks_src;
static char failure[400];
static int checks;

static void run_checks(void) {
    release();
    CHECK_EQ(tc_run_lua(checks_src, (uint32_t)strlen(checks_src)), 0);
    snprintf(failure, sizeof failure, "%s", tc_run_error() ? tc_run_error() : "");
    float v = slot(0);
    checks = v == v && v < 1e6f ? (int)v : -1;
}

static void test_input(void) {
    static const char counter[] =
        "local acc, n = {}, 0\n"
        "function %s()\n  local i, s = n, flr(n / 20)\n  n += 1\n  acc[s] = (acc[s] or 0) + (btnp(1) and 2 ^ (i %% 20) or 0)\n  dset(s, acc[s])\nend\n"
        "function _draw() end\n";
    char src[400];
    snprintf(src, sizeof src, counter, "_update");
    run(src);
    CHECK_EQ(tc_fps(), 30);
    step(TC_BTN_RIGHT, 40);
    CHECK_EQ((long)slot(0), 1 + 32768 + 524288);
    CHECK_EQ((long)slot(1), 8 + 128 + 2048 + 32768 + 524288);
    snprintf(src, sizeof src, counter, "_update60");
    run(src);
    CHECK_EQ(tc_fps(), 60);
    step(TC_BTN_RIGHT, 50);
    CHECK_EQ((long)slot(0), 1);
    CHECK_EQ((long)slot(1), 1024 + 262144);
    CHECK_EQ((long)slot(2), 64);
    run("function _update() local b = btn() dset(0, b) dset(1, btn(4) and 1 or 0) dset(2, btn(5) and 1 or 0) dset(3, btn(6) and 1 or 0) dset(4, btn(7) and 1 or 0)"
        " dset(5, btn(8) and 1 or 0) dset(6, btn(9) and 1 or 0) dset(7, btn(10) and 1 or 0) end function _draw() end");
    step(TC_BTN_LEFT | TC_BTN_A | TC_BTN_START, 3);
    CHECK_EQ((int)slot(0), 1 + 16 + 256);
    CHECK_EQ((int)slot(1), 1); CHECK_EQ((int)slot(2), 0); CHECK_EQ((int)slot(3), 0); CHECK_EQ((int)slot(4), 0);
    CHECK_EQ((int)slot(5), 1); CHECK_EQ((int)slot(6), 0); CHECK_EQ((int)slot(7), 0);
    step(TC_BTN_B | TC_BTN_SELECT, 6);
    CHECK_EQ((int)slot(0), 32 + 512);
    step(TC_BTN_X | TC_BTN_Y, 9);
    CHECK_EQ((int)slot(0), 64 + 128); CHECK_EQ((int)slot(3), 1); CHECK_EQ((int)slot(4), 1);
}

static void test_used(void) {
    run("function _update() local b = btn() btnp(4) end function _draw() end");
    step(0, 3);
    CHECK_EQ(tc_input_used(), TC_BTN_A);
    run("function _update() if btn(6) then end end function _draw() end");
    step(0, 3);
    CHECK_EQ(tc_input_used(), TC_BTN_X);
    run("function _update() btnp(7) end function _draw() end");
    step(0, 3);
    CHECK_EQ(tc_input_used(), TC_BTN_Y);
    run("function _update() btn(BTN_START) btn(BTN_SELECT) btn(BTN_X) end function _draw() end");
    step(0, 3);
    CHECK_EQ(tc_input_used(), TC_BTN_START | TC_BTN_SELECT | TC_BTN_X);
    run("function _update() btnp(BTN_X, -1) btnp(BTN_B, 5, 2) btnr(BTN_START) end function _draw() end");
    step(0, 3);
    CHECK_EQ(tc_input_used(), TC_BTN_X | TC_BTN_B | TC_BTN_START);
    run("function _update() save_put(0, btn(BTN_Y) and 'y' or 'n') end function _draw() end");
    step(TC_BTN_Y, 3);
    uint8_t got = 0;
    tc_save_get(0, &got, 1);
    CHECK_EQ(got, 'y'); CHECK_EQ(tc_input_used(), TC_BTN_Y);
    run("function _update() dset(0, BTN_X) dset(1, BTN_Y) dset(2, BTN_START) dset(3, BTN_SELECT) end function _draw() end");
    step(0, 3);
    CHECK_EQ((int)slot(0), 6); CHECK_EQ((int)slot(1), 7); CHECK_EQ((int)slot(2), 8); CHECK_EQ((int)slot(3), 9);
}

static void test_time_and_fps(void) {
    run("function _update() dset(0, time()) dset(1, t()) dset(2, os.clock()) end function _draw() end");
    CHECK_EQ(tc_fps(), 30);
    step(0, 10);
    float a = slot(0);
    step(0, 11);
    CHECK(slot(0) - a > 0.0332f && slot(0) - a < 0.0335f);
    CHECK(slot(1) == slot(0) && slot(2) == slot(0));
    run("function _update60() end function _draw() end");
    CHECK_EQ(tc_fps(), 60);
}

static void tolerant_frames(void) {
    run("n = 0\n"
        "function _update()\n  n += 1\n  dset(0, n)\n  peek(1)\n  nosuch(2)\n  nosuch(3)\n  if n == 2 then local z = {} + 1 end\n  dset(1, n)\nend\n"
        "function _draw() cls(0) end\n");
    step(0, 2);
    CHECK_EQ((int)slot(0), 2);
    CHECK_EQ((int)slot(1), 1);
    int seen = 0;
    for (uint32_t f = 3; f < 24; f++) { step(0, f); seen += ink_in(tc_width() - 9, 1, tc_width() - 2, 8) > 0; }
    CHECK(seen > 0 && seen < 21);
    CHECK_EQ((int)slot(0), 23);
    CHECK_EQ((int)slot(1), 23);
    CHECK(tc_run_error() == NULL);
}

static void init_and_draw_errors(void) {
    run("function _init() error('init failed') end function _update() dset(0, 7) end function _draw() error('draw failed') end");
    step(0, 3);
}

static void alternating_errors(void) {
    run("function _update() local a = {} + 1 end function _draw() local b = {} - 1 end");
    step(0, 40);
}

static void nil_arith_frames(void) {
    run("function _update()\n  local a\n  dset(0, a + 1) dset(1, a * 5) dset(2, -a) dset(3, (a < 3) and 1 or 0) dset(4, (a <= -1) and 1 or 0)\n"
        "  dset(5, (5 > a) and 1 or 0) dset(6, (a >= 0) and 1 or 0) dset(7, #(\"x\" .. a)) dset(8, a ^ 2 + a // 2 + a % 3 + a / 4 + 7)\n"
        "  dset(9, #(a .. a) + (a - 2) + (2 - a) + (a < a and 100 or 0))\n"
        "  local b\n  dset(10, b + 2)\nend\nfunction _draw() end\n");
    step(0, 6);
}

static void nil_values_frames(void) {
    run("function _update()\n  dset(0, 1)\n  local t\n  dset(1, t.x + 4)\n  dset(2, 3)\nend\nfunction _draw() end\n");
    step(0, 3);
    run("function _update()\n  local f\n  f()\n  dset(0, 9)\nend\nfunction _draw() end\n");
    step(0, 3);
    run("function _update()\n  local a = {}\n  dset(0, a + nil)\nend\nfunction _draw() end\n");
    step(0, 2);
    run("-- debug: names\nfunction _update()\n  local g\n  g()\n  dset(0, 9)\nend\nfunction _draw() end\n");
    step(0, 3);
}

/* A lazy prelude part that wraps an engine function (fx.lua wraps fx_clear) must not count as the program replacing that function. */
static void part_wrap_frames(void) {
    run("function _init() jingle(\"lose\") transition(\"fade\", 4) end\nfunction _update() end\nfunction _draw() cls(0) end\n");
    step(0, 5);
}
static void own_fx_clear_frames(void) {
    run("function fx_clear() end\nfunction _init() jingle(\"lose\") end\nfunction _update() end\nfunction _draw() cls(0) end\n");
    step(0, 5);
}
static void test_part_wrap(void) {
    capture(part_wrap_frames);
    CHECK(strstr(console, "replaced fx_clear") == NULL);
    capture(own_fx_clear_frames);
    CHECK_EQ(occurrences("replaced fx_clear"), 1);
}

static void test_nil_as_zero(void) {
    capture(nil_arith_frames);
    CHECK_EQ((int)slot(0), 1); CHECK_EQ((int)slot(1), 0); CHECK_EQ((int)slot(2), 0); CHECK_EQ((int)slot(3), 1); CHECK_EQ((int)slot(4), 0);
    CHECK_EQ((int)slot(5), 1); CHECK_EQ((int)slot(6), 1); CHECK_EQ((int)slot(7), 4);
    CHECK_EQ((int)slot(8), 7); CHECK_EQ((int)slot(9), 6 - 2 + 2);
    CHECK_EQ((int)slot(10), 2);
    CHECK(strstr(console, "error in") == NULL);
    CHECK_EQ(occurrences("nil used as 0 at line 3"), 1);
    CHECK_EQ(occurrences("nil used as 0 at line 4"), 1);
    CHECK_EQ(occurrences("nil used as \"nil\" at line 4"), 1);
    CHECK_EQ(occurrences("nil used as 0 at line 5"), 1);
    CHECK_EQ(occurrences("nil used as 0 at line 7"), 1);
    CHECK(tc_run_error() == NULL);
    capture(nil_values_frames);
    CHECK_EQ(occurrences("nil indexed (.x): the result is nil at line 4"), 1);
    CHECK_EQ(occurrences("line 3: a local or upvalue is nil; the call is ignored"), 1);
    CHECK_EQ(occurrences("local 'g' is nil; the call is ignored"), 1);
    CHECK_EQ(occurrences("attempt to perform arithmetic on a table value"), 1);
    CHECK_EQ(occurrences("error in"), 1);
}

static void pairs_frames(void) {
    run("local t, s = {4, 8}, 0\nfunction _init()\n  for i, v in all(t) do s += i end\n  for v in all(t) do s += v end\n  dset(0, s)\nend\nfunction _update() end\nfunction _draw() end");
    step(0, 1);
}

static void pictures_frames(void) {
    run("local img = sprite{'##'}\nfunction _init()\n  img.w = 8\n  dset(0, img.w)\n  dset(1, img[1] == nil and 1 or 0)\nend\nfunction _update() end\nfunction _draw() end");
    step(0, 1);
}

static void test_loops_and_pictures(void) {
    capture(pairs_frames);
    CHECK_EQ((int)slot(0), 24);
    CHECK_EQ(occurrences("for i, v in all(t): i is the element at line 3"), 1);
    capture(pictures_frames);
    CHECK_EQ((int)slot(0), 2);
    CHECK_EQ((int)slot(1), 1);
    CHECK_EQ(occurrences("a sprite{} is a picture, not a table: the field write is ignored at line 3"), 1);
    CHECK(tc_run_error() == NULL);
}

static void test_tolerant(void) {
    capture(alternating_errors);
    CHECK_EQ(occurrences("error in _update, frame skipped"), 1);
    CHECK_EQ(occurrences("error in _draw, frame skipped"), 1);

    capture(tolerant_frames);
    CHECK_EQ(occurrences("peek() is not available on Tiny9; there is no PICO-8 memory map"), 1);
    CHECK_EQ(occurrences("nosuch() is not defined; the call is ignored"), 1);
    CHECK_EQ(occurrences("error in _update, frame skipped: prog:8:"), 1);
    CHECK(strstr(console, "line 8: if n == 2 then local z = {} + 1 end"));
    capture(init_and_draw_errors);
    CHECK(strstr(console, "_init stopped: ") && strstr(console, "error in _draw"));
    CHECK_EQ((int)slot(0), 7);
    CHECK(tc_run_error() == NULL);
    CHECK(lua_fails("x = {} + 1 function _draw() end"));
    CHECK(lua_fails("function _draw( end"));
    CHECK(lua_fails("x = 1"));
    CHECK(error_has("_update() and/or _draw()"));
    CHECK(!lua_fails("x = 1 != 2 function _init() end function _update() end function _draw() end"));
    CHECK(!lua_fails("function _init() peek(1) end function _update() end function _draw() end"));
    CHECK(!lua_fails("function _update() peek(1) end function _draw() end"));
    CHECK(!lua_fails("function init() end function update() end function draw() end"));
    CHECK(!lua_fails("function TIC() cls() print('tic') end"));
}

static void repair_frames(void) {
    run("// a JS comment\n# a Python comment\nfunction _update() dset(0, 5) end function _draw() end");
    step(0, 1);
    run("function _update()\n  if btn(0) then dset(0, 1)\n  else if btn(1) then dset(0, 2) end\nend\nfunction _draw() end");
    step(0, 1);
    run("function _update() dset(0, 7) end\nfunction _draw()\n  for i = 1, 2 do\n    cls(0)\n");
    step(0, 1);
    run("function _update() dset(0, 8) end\nfunction _draw()\n  for i = 1, 2) do cls(0) end\nend\n");
    step(0, 1);
    run("local function _update() dset(0, 6) end\nlocal function _draw() end\n");
    step(0, 1);
    run("function _update()\n  local n = 0\n  for i = 1, 3 do\n    if i == 2 then n = n + 10\n    n = n + 1\n  end\n  dset(0, n)\nend\nfunction _draw() cls() end\n");
    step(0, 1);
}

static void test_repair(void) {
    capture(repair_frames);
    CHECK_EQ(occurrences("repaired: `//` and `#` lines are comments"), 1);
    CHECK_EQ(occurrences("repaired: `else if` is `elseif`"), 1);
    CHECK_EQ(occurrences("repaired: missing `end`"), 2);
    CHECK_EQ(occurrences("repaired: an unmatched `)` is dropped"), 1);
    CHECK_EQ(occurrences("repaired: `local function _update/_draw` is global"), 1);
    CHECK_EQ((int)slot(0), 11);
    CHECK(tc_run_error() == NULL);
    CHECK(lua_fails("function _update() if then end function _draw() end"));
    CHECK(error_has("unexpected symbol"));
}

static void test_drawing_words(void) {
    run("function _draw() cls(0) rectfill(0, 0, 10, 10, 7) end");
    step(0, 1);
    CHECK_EQ(tc_pget(10, 10), 1);
    run("function _draw() cls(0) ?\"HI\", 20, 20 end");
    step(0, 1);
    CHECK(ink_in(20, 20, 31, 30) > 10);
    run("function _draw() cls(0) rectfill_wh(0, 0, 11, 11, 7) rectfill_wh(20, 0, 0, 5, 7) rect_wh(30, 0, 4, -1, 7) end");
    step(0, 1);
    CHECK_EQ(tc_pget(10, 10), 1); CHECK_EQ(tc_pget(11, 11), 0);
    CHECK_EQ(ink_in(20, 0, 29, 9), 0); CHECK_EQ(ink_in(30, 0, 40, 9), 0);
}

static void sounds(void) {
    static const char *const calls[] = {"sfx('coin')", "sfx('pickup')", "sfx('jump')", "sfx('hit')", "sfx('hurt')", "sfx('explosion')", "sfx('laser')",
        "sfx('shoot')", "sfx('powerup')", "sfx('blip')", "sfx('select')", "sfx(7)", "sfx(123456)", "sfx{wave='tri', freq=330, ms=80}", "sfx('nosuch')",
        "sfx('swish')", "sfx('launch')", "sfx('eat')", "sfx('drop')", "sfx('score')", "sfx('spawn')", "sfx('engine')"};
    for (size_t i = 0; i < sizeof calls / sizeof calls[0]; i++) {
        char src[200];
        snprintf(src, sizeof src, "function _update() if not done then done = true %s end end function _draw() end", calls[i]);
        run(src);
        CHECK(step(0, 12) > 500);
    }
    run("function _update() if not done then done = true dset(0, sfx_at(3, {wave='tri', freq=330, ms=80})) end end function _draw() end");
    CHECK_EQ(step(0, 2), 0);
    CHECK(step(0, 12) > 500);
    CHECK_EQ((int)slot(0), 0);
    run("function _update() if not done then done = true sfx_at(0, string.pack('<BBHhBBBBBB', 4, 200, 330, 0, 1, 5, 178, 5, 7, 3)) end end function _draw() end");
    CHECK(step(0, 12) > 500);
    run("function _update() if not done then done = true sfx('coin') sfx(-1) end end function _draw() end");
    run("function _init() music('t240 o4 l16 cdefgab>c') end function _update() end function _draw() end");
    CHECK(step(0, 30) > 500);
    run("function _init() music('t120 o4 l4 c', true) end function _update() end function _draw() end");
    CHECK(step(0, 120) > 500);
    run("function _init() music('') end function _update() end function _draw() end");
    CHECK_EQ(step(0, 10), 0);
    run("function _init() music('r1') music(5) end function _update() end function _draw() end");
    CHECK_EQ(step(0, 10), 0);
    run("function _init() music{tempo = 140, loop = true, tracks = {{wave = 'sq50', vol = 0.5, notes = 'o4 l8 cdefg'}, {wave = 'tri', notes = 'o2 l4 c g'}}} end function _update() end function _draw() end");
    CHECK(step(0, 30) > 500);
    run("function _init() music{events = {{at = 0, track = 1, hz = 440, ms = 200, vol = 1}, {at = 100, track = 2, hz = 330, ms = 200}}} end function _update() end function _draw() end");
    CHECK(step(0, 10) > 500);
    run("function _init() music{instruments = {[40] = {wave = 'saw', vol = 0.9}}, events = {{at = 0, track = 1, hz = 440, ms = 200, inst = 40}, {at = 100, track = 1, hz = 220, ms = 100, inst = 1}}} end function _update() end function _draw() end");
    CHECK(step(0, 10) > 500);
    run("function _init() local d = string.pack('<I2BBBBI2', 100, 0, 255, 0, 0, 1760) .. string.pack('<I2BBBBI2', 2000, 16, 0, 0, 0, 0) music{stream = d} end function _update() end function _draw() end");
    CHECK(step(0, 10) > 500);
    run("function _init() music('tracker\\ninst 1 wave=sq50 vol=0.8\\nC-4 01 ... ... | E-4 01 ... ...\\n') end function _update() end function _draw() end");
    CHECK(step(0, 10) > 500);
    run("function _init() music('tracker\\nC-4 300 ... ...\\n') end function _update() end function _draw() end");
    CHECK_EQ(step(0, 10), 0);
    run("function _init() music('c d e', true) end function _update() "
        "if frame() == 2 then music_mute(1) music_vol(-1, 128) music_tempo(180) assert(music_playing() and music_pos() >= 0) music_stop(100) end end function _draw() end");
    step(0, 12);
}

static void test_sound(void) {
    capture(sounds);
    CHECK_EQ(occurrences("sfx(\"nosuch\") is not a preset"), 1);
    CHECK_EQ(occurrences("is not a preset"), 1);
    CHECK_EQ(occurrences("music(n) has no pattern data"), 1);
    CHECK_EQ(occurrences("music: tracker line 2, channel 1: cannot read \"300\""), 1);
}

static void sprites_log(void) {
    run("function _draw() cls(0) spr(1, 5, 5) spr(2, 5, 5) map(0, 0) mget(1, 2) pal(1, 2, 1) spr(sprite{'##'}, 0, 0) end");
    step(0, 3);
    CHECK_EQ(ink_in(0, 0, 10, 10), 2);
}

static void test_save_and_notes(void) {
    tc_set_program_id("p8data");
    run("function _init() cartdata('mygame') dset(3, 12.5) dset(4, -7) dset(70, 1) end function _update() end function _draw() end");
    run("function _init() dset(0, dget(3)) dset(1, dget(4)) dset(2, dget(70)) dset(5, dget(9)) end function _update() end function _draw() end");
    CHECK(slot(0) == 12.5f && slot(1) == -7.0f && slot(2) == 0.0f);
    tc_set_program_id("");
    capture(sprites_log);
    CHECK_EQ(occurrences("spr(n, ...) is not available"), 0);
    CHECK_EQ(occurrences("pal(c0, c1, 1): there is no display palette"), 1);
}

static const char *demo_src;

static void demo_frames(void) {
    release();
    run(demo_src);
    static const uint32_t pad[] = {TC_BTN_RIGHT, TC_BTN_DOWN, TC_BTN_LEFT, TC_BTN_UP, TC_BTN_RIGHT | TC_BTN_DOWN, 0, TC_BTN_A};
    for (uint32_t f = 1; f <= 900; f += 60) step(pad[(f / 60) % 7], f + 59);
}

static void test_demo(void) {
    uint32_t len;
    demo_src = (const char *)slurp("../examples/lua-example/main.lua", &len);
    capture(demo_frames);
    CHECK(tc_run_error() == NULL);
    CHECK(!strstr(console, "error in") && !strstr(console, "not defined") && !strstr(console, "not available"));
    CHECK(count_ink() > 300);
    CHECK_EQ(ink_in(4, 4, 40, 14) > 5, 1);
}

/* A board without PSRAM runs the engine in a 16 KB task. Loading a lazy prelude part from a deep Lua call must fit well within that stack. */
static size_t deep_frame_stack(int preload) {
    char src[512];
    snprintf(src, sizeof src,
        "local function deep(n) if n == 0 then tween({x = 0}, {x = 1}, 1) return end deep(n - 1) end\n"
        "t = 0 function _update() t = t + 1 if t == 1 and %d == 1 then tween({x = 0}, {x = 1}, 1) end if t == 3 then deep(30) end end function _draw() end", preload);
    run(src);
    step(0, 2);
    stack_paint();
    step(0, 3);
    const size_t used = stack_used();
    CHECK(tc_run_error() == NULL);
    return used;
}
static void test_part_stack(void) {
    const size_t loading = deep_frame_stack(0), loaded = deep_frame_stack(1);
    printf("test_p8: stack of a frame 30 Lua calls deep: %zu bytes while it loads the fx part, %zu with the part loaded\n", loading, loaded);
    CHECK(loading < 12 * 1024);
}

static void note_set(void) {
    char key[16];
    p8_reset();
    for (int round = 0; round < 2; round++) for (int i = 0; i < 130; i++) { snprintf(key, sizeof key, "k%d", i); p8_note(key, key); }
}
static void test_note_set(void) {
    capture(note_set);
    CHECK_EQ(occurrences("[tiny9] "), 128);
    CHECK(strstr(console, "[tiny9] k0\n") && strstr(console, "[tiny9] k127\n") && !strstr(console, "k128") && !strstr(console, "k129"));
    p8_reset();
    capture(note_set);
    CHECK_EQ(occurrences("[tiny9] "), 128);
    printf("test_p8: 128 distinct notes once each, none after that, a new program starts over\n");
}

void test_p8(const char *checks_path) {
    uint32_t len;
    checks_src = (const char *)slurp(checks_path, &len);
    capture(run_checks);
    if (failure[0]) printf("  p8_checks.lua: %s\n", failure);
    CHECK(!failure[0] && checks >= 250);
    printf("test_p8: %d checks of p8_checks.lua passed\n", checks);
    CHECK(strstr(console, "io.write goes to the console"));
    test_input();
    test_used();
    test_time_and_fps();
    test_tolerant();
    test_repair();
    test_nil_as_zero();
    test_loops_and_pictures();
    test_drawing_words();
    test_sound();
    test_save_and_notes();
    test_demo();
    test_part_wrap();
    test_part_stack();
    test_note_set();
}
