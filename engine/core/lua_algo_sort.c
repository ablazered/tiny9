#include <math.h>
#include "lua_algo.h"
#include "lua_array.h"

static tc_view self_view(lua_State *L) {
    tc_view v;
    if (!tc_array_view(L, 1, &v)) luaL_typeerror(L, 1, "tc.array");
    return v;
}

static uint32_t count_arg(lua_State *L, int i, uint32_t fit) {
    if (lua_isnoneornil(L, i)) return fit;
    const int32_t n = p8_i32(L, i);
    return n < 0 ? 0 : (uint32_t)n < fit ? (uint32_t)n : fit;
}

static int32_t stride_arg(lua_State *L, int i) {
    const int32_t s = lua_isnoneornil(L, i) ? 1 : p8_i32(L, i);
    if (s < 1) luaL_argerror(L, i, "a record has 1 or more elements");
    return s;
}

static tc_view i32_arg(lua_State *L, int i, const char *what) {
    tc_view v = tc_algo_array_arg(L, i);
    if (v.kind != TC_AK_I32) luaL_argerror(L, i, what);
    return v;
}

/* a:sort([key=0], [desc], [stride=1], [n]): stable sort of n records of stride elements by element key. Returns a. */
static int a_sort(lua_State *L) {
    tc_view a = self_view(L);
    const int32_t stride = stride_arg(L, 4), key = lua_isnoneornil(L, 2) ? 0 : p8_i32(L, 2);
    if (key < 0 || key >= stride) luaL_argerror(L, 2, "the key must be an element of the record (0 to stride - 1)");
    tc_sort_run(&a, count_arg(L, 5, a.n / (uint32_t)stride), (uint32_t)stride, (uint32_t)key, tc_algo_flag(L, 3));
    lua_settop(L, 1);
    return 1;
}

/* a:gather(src, idx, [w=1], [mask=-1]): a[j * w + k] = src[(idx[j] & mask) * w + k], or 0 outside src. Returns a. */
static int a_gather(lua_State *L) {
    tc_view a = self_view(L), src = tc_algo_array_arg(L, 2), idx = tc_algo_array_arg(L, 3);
    tc_sort_gather(&a, &src, &idx, (uint32_t)stride_arg(L, 4), lua_isnoneornil(L, 5) ? -1 : p8_i32(L, 5));
    lua_settop(L, 1);
    return 1;
}

/* a:scatter(idx, src, [w=1], [mask=-1]): a[(idx[j] & mask) * w + k] = src[j * w + k] in order of j. Returns a. */
static int a_scatter(lua_State *L) {
    tc_view a = self_view(L), idx = tc_algo_array_arg(L, 2), src = tc_algo_array_arg(L, 3);
    tc_sort_scatter(&a, &idx, &src, (uint32_t)stride_arg(L, 4), lua_isnoneornil(L, 5) ? -1 : p8_i32(L, 5));
    lua_settop(L, 1);
    return 1;
}

/* a:select(out, lo, hi, [mask=-1], [i=0], [n]): writes to i32 out each j in [i,i+n) with lo <= (a[j]&mask) <= hi. Returns the count, at most #out. */
static int a_select(lua_State *L) {
    tc_view a = self_view(L), out = i32_arg(L, 2, "out must be an i32 array");
    const int32_t i = lua_isnoneornil(L, 6) ? 0 : p8_i32(L, 6);
    const uint32_t start = i < 0 || (uint32_t)i > a.n ? a.n : (uint32_t)i;
    const uint32_t n = tc_sort_select(&a, &out, p8_num(L, 3), p8_num(L, 4), lua_isnoneornil(L, 5) ? -1 : p8_i32(L, 5), start, count_arg(L, 7, a.n - start));
    lua_pushinteger(L, n);
    return 1;
}

/* cull(arr, n, stride, field, [out_oldindex], [lo=1], [hi]): moves records with field in [lo,hi] to the front in order, zeroes the rest. Returns count. */
static int l_cull(lua_State *L) {
    tc_view a = tc_algo_array_arg(L, 1), old = {0};
    const int has_old = !lua_isnoneornil(L, 5);
    const int32_t stride = stride_arg(L, 3), field = p8_i32(L, 4);
    if (field < 0 || field >= stride) return luaL_argerror(L, 4, "the field must be an element of the record (0 to stride - 1)");
    if (has_old) old = i32_arg(L, 5, "out_oldindex must be an i32 array");
    const uint32_t n = count_arg(L, 2, a.n / (uint32_t)stride);
    lua_pushinteger(L, tc_sort_cull(&a, n, (uint32_t)stride, (uint32_t)field, has_old ? &old : NULL, lua_isnoneornil(L, 6) ? 1.0f : p8_num(L, 6), lua_isnoneornil(L, 7) ? INFINITY : p8_num(L, 7)));
    return 1;
}

void tc_algo_sort_open(lua_State *L) {
    static const luaL_Reg methods[] = {{"sort", a_sort}, {"gather", a_gather}, {"scatter", a_scatter}, {"select", a_select}, {NULL, NULL}};
    tc_algo_add_methods(L, methods);
    lua_pushcfunction(L, l_cull);
    lua_setglobal(L, "cull");
}
