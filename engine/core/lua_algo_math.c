#include "lua_algo.h"
#include "lua_array.h"
#include "algo_cost.h"

static tc_view self_view(lua_State *L) {
    tc_view v;
    if (!tc_array_view(L, 1, &v)) luaL_typeerror(L, 1, "tc.array");
    return v;
}

/* dst:neighbors(src, w, [r=1], [v], [diag=true]) returns dst. dst[i] counts cells around i equal to v (default: not 0). src has width w. */
static int a_neighbors(lua_State *L) {
    tc_view dst = self_view(L), src = tc_algo_array_arg(L, 2);
    const int32_t w = p8_i32(L, 3), r = lua_isnoneornil(L, 4) ? 1 : p8_i32(L, 4);
    if (w < 1) luaL_argerror(L, 3, "the width must be 1 or more");
    if (r < 1) luaL_argerror(L, 4, "the radius must be 1 or more");
    const tc_cell v = {p8_i32(L, 5), p8_num(L, 5)};
    const int diag = lua_isnoneornil(L, 6) ? 1 : tc_algo_flag(L, 6);
    if (tc_neighbors(&dst, &src, w, r, lua_isnoneornil(L, 5) ? NULL : &v, diag) < 0) luaL_argerror(L, 2, "dst and src must be different arrays");
    lua_settop(L, 1);
    return 1;
}

/* a:op(name, [b or k], [i], [n], [step]): the array b is read with the same i and step as a. k is a number. */
static int a_op(lua_State *L) {
    tc_view av = self_view(L);
    const int op = tc_op_by_name(luaL_checkstring(L, 2));
    if (op < 0) return luaL_argerror(L, 2, "sqrt, abs, floor, sin, cos, div, min, max or atan2 expected");
    const tc_span a = tc_algo_span_at(L, &av, 4, 5, 6, 0, 1);
    if (!tc_op_binary(op)) tc_bulk_op(a, op, NULL, 0.0f);
    else if (lua_isuserdata(L, 3)) {
        const tc_view bv = tc_algo_array_arg(L, 3);
        const uint32_t fit = a.i >= bv.n ? 0 : (bv.n - a.i + a.step - 1) / a.step;
        const tc_span b = {bv, a.i, fit, a.step};
        tc_bulk_op(a, op, &b, 0.0f);
    } else if (lua_isnumber(L, 3)) tc_bulk_op(a, op, NULL, p8_num(L, 3));
    else return luaL_argerror(L, 3, "an array or a number expected");
    lua_settop(L, 1);
    return 1;
}

/* sample(grid,w,x,y,[mode],[wrap]) or (grid,w,xs,ys,out,[mode],[wrap],[n]), which returns out. Mode: 0 bilinear, 1 nearest. Wrap bits: 1 x, 2 y. */
static int l_sample(lua_State *L) {
    const tc_view grid = tc_algo_array_arg(L, 1);
    const int32_t w = p8_i32(L, 2);
    if (w < 1) luaL_argerror(L, 2, "the width must be 1 or more");
    const int many = lua_isuserdata(L, 3);
    const int mi = many ? 6 : 5;
    const int32_t mode = lua_isnoneornil(L, mi) ? TC_SAMPLE_BILINEAR : p8_i32(L, mi), wrap = lua_isnoneornil(L, mi + 1) ? 0 : p8_i32(L, mi + 1);
    if (mode != TC_SAMPLE_BILINEAR && mode != TC_SAMPLE_NEAREST) luaL_argerror(L, mi, "0 (bilinear) or 1 (nearest) expected");
    if (!many) {
        p8_push(L, tc_sample(&grid, w, p8_num(L, 3), p8_num(L, 4), mode, wrap));
        return 1;
    }
    const tc_view xs = tc_algo_array_arg(L, 3), ys = tc_algo_array_arg(L, 4);
    tc_view out = tc_algo_array_arg(L, 5);
    const int32_t n = lua_isnoneornil(L, 8) ? INT32_MAX : p8_i32(L, 8);
    tc_sample_many(&grid, w, &xs, &ys, &out, n < 0 ? 0 : (uint32_t)n, mode, wrap);
    lua_settop(L, 5);
    return 1;
}

void tc_algo_math_open(lua_State *L) {
    static const luaL_Reg methods[] = {{"neighbors", a_neighbors}, {"op", a_op}, {NULL, NULL}};
    tc_algo_add_methods(L, methods);
    lua_pushcfunction(L, l_sample);
    lua_setglobal(L, "sample");
}
