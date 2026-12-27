#include <string.h>
#include "run_host.h"
#include "run.h"
#include "cart.h"
#include "p8_lua.inc"
#define PROG(body) "function _init() end function _update() " body " end function _draw() end"

static void test_serialize_depth(void) {
    CHECK(!lua_fails(PROG("local function nest(n) local t = {n} for i = n - 1, 1, -1 do t = {i, sub = t, [i + 0.5] = {k = i}} end return t end "
                          "local function level(t, i) while t.sub do t = t.sub i = i + 1 end return i end "
                          "for n = 40, 63 do local ok, s, back = coroutine.resume(coroutine.create(function() local s = serialize(nest(n)) return s, deserialize(s) end)) "
                          "assert(ok, s) assert(level(back, 1) == n, 'levels') assert(serialize(back) == serialize(deserialize(s)), 'content') end")));
}

static void test_table_loops(void) {
    static const char *const loops[] = {
        PROG("table.move({}, 1, 2000000000, 2)"), PROG("table.move({}, 1, 2000000000, 1, {})"),
        PROG("table.insert(setmetatable({}, {__len = function() return 2000000000 end}), 1, 0)"),
        PROG("table.remove(setmetatable({}, {__len = function() return 2000000000 end}), 1)"),
    };
    for (unsigned i = 0; i < sizeof loops / sizeof *loops; i++) { CHECK(lua_fails(loops[i])); CHECK(error_has("time budget")); }
    CHECK(!lua_fails(PROG("local t = {} for i = 1, 5000 do t[i] = i end table.move(t, 1, 5000, 3) assert(t[5002] == 5000 and t[3] == 1) table.insert(t, 1, 'a') assert(t[2] == 1 and table.remove(t, 1) == 'a')")));
}

static uint32_t portal_sprite(const char *between) {
    static char src[4096];
    snprintf(src, sizeof src,
             "local cam, spr = array(CAM_FIELDS, 'f32'), array(14, 'f32') "
             "local function scene() local N = 24 local c, m, p, r = array(N * N * 2, 'f32'), array(N * N * 6, 'u8'), array(4, 'u16'), array(18, 'f32') "
             "local function room(a, b) for z = a, b do for x = a, b do c[(z * N + x) * 2 + 1] = 3 end end end room(2, 9) room(14, 21) "
             "for i = 0, #m - 1 do m[i] = 1 end for i = 0, 3 do p[i] = 65535 end "
             "for i, v in ipairs({5, 10, GRID_S, 13, 17, GRID_E, 0, 18}) do r[i - 1] = v end return c, m, p, r, N end "
             "function _init() sheet(1, 16, 16, 8, 8) for y = 0, 15 do for x = 0, 15 do sset(x, y, 7) end end "
             "cam[CAM_EX], cam[CAM_EZ], cam[CAM_CELL], cam[CAM_H], cam[CAM_YAW_C], cam[CAM_TILT_C] = 5.5, 8, 1, 1.5, 1, 1 "
             "cam[CAM_FOCAL], cam[CAM_CX], cam[CAM_CY], cam[CAM_SUN_U], cam[CAM_CW], cam[CAM_NIGHT], cam[CAM_RECURSE] = 220, 200, 120, 1, 1, -1, 2 "
             "for i, v in ipairs({8, 0, 1, 0, 0, 16, 16, 17.5, 17.5, 0, 1, 1.8, 1, 0}) do spr[i - 1] = v end end "
             "function _update() end "
             "function _draw() cls() local c, m, p, r, N = scene() gridview(c, m, N, p, r, cam) %s gridspr(spr, 1, cam) end", between);
    CHECK(!lua_fails(src));
    uint32_t h = 2166136261u;
    for (int y = 0; y < 240; y++) for (int x = 0; x < 400; x++) h = (h ^ (uint32_t)tc_pget(x, y)) * 16777619u;
    return h;
}

static void test_gridspr_arrays(void) {
    const uint32_t bare = portal_sprite("if true then return end"), seen = portal_sprite("");
    CHECK(bare != seen);
    CHECK_EQ(portal_sprite("c, m, p, r = nil collectgarbage() local junk = {} for i = 1, 8 do for _, n in ipairs({1152, 18, 4}) do local a = array(n, 'f32') for k = 0, n - 1 do a[k] = 1e9 end junk[#junk + 1] = a end end"), seen);
    CHECK_EQ(portal_sprite("r[0] = 100000 r[1] = -100000 r[3] = 1e30"), bare);
    CHECK_EQ(portal_sprite("r[2] = 77 r[5] = -5"), bare);
}

static void test_bytecode(void) {
    CHECK(tc_run_lua((const char *)p8_parts[0].code, p8_parts[0].len) != 0);
    CHECK(error_has("binary chunk"));
    static const char SRC[] = "function _init() require('evil') end function _draw() end";
    static tc_blob_table t;
    t.count = 1;
    t.blob[0] = (tc_blob){ (const uint8_t *)"evil.lua", 8, 0, p8_parts[0].len };
    CHECK_EQ(tc_run_lua_data(SRC, sizeof SRC - 1, p8_parts[0].code, &t), 0);
    for (uint32_t now = 0; now < 100; now += 17) tc_advance(now);
    CHECK(error_has("binary chunk"));
    CHECK(!lua_fails(PROG("assert(string.dump == nil and dofile == nil and loadfile == nil) assert(load('\\27Lua') == nil and loadstring('\\27Lua') == nil)")));
    CHECK(lua_fails(PROG("_part('\\27Lua')")));
    CHECK(error_has("no part"));
    CHECK(p8_prelude_z[0] || p8_prelude_z[1]);
}

void test_untrusted(void) {
    test_bytecode();
    test_serialize_depth();
    test_table_loops();
    test_gridspr_arrays();
}
