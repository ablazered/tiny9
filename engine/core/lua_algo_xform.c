#include "lua_algo.h"
#include "lua_array.h"

static tc_view f32_arg(lua_State *L, int i, const char *what) {
    tc_view v;
    if (!tc_array_view(L, i, &v)) luaL_argerror(L, i, "an array expected");
    if (v.kind != TC_AK_F32) luaL_argerror(L, i, what);
    return v;
}

static tc_xform_pts points(lua_State *L, int out_arg) {
    tc_view s = f32_arg(L, 1, "the points must be an f32 array");
    tc_view o = lua_isnoneornil(L, out_arg) ? s : f32_arg(L, out_arg, "out must be an f32 array");
    return (tc_xform_pts){(const float *)s.p, (float *)o.p, s.n, o.n};
}

static uint32_t count(lua_State *L, int i) {
    int32_t n = p8_i32(L, i);
    return n < 0 ? 0 : (uint32_t)n;
}

static int out_or_src(lua_State *L, int out_arg) {
    lua_settop(L, out_arg);
    if (lua_isnil(L, out_arg)) lua_pushvalue(L, 1); else lua_pushvalue(L, out_arg);
    return 1;
}

static int l_xform(lua_State *L) {
    int32_t stride = lua_isnoneornil(L, 8) ? 2 : p8_i32(L, 8);
    if (stride < 2) return luaL_argerror(L, 8, "a point record is at least 2 numbers");
    tc_xform_pts p = points(L, 7);
    tc_xform_args t = {p8_num(L, 3), p8_num(L, 4), p8_num(L, 5), p8_num(L, 6)};
    tc_xform(p, count(L, 2), (uint32_t)stride, &t);
    return out_or_src(L, 7);
}

/* The matrix m is row-major. */
static void matrix(lua_State *L, int m_arg, int first, float out[12]) {
    tc_view v;
    if (tc_array_view(L, m_arg, &v)) {
        if (v.kind != TC_AK_F32 || v.n < 9) luaL_argerror(L, m_arg, "m is an f32 array of 9 numbers");
        memcpy(out, v.p, 9 * sizeof(float));
    } else if (lua_istable(L, m_arg)) {
        if (luaL_len(L, m_arg) < 9) luaL_argerror(L, m_arg, "m is a table of 9 numbers");
        for (int i = 0; i < 9; i++) { lua_geti(L, m_arg, i + 1); out[i] = p8_num(L, -1); lua_pop(L, 1); }
    } else luaL_argerror(L, m_arg, "m is an f32 array or a table of 9 numbers (row-major)");
    for (int i = 0; i < 3; i++) out[9 + i] = lua_isnoneornil(L, first + i) ? 0.0f : p8_num(L, first + i);
}

static int l_xform3(lua_State *L) {
    float m[12];
    tc_xform_pts p = points(L, 7);
    matrix(L, 3, 4, m);
    tc_xform3(p, count(L, 2), m);
    return out_or_src(L, 7);
}

/* Writes sx, sy and depth for each point. A point with z < near gets 0, 0, -1. */
static int l_project(lua_State *L) {
    tc_xform_pts p = points(L, 7);
    tc_xform_project_args c = {p8_num(L, 3), p8_num(L, 4), p8_num(L, 5), lua_isnoneornil(L, 6) ? 0.01f : p8_num(L, 6)};
    tc_xform_project(p, count(L, 2), &c);
    return out_or_src(L, 7);
}

void tc_algo_xform_open(lua_State *L) {
    static const luaL_Reg globals[] = {{"xform", l_xform}, {"xform3", l_xform3}, {"project", l_project}, {NULL, NULL}};
    lua_pushglobaltable(L);
    luaL_setfuncs(L, globals, 0);
    lua_pop(L, 1);
}
