#include <stdio.h>
#include <stdlib.h>
#include "test.h"
#include "run_host.h"

int test_failures;
enum { SLOTS = 37 };
static struct { char id[64]; uint8_t img[TC_SAVE_SIZE]; int used; } slots[SLOTS];

static int slot_for(int create) {
    for (int i = 0; i < SLOTS; i++) if (slots[i].used && strcmp(slots[i].id, tc_program_id()) == 0) return i;
    for (int i = 0; create && i < SLOTS; i++)
        if (!slots[i].used) { slots[i].used = 1; strcpy(slots[i].id, tc_program_id()); return i; }
    return -1;
}

uint64_t tc_host_entropy(void) { return 0x5EED; }
int64_t test_host_time;
int64_t tc_host_unix_time(void) { return test_host_time; }

void tc_host_save_load(uint8_t *buf, int len) {
    int i = slot_for(0);
    if (i < 0) memset(buf, 0, (size_t)len); else memcpy(buf, slots[i].img, (size_t)len);
}

void tc_host_save_store(const uint8_t *buf, int len) {
    int i = slot_for(1);
    CHECK(i >= 0);
    if (i >= 0) memcpy(slots[i].img, buf, (size_t)len);
}

enum { FRAMES = 600 };

uint8_t *slurp(const char *path, uint32_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) { printf("cannot open %s\n", path); exit(2); }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)n + 1);
    if (fread(b, 1, (size_t)n, f) != (size_t)n) exit(2);
    fclose(f);
    b[n] = 0;
    *len = (uint32_t)n;
    return b;
}

uint32_t fnv(const uint8_t *p, size_t n) {
    uint32_t h = 2166136261u;
    while (n--) h = (h ^ *p++) * 16777619u;
    return h;
}

static uint32_t script(uint32_t frame) {
    uint32_t m = frame >= 10 && frame % 50 < 3 ? TC_BTN_A : 0;
    return frame < 40 ? m : m | ((frame / 45) % 2 ? TC_BTN_LEFT : TC_BTN_RIGHT);
}

typedef struct { uint32_t hash[FRAMES]; long min_ink; } trace;

static void play(int (*run)(const void *, uint32_t), const void *prog, uint32_t len, trace *t) {
    tc_set_scale(1);
    tc_srand(42);
    CHECK_EQ(run(prog, len), 0);
    CHECK(tc_run_error() == NULL);
    uint32_t now = 0;
    t->min_ink = 1 << 30;
    for (int f = 0; tc_frame() < FRAMES && f < 4 * FRAMES; f++) {
        tc_set_buttons(script(tc_frame()));
        now += 17;
        if (tc_advance(now) == 0) continue;
        uint32_t i = tc_frame() - 1 < FRAMES ? tc_frame() - 1 : FRAMES - 1;
        t->hash[i] = fnv(tc_screen(), tc_phys_bytes());
        long ink = count_ink();
        if (ink < t->min_ink) t->min_ink = ink;
    }
    CHECK_EQ(tc_frame(), FRAMES);
}

static int run_lua(const void *p, uint32_t n) { return tc_run_lua(p, n); }
static int run_wasm(const void *p, uint32_t n) { return tc_run_wasm(p, n); }

static void check_trace(const char *name, const trace *t) {
    int distinct = 0;
    for (int i = 1; i < FRAMES; i++) distinct += t->hash[i] != t->hash[i - 1];
    printf("%s: min ink %ld, frames that change %d of %d\n", name, t->min_ink, distinct, FRAMES);
    CHECK(t->min_ink > 20);
    CHECK(distinct > 100);
}

static void test_programs(const char *lua_path, const char *wasm_path) {
    uint32_t ln, wn;
    uint8_t *lua = slurp(lua_path, &ln), *wasm = slurp(wasm_path, &wn);
    static trace a, b;
    play(run_lua, lua, ln, &a);
    check_trace("lua ", &a);
    play(run_wasm, wasm, wn, &b);
    check_trace("wasm", &b);
    free(lua);
    free(wasm);
}

int lua_fails(const char *src) {
    tc_set_scale(1);
    int r = tc_run_lua(src, (uint32_t)strlen(src));
    if (r == 0) {
        for (uint32_t now = 0; now < 100 && !tc_run_error(); now += 17) tc_advance(now);
    }
    return tc_run_error() != NULL || tc_p8_soft_error_count() > 0;
}

int error_has(const char *what) {
    return (tc_run_error() && strstr(tc_run_error(), what)) || (tc_p8_soft_error_text() && strstr(tc_p8_soft_error_text(), what));
}

