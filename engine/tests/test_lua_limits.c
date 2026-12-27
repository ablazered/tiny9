#include "run_host.h"

#define PROG(update_body) "function _init() end function _update() " update_body " end function _draw() end"

static void order_of(char out[64]) {
    tc_set_scale(1);
    const char *src = "function _init() local t = {alpha=1, beta=2, gamma=3, delta=4, eps=5, zeta=6, eta=7, theta=8, iota=9}"
                      " local s = '' for k in pairs(t) do s = s .. k .. ',' end save_put(0, s) end"
                      " function _update() end function _draw() end";
    CHECK_EQ(tc_run_lua(src, (uint32_t)strlen(src)), 0);
    CHECK_EQ(tc_save_get(0, out, 63), 0);
    out[63] = 0;
}

static void music_beside_a_full_heap(void) {
    char src[512];
    snprintf(src, sizeof src,
             "function _init() keep = {} for i = 1, %u do keep[i] = string.rep('x', 1000) end "
             "local a, b, c = music_begin(120, 0), music_note(0, 0, 440, 300, 255), music_go() assert(a == 0 and b == 0 and c == 0, a .. b .. c .. music_error(120)) "
             "keep[0] = string.rep('y', 100000) end function _update() end function _draw() end",
             (tc_lua_mem_cap - (512u << 10)) / 1040u);
    CHECK(!lua_fails(src));
}

void test_lua_limits(void) {
    CHECK(lua_fails(PROG("while true do pcall(function() while true do end end) end")));
    CHECK(error_has("time budget"));
    CHECK(lua_fails(PROG("for i = 1, 100000 do coroutine.wrap(function() for j = 1, 1900000 do end end)() end")));
    CHECK(error_has("time budget"));
    CHECK(lua_fails(PROG("local co = coroutine.wrap(function() while true do pcall(function() while true do end end) end end) co()")));
    CHECK(lua_fails(PROG("string.find(string.rep('a', 200000), '.-.-.-.-.-b')")));
    CHECK(error_has("time budget"));
    CHECK(lua_fails(PROG("while true do pcall(string.find, string.rep('a', 5000), 'a*a*a*a*a*b') end")));
    CHECK(lua_fails(PROG("string.gsub(string.rep('a', 100000), '(a*)*b', 'x')")));
    CHECK(lua_fails(PROG("local a = string.rep('a', 100000) for w in a:gmatch('.-b') do end")));
    CHECK(!lua_fails(PROG("assert(('hello world'):find('o w') == 5) assert(('x=1'):match('(%w+)=(%d+)') == 'x') assert(('aaa'):gsub('a', 'b') == 'bbb')")));
    CHECK(!lua_fails(PROG("for i = 1, 300000 do end")));

    CHECK(!lua_fails("function _init() assert(load == nil and string.dump == nil and dofile == nil and loadfile == nil) end function _update() end function _draw() end"));
    CHECK(lua_fails("function _init() local f = load(string.dump(function() return 7 end)) assert(f() == 7) end function _update() end function _draw() end"));

    CHECK(!lua_fails("function _init() srand(5) local a, b = math.random(1000), rnd() srand(5) assert(math.random(1000) == a and rnd() == b) end function _update() end function _draw() end"));
    char a[64], b[64];
    order_of(a);
    order_of(b);
    CHECK(strlen(a) > 20);
    CHECK_EQ(strcmp(a, b), 0);

    CHECK(!lua_fails("function _init() cls(0) color(7) pset(0/0, 1, 7) assert(pget(0, 1) == 7) rectfill(1e30, 0, 5, 5) end function _update() end function _draw() end"));
    CHECK(lua_fails(PROG("blit('a', 131072, 262144, 0, 0, 0)")));
    CHECK(error_has("bad sprite"));
    CHECK(lua_fails(PROG("blit('a', 65536, 1, 0, 0, 0)")));
    CHECK(lua_fails(PROG("blit('a', 0, 1, 0, 0, 0)")));
    CHECK(lua_fails(PROG("blit('a', 8, -1, 0, 0, 0)")));
    CHECK(!lua_fails(PROG("blit('a', 8, 1, 0, 0, 0)")));
    CHECK(!lua_fails(PROG("assert(text_scaled(string.rep('x', 1000), 0, 0, 1) == 6 * 255)")));    /* strings are cut to 255 bytes */
    CHECK(!lua_fails(PROG("assert(save_get(65500, 200) == nil) local s, e = save_get(-1, 4) assert(s == nil and e)")));

    music_beside_a_full_heap();
}
