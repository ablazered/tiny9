/* Number arguments are read with p8_num (nil is 0). Contact tests return a boolean first, then the contact data (0 without a hit). */
#include "lua_algo.h"
#include "lua_array.h"

static void push2(lua_State *L, float x, float y) { p8_push(L, x); p8_push(L, y); }

static int l_rot(lua_State *L) {
    float x, y;
    tc_rot(p8_num(L, 1), p8_num(L, 2), p8_num(L, 3), &x, &y);
    push2(L, x, y);
    return 2;
}

static int l_polar(lua_State *L) {
    float x, y;
    tc_polar(p8_num(L, 1), p8_num(L, 2), &x, &y);
    push2(L, x, y);
    return 2;
}

static int l_dist(lua_State *L) {
    float x0 = p8_num(L, 1), y0 = p8_num(L, 2);
    p8_push(L, tc_hypot(p8_num(L, 3) - x0, p8_num(L, 4) - y0));
    return 1;
}

static int l_dist2(lua_State *L) { p8_push(L, tc_dist2(p8_num(L, 1), p8_num(L, 2), p8_num(L, 3), p8_num(L, 4))); return 1; }
static int l_hypot(lua_State *L) { p8_push(L, tc_hypot(p8_num(L, 1), p8_num(L, 2))); return 1; }

static int l_unit(lua_State *L) {
    float x, y;
    tc_unit(p8_num(L, 1), p8_num(L, 2), &x, &y);
    push2(L, x, y);
    return 2;
}

static int l_approach(lua_State *L) { p8_push(L, tc_approach(p8_num(L, 1), p8_num(L, 2), p8_num(L, 3))); return 1; }

static int l_round(lua_State *L) {
    float step = lua_isnoneornil(L, 2) ? 1.0f : p8_num(L, 2);
    if (!(step > 0.0f) || isinf(step)) return luaL_argerror(L, 2, "the step must be above 0");
    p8_push(L, tc_round(p8_num(L, 1), step));
    return 1;
}

static int l_intercept(lua_State *L) {
    float t;
    if (!tc_intercept(p8_num(L, 1), p8_num(L, 2), p8_num(L, 3), p8_num(L, 4), p8_num(L, 5), &t)) { lua_pushnil(L); return 1; }
    p8_push(L, t);
    return 1;
}

static int l_rect_hit(lua_State *L) {
    float px, py, a[8];
    for (int i = 0; i < 8; i++) a[i] = p8_num(L, i + 1);
    lua_pushboolean(L, tc_rect_hit(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], &px, &py));
    push2(L, px, py);
    return 3;
}

static int l_circ_hit(lua_State *L) {
    float px, py, a[6];
    for (int i = 0; i < 6; i++) a[i] = p8_num(L, i + 1);
    lua_pushboolean(L, tc_circ_hit(a[0], a[1], a[2], a[3], a[4], a[5], &px, &py));
    push2(L, px, py);
    return 3;
}

static int l_circ_rect(lua_State *L) {
    float px, py, a[7];
    for (int i = 0; i < 7; i++) a[i] = p8_num(L, i + 1);
    lua_pushboolean(L, tc_circ_rect(a[0], a[1], a[2], a[3], a[4], a[5], a[6], &px, &py));
    push2(L, px, py);
    return 3;
}

static int l_seg_hit(lua_State *L) {
    float x, y, t, a[8];
    for (int i = 0; i < 8; i++) a[i] = p8_num(L, i + 1);
    lua_pushboolean(L, tc_geom_seg_hit(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], &x, &y, &t));
    push2(L, x, y);
    p8_push(L, t);
    return 4;
}

static float poly_at(lua_State *L, const tc_view *v, uint32_t i) {
    if (v) return v->kind == TC_AK_F32 ? tcv_ld_f32(v->p, i) : (float)tcv_get(v, i);
    lua_rawgeti(L, 1, (lua_Integer)i + 1);
    float f = p8_num(L, -1);
    lua_pop(L, 1);
    return f;
}

/* in_poly(pts, x, y, [n]): pts is {x0, y0, x1, y1, ...} or an array(). n is the number of points (default: all). */
static int l_in_poly(lua_State *L) {
    tc_view v;
    int is_array = tc_array_view(L, 1, &v);
    if (!is_array && !lua_istable(L, 1)) return luaL_argerror(L, 1, "a table {x0, y0, x1, y1, ...} or an array() expected");
    float x = p8_num(L, 2), y = p8_num(L, 3);
    uint32_t fit = (is_array ? v.n : (uint32_t)lua_rawlen(L, 1)) / 2, n = fit;
    if (!lua_isnoneornil(L, 4)) { int32_t c = p8_i32(L, 4); n = c < 0 ? 0 : (uint32_t)c < fit ? (uint32_t)c : fit; }
    tc_in_poly_charge(n);
    int inside = 0;
    if (n >= 3) {
        const tc_view *pv = is_array ? &v : NULL;
        float px = poly_at(L, pv, 2 * (n - 1)), py = poly_at(L, pv, 2 * (n - 1) + 1);
        for (uint32_t i = 0; i < n; i++) {
            float cx = poly_at(L, pv, 2 * i), cy = poly_at(L, pv, 2 * i + 1);
            inside ^= tc_poly_cross(x, y, px, py, cx, cy);
            px = cx; py = cy;
        }
    }
    lua_pushboolean(L, inside);
    return 1;
}

void tc_algo_geom_open(lua_State *L) {
    static const luaL_Reg globals[] = {
        {"rot", l_rot}, {"polar", l_polar}, {"dist", l_dist}, {"dist2", l_dist2}, {"hypot", l_hypot}, {"unit", l_unit}, {"approach", l_approach}, {"round", l_round}, {"intercept", l_intercept},
        {"rect_hit", l_rect_hit}, {"circ_hit", l_circ_hit}, {"circ_rect", l_circ_rect}, {"seg_hit", l_seg_hit}, {"in_poly", l_in_poly}, {NULL, NULL}};
    lua_pushglobaltable(L);
    luaL_setfuncs(L, globals, 0);
    lua_pop(L, 1);
}
