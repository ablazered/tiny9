#include <math.h>
#include <stdlib.h>
#include "run_host.h"
#include "cart.h"
#include "lua_cost.h"

static const char *checks_src;
static char failure[400];
static int checks;

static void load_checks(void) {
    release();
    CHECK_EQ(tc_run_lua(checks_src, (uint32_t)strlen(checks_src)), 0);
    snprintf(failure, sizeof failure, "%s", tc_run_error() ? tc_run_error() : "");
    float v = slot(0);
    checks = v == v && v < 1e6f ? (int)v : -1;
}

static void notes_program(void) {
    run("local a = array(2, \"u8\")\n"
        "function _update()\n"
        "  for i = 1, 5 do a[5] = 1 end\n"
        "  local x = a[-1]\n"
        "  local y = a[-1]\n"
        "  a:fill(0, 4)\n"
        "  a[-1.5] = nil\n"
        "end\n"
        "function _draw() end\n");
    step(0, 4);
}

static void test_notes(void) {
    capture(notes_program);
    CHECK(tc_run_error() == NULL);
    CHECK_EQ(occurrences("array write: index 5 is outside 0..1"), 1);
    CHECK_EQ(occurrences("array read: index -1 is outside 0..1"), 2);
    CHECK_EQ(occurrences("array range: index 4 is outside 0..1"), 1);
    CHECK_EQ(occurrences("array write: index -2 is outside 0..1"), 1);
    CHECK(!strstr(console, "error in"));
}

static void test_assert_and_limits(void) {
    run("function _init() local a = array(4, \"i16\") a[1] = 40000 a:fill(2, 2, 2)\n"
        "  assert(a[1] == -25536 and a[2] == 2 and a[3] == 2 and #a == 4 and array(2, \"u8\"):pack() == \"\\0\\0\")\n"
        "  assert((-8 >> 1) == -4 and (-8 >>> 1) == 2147483644)\n"
        "end function _update() end function _draw() end");
    step(0, 2);
    CHECK(tc_run_error() == NULL);
    CHECK_EQ(tc_p8_soft_error_count(), 0);
    run("local ok = pcall(array, 4000000)\n"
        "function _update() dset(0, ok and 1 or 0) dset(1, array(1000, \"u8\") and 1 or 0) end function _draw() end");
    step(0, 3);
    CHECK_EQ(tc_run_error() == NULL, 1);
    CHECK_EQ((int)slot(0), 0);
    CHECK_EQ((int)slot(1), 1);
}