static void test_lua_faults(void) {
    const char *tail = " function _update() end function _draw() end ";
    char src[400];
    CHECK(lua_fails("function _init( end"));
    CHECK(error_has("prog:1:"));
    CHECK(lua_fails("function _init() end"));
    CHECK(error_has("_update() and/or _draw()"));
    CHECK(!lua_fails("function _init() end function _draw() end"));
    snprintf(src, sizeof src, "function _init() error('boom') end %s", tail);
    CHECK(lua_fails(src));
    CHECK(error_has("boom"));
    CHECK(lua_fails("function _init() end function _update() while true do end end function _draw() end"));
    CHECK(error_has("time budget"));
    CHECK(lua_fails("function _init() end function _update() sfx_at(0, 'short') end function _draw() end"));
    CHECK(error_has("12 bytes"));
    CHECK(lua_fails("function _init() end function _update() blit('a', 16, 16, 0, 0, 0) end function _draw() end"));
    CHECK(lua_fails("\x1bLua"));
    CHECK(!lua_fails("function _init() music_play('t120 l8 o4 cdefgab', 1) end function _update() end function _draw() end"));
    CHECK_EQ(tc_music_playing(), 1);
    tc_run_fail("lua", "a fault that stops the program");
    CHECK_EQ(tc_music_playing(), 0);
    { static int16_t pcm[2048]; tc_audio_peak(); tc_audio_render(pcm, 2048); CHECK_EQ(tc_audio_peak(), 0); }
    tc_run_clear_error();
    tc_lua_mem_cap = 64 * 1024;
    CHECK(lua_fails("local t = {} function _init() for i = 1, 100000 do t[i] = {i} end end function _update() end function _draw() end"));
    CHECK(error_has("not enough memory"));
    tc_lua_mem_cap = tc_board_now()->heap;
    CHECK(!lua_fails("function _init() cls(0) color(7) rectfill(10.9, 5, 13, 8) assert(pget(10, 5) == 7, 'float') assert(type(btn(1)) == 'boolean', 'btn')"
                     " assert(save_put(0, 'hello') == true, 'put') assert(save_get(0, 5) == 'hello', 'get') assert(print('AB', 0, 0) == 12, 'text')"
                     " assert(set_scale(2) == 0 and width() == 200, 'scale') set_scale(1)"
                     " blit('\\xf0\\xf0', 4, 2, 100, 100, 0) assert(pget(100, 100) == 7 and pget(103, 101) == 7, 'blit') end"
                     " function _update() end function _draw() end"));
}

static void test_wasm_faults(void) {
    static const uint8_t trap[] = { 0, 'a', 's', 'm', 1, 0, 0, 0, 1, 4, 1, 0x60, 0, 0, 3, 4, 3, 0, 0, 0,
        7, 24, 3, 4, 'i', 'n', 'i', 't', 0, 0, 6, 'u', 'p', 'd', 'a', 't', 'e', 0, 1, 4, 'd', 'r', 'a', 'w', 0, 2,
        10, 11, 3, 2, 0, 0x0b, 3, 0, 0, 0x0b, 2, 0, 0x0b };
    static uint8_t m[sizeof trap];
    memcpy(m, trap, sizeof trap);
    tc_set_scale(1);
    CHECK_EQ(tc_run_wasm(m, sizeof m), 0);
    for (uint32_t now = 0; now < 100; now += 17) tc_advance(now);
    CHECK(tc_run_error() != NULL);
    CHECK(error_has("unreachable") || error_has("trap"));
    CHECK_EQ(tc_run_wasm((const uint8_t *)"garbage!", 8), -1);
    CHECK(tc_run_error() != NULL);
    m[24] = 'x';                                    /* Rename the export "init" to make it missing. */
    m[25] = 'x';
    CHECK_EQ(tc_run_wasm(m, sizeof m), -1);
    CHECK(error_has("export 'init' is missing"));
}

static void test_save_ids(void) {
    const char *put = "function _init() assert(save_put(10, 'abc') == true) end function _update() end function _draw() end";
    const char *get = "function _init() local s = save_get(10, 3) assert(s == '\\0\\0\\0' or s == 'abc', 'saved: ' .. tostring(s)) end"
                      " function _update() end function _draw() end";
    uint8_t buf[3];
    tc_set_program_id("cart-a");
    CHECK(!lua_fails(put));
    tc_set_program_id("cart-b");
    CHECK(!lua_fails(get));
    CHECK_EQ(tc_save_get(10, buf, 3), 0);
    CHECK_EQ(memcmp(buf, "\0\0\0", 3), 0);
    tc_set_program_id("cart-a");
    CHECK(!lua_fails(get));
    CHECK_EQ(tc_save_get(10, buf, 3), 0);
    CHECK_EQ(memcmp(buf, "abc", 3), 0);
    tc_set_program_id("launcher");
    CHECK(tc_sys_last() && !strcmp(tc_sys_last(), "cart-a"));
    tc_set_program_id("launcher");
    CHECK(tc_sys_last() == NULL);
    tc_set_program_id("");
}

int main(int argc, char **argv) {
    if (argc != 6) { printf("usage: test_run main.lua program.wasm p8_checks.lua array_checks.lua sheet_checks.lua\n"); return 2; }
    test_programs(argv[1], argv[2]);
    test_lua_faults();
    test_wasm_faults();
    test_save_ids();
    test_lua_limits();
    test_lua_idle();
    test_lua_busy();
    test_lua_alloc();
    test_wasm_limits();
    test_sleep();
    test_untrusted();
    test_launch();
    test_aot_cart();
    test_blobs();
    test_board();
    test_relaunch();
    test_api_parity();
    test_api_engine();
    test_api_no_sheets();
    test_api_emulators();
    test_api_names();
    test_p8(argv[3]);
    test_pico8();
    test_array(argv[4]);
    test_sheet(argv[5]);
    test_graphics();
    test_cjk_wrap();
    test_columns();
    test_columns_auto();
    test_terrain_run();
    test_planet();
    test_grid();
    test_grid_portal();
    test_grid_edges();
    test_grid_mixed();
    test_grid_open();
    test_grid_spr();
    test_grid_auto();
    test_grid_wall();
    test_par();
    test_algo();
    test_fx();
    test_help();
    test_receive();
    test_icons();
    test_hints();
    test_battery();
    test_ls027b7dh01();
    test_panels();
    printf(test_failures ? "test_run: %d FAILED\n" : "test_run: all passed\n", test_failures);
    return test_failures != 0;
}