static void test_blob_source(void) {
    static const uint8_t bytes[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    tc_blob_table t = {.count = 1};
    t.blob[0] = (tc_blob){(const uint8_t *)"seq", 3, 0, 16};
    static const char src[] =
        "local b = data(\"seq\")\n"
        "local a = array(16, \"u8\") a:copy(b)\n"
        "dset(0, (a[0] == 1 and a[15] == 16) and 1 or 0)\n"
        "a:fill(0) a:copy(b, 4, 0, 3) dset(1, (a[0] == 5 and a[2] == 7 and a[3] == 0) and 1 or 0)\n"
        "dset(2, array(4, \"u8\", b):pack() == b:sub(1, 4) and 1 or 0)\n"
        "local w = array(2, \"u16\", b) dset(3, (w[0] == 0x0201 and w[1] == 0x0403) and 1 or 0)\n"
        "local i = array(16) i:copy(b, 8) dset(4, (i[0] == 9 and i[7] == 16 and i[8] == 0) and 1 or 0)\n"
        "dset(5, (b[1] == nil and b[1.5] == nil) and 1 or 0)   -- an integer index on a blob is not an array's\n"
        "function _draw() end\n";
    release();
    CHECK_EQ(tc_run_lua_data(src, sizeof src - 1, bytes, &t), 0);
    CHECK(tc_run_error() == NULL);
    for (int k = 0; k < 6; k++) CHECK_EQ((int)slot(k), 1);
}

static void test_stat_cpu(void) {
    run("function _update() for i = 1, 100000 do end dset(0, stat(1)) end function _draw() end");
    step(0, 5);
    float heavy = slot(0);
    tc_chip_cost c = tc_chip_frame_cost();
    printf("array: stat(1) after a 100000-iteration loop at %d fps = %.3f (the model charged %u us)\n", tc_fps(), heavy, c.total_us);
    CHECK(heavy > 0.5f);
    CHECK(fabsf(heavy - (float)c.total_us * 30.0f / 1e6f) < 0.02f * heavy);
    run("function _update60() for i = 1, 100000 do end dset(0, stat(1)) end function _draw() end");
    step(0, 5);
    c = tc_chip_frame_cost();
    CHECK_EQ(tc_fps(), 60);
    CHECK(fabsf(slot(0) - (float)c.total_us * 60.0f / 1e6f) < 0.02f * slot(0));
    CHECK(slot(0) > 1.0f);
    run("function _update() dset(0, stat(1)) end function _draw() end");
    step(0, 5);
    CHECK(slot(0) > 0.0f && slot(0) < 0.1f);
}

static uint32_t frame_ops(const char *setup, const char *update) {
    char src[1200];
    snprintf(src, sizeof src, "%s\nfunction _update() %s end function _draw() end\n", setup, update);
    run(src);
    CHECK(tc_run_error() == NULL);
    step(0, 3);
    return tc_chip_frame_counts().lua_ops;
}

static double per(uint32_t ops, uint32_t base, int count) { return (double)((long)ops - (long)base) / count; }

static void test_cost(void) {
    uint32_t base = frame_ops("", "");
    static const char *const RAW = "local raw = {} for i = 1, 1024 do raw[i] = 0 end\n";
    static const char *const LUAMM =
        "local mm = setmetatable({}, {__index = function(_, i) return raw[i + 1] end, __newindex = function(_, i, v) raw[i + 1] = v end})\n";
    char s[600];
    snprintf(s, sizeof s, "local t = {} for i = 0, 1023 do t[i] = 0 end\n");
    uint32_t tr = frame_ops(s, "local t = t for i = 0, 999 do local v = t[i] end"), tw = frame_ops(s, "local t = t for i = 0, 999 do t[i] = i end");
    uint32_t loop = frame_ops(s, "local t = t for i = 0, 999 do end");
    uint32_t ar = frame_ops("local a = array(1024)", "local a = a for i = 0, 999 do local v = a[i] end"), aw = frame_ops("local a = array(1024)", "local a = a for i = 0, 999 do a[i] = i end");
    snprintf(s, sizeof s, "%s%s", RAW, LUAMM);
    uint32_t mr = frame_ops(s, "local mm = mm for i = 0, 999 do local v = mm[i] end"), mw = frame_ops(s, "local mm = mm for i = 0, 999 do mm[i] = i end");
    printf("array: Lua operations per element access (the empty loop costs %.2f per step, frame base %u)\n", per(loop, base, 1000), base);
    printf("array:   %-34s read %6.2f   write %6.2f\n", "table t[i] (0-based, from 0)", per(tr, loop, 1000), per(tw, loop, 1000));
    printf("array:   %-34s read %6.2f   write %6.2f\n", "array a[i]", per(ar, loop, 1000), per(aw, loop, 1000));
    printf("array:   %-34s read %6.2f   write %6.2f\n", "table with a Lua __index function", per(mr, loop, 1000), per(mw, loop, 1000));
    const uint32_t heap = tc_lua_heap_device();
    const double get_w = tc_lua_weight_at(TC_LC_GETINDEX, heap) / 1000.0, set_w = tc_lua_weight_at(TC_LC_SETINDEX, heap) / 1000.0;
    CHECK(fabs(per(tr, loop, 1000) - get_w) < 0.1 && fabs(per(tw, loop, 1000) - set_w) < 0.1);
    CHECK(fabs(per(ar, loop, 1000) - get_w - 1.0) < 0.1 && fabs(per(aw, loop, 1000) - set_w - 1.0) < 0.1);
    CHECK(per(mr, loop, 1000) > 2.5 && per(mw, loop, 1000) > 2.5);

    snprintf(s, sizeof s, "local t, u = {}, {} for i = 0, 1023 do t[i] = i u[i] = 0 end\nlocal a, b = array(1024), array(1024)\n");
    uint32_t zl = frame_ops(s, "for j = 0, 1023 do t[j] = 0 end"), zf = frame_ops(s, "a:fill(0)");
    uint32_t cl = frame_ops(s, "for j = 0, 1023 do u[j] = t[j] end"), cc = frame_ops(s, "b:copy(a)");
    uint32_t pk = frame_ops(s, "local p = a:pack()");
    printf("array: 1024 elements (i32): clear by loop %.0f ops, a:fill(0) %.0f; copy by loop %.0f, a:copy(b) %.0f; a:pack() %.0f\n",
           per(zl, base, 1), per(zf, base, 1), per(cl, base, 1), per(cc, base, 1), per(pk, base, 1));
    CHECK(per(zl, base, 1) > 1200 && per(zf, base, 1) < 150);
    CHECK(per(cl, base, 1) > 1800 && per(cc, base, 1) < 150);
    CHECK(per(pk, base, 1) < 150);
}

void test_array(const char *checks_path) {
    uint32_t len;
    checks_src = (const char *)slurp(checks_path, &len);
    capture(load_checks);
    if (failure[0]) printf("  array_checks.lua: %s\n", failure);
    CHECK(!failure[0] && checks >= 140);
    printf("test_array: %d checks of array_checks.lua passed\n", checks);
    test_notes();
    test_assert_and_limits();
    test_blob_source();
    test_stat_cpu();
    test_cost();
}
