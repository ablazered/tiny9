#include "lua_grid.h"
#include "lauxlib.h"
#include "lua_array.h"

static void load(lua_State *L, int i, tc_grid *g) {
    g->cells = tc_lua_bytes(L, i, TC_AK_F32, "an array(w*h*2, \"f32\") of floor and ceiling heights expected");
    g->mats = tc_lua_bytes(L, i + 1, TC_AK_U8, "an array(w*h*6, \"u8\") of material ids expected");
    g->w = p8_int(L, i + 2); g->h = g->w > 0 ? (int)(g->cells.len / 8 / (size_t)g->w) : 0;
}
static void portals(lua_State *L, int i, tc_grid *g) { g->portals = lua_isnoneornil(L, i) ? (tc_bytes){NULL, 0} : tc_lua_bytes(L, i, TC_AK_F32, "an array(18*pairs, \"f32\") of portals expected"); }
static void checked(lua_State *L, const tc_grid *g) { const char *why; if (tc_grid_check(g, &why)) luaL_error(L, "%s", why); }

/* gridspr reuses the arrays of the last gridview. A registry table holds the arrays until the next gridview, even if the program drops them. */
static const char held_key;
static void hold(lua_State *L) {
    static const int args[] = { 1, 2, 5, 8 };
    if (lua_rawgetp(L, LUA_REGISTRYINDEX, &held_key) != LUA_TTABLE) { lua_pop(L, 1); lua_createtable(L, 4, 0); lua_pushvalue(L, -1); lua_rawsetp(L, LUA_REGISTRYINDEX, &held_key); }
    for (int i = 0; i < 4; i++) { if (lua_isnone(L, args[i])) lua_pushboolean(L, 0); else lua_pushvalue(L, args[i]); lua_rawseti(L, -2, i + 1); }
    lua_pop(L, 1);
}

static int l_gridview(lua_State *L) {
    tc_grid g = {{NULL, 0}, {NULL, 0}, {NULL, 0}, {NULL, 0}, 0, 0, {NULL, 0}, {NULL, 0}, NULL, 0, NULL};
    tc_cam c;
    tc_view sv;
    const char *why;
    load(L, 1, &g);
    g.pats = tc_lua_bytes(L, 4, TC_AK_U16, "an array(4*k, \"u16\") of patterns expected");
    portals(L, 5, &g);
    tc_lua_camera(L, 6, &c);
    if (!lua_isnoneornil(L, 7)) g.tex = tc_lua_bytes(L, 7, TC_AK_U8, "an array(n, \"u8\") of wall bitmaps expected");
    if (!lua_isnoneornil(L, 8)) g.panels = tc_lua_bytes(L, 8, TC_AK_F32, "an array(8*n, \"f32\") of panels expected");
    if (!lua_isnoneornil(L, 9)) {
        if (!tc_array_view(L, 9, &sv) || sv.kind != TC_AK_U8) return luaL_argerror(L, 9, "an array(w*h, \"u8\") for the cells seen expected");
        g.seen = (uint8_t *)sv.p; g.nseen = sv.n;
    }
    lua_settop(L, 9);
    hold(L);
    if (tc_gridview(&g, &c, &why)) return luaL_error(L, "%s", why);
    return 0;
}

static int l_gridspr(lua_State *L) {
    tc_bytes b = tc_lua_bytes(L, 1, TC_AK_F32, "an array of f32 sprite records expected");
    tc_cam c;
    int n = p8_int(L, 2);
    tc_lua_camera(L, 3, &c);
    if (n < 0 || (size_t)n * GRID_SPR_FIELDS * 4 > b.len) return luaL_argerror(L, 2, "more records than the list holds");
    float rec[GRID_SPR_FIELDS];
    for (int i = 0; i < n; i++) { memcpy(rec, b.p + (size_t)i * sizeof rec, sizeof rec); tc_gridspr(rec, 1, &c); }   /* a copy: the array may be unaligned */
    return 0;
}

static void push_all(lua_State *L, const float *o, int n) { for (int i = 0; i < n; i++) p8_push(L, o[i]); }
static void put_out(lua_State *L, int i, const float *o, int n) {
    tc_view v;
    if (lua_isnoneornil(L, i)) return;
    if (!tc_array_view(L, i, &v) || v.kind != TC_AK_F32 || v.n < (uint32_t)n) luaL_argerror(L, i, "an array(16, \"f32\") expected");
    memcpy(v.p, o, (size_t)n * 4);
}

/* grid_ray returns face + 1 (0: no hit), distance, cx, cz, x, z, h, crossings, key, u */
static int l_grid_ray(lua_State *L) {
    tc_grid g = {{NULL, 0}, {NULL, 0}, {NULL, 0}, {NULL, 0}, 0, 0, {NULL, 0}, {NULL, 0}, NULL, 0, NULL};
    float o[GRID_OUT_FIELDS];
    const char *why;
    load(L, 1, &g); portals(L, 4, &g); checked(L, &g);
    if (!lua_isnoneornil(L, 13)) g.panels = tc_lua_bytes(L, 13, TC_AK_F32, "an array(8*n, \"f32\") of panels expected");
    if (tc_grid_ray_panels(&g, &why)) return luaL_error(L, "%s", why);
    tc_grid_ray(&g, p8_num(L, 5), p8_num(L, 6), p8_num(L, 7), p8_num(L, 8), p8_num(L, 9), p8_num(L, 10), p8_num(L, 11), o);
    put_out(L, 12, o, GRID_OUT_FIELDS);
    push_all(L, o, 10);
    return 10;
}

static int chain(lua_State *L, int i, float *sides) {
    tc_view v;
    int n = 0;
    if (lua_isnumber(L, i)) { sides[0] = p8_num(L, i); return 1; }
    if (tc_array_view(L, i, &v)) {
        for (; n < (int)v.n && n < GRID_MAX_RECURSE; n++) { float f; memcpy(&f, v.p + 4 * n, 4); sides[n] = f; }
        return n;
    }
    luaL_checktype(L, i, LUA_TTABLE);
    for (; n < GRID_MAX_RECURSE; n++) { lua_rawgeti(L, i, n + 1); if (lua_isnil(L, -1)) { lua_pop(L, 1); break; } sides[n] = p8_num(L, -1); lua_pop(L, 1); }
    return n;
}

static int l_portal_transform(lua_State *L) {
    tc_grid g = {{NULL, 0}, {NULL, 0}, {NULL, 0}, {NULL, 0}, 0, 0, {NULL, 0}, {NULL, 0}, NULL, 0, NULL};
    float sides[GRID_MAX_RECURSE], o[5];
    load(L, 1, &g); portals(L, 4, &g); checked(L, &g);
    int n = chain(L, 5, sides);
    if (tc_grid_transform(&g, sides, n, lua_toboolean(L, 6), p8_int(L, 7), p8_num(L, 8), p8_num(L, 9), p8_num(L, 10), o)) return luaL_error(L, "portal_transform: a side outside the portal list");
    push_all(L, o, 5);
    return 5;
}

static int l_grid_project(lua_State *L) {
    tc_grid g = {{NULL, 0}, {NULL, 0}, {NULL, 0}, {NULL, 0}, 0, 0, {NULL, 0}, {NULL, 0}, NULL, 0, NULL};
    tc_cam c;
    float sides[GRID_MAX_RECURSE], o[4];
    load(L, 1, &g); portals(L, 4, &g); checked(L, &g);
    tc_lua_camera(L, 5, &c);
    int n = chain(L, 6, sides), r = tc_grid_project(&g, &c, sides, n, p8_num(L, 7), p8_num(L, 8), p8_num(L, 9), o);
    if (r < 0) return luaL_error(L, "grid_project: a side outside the portal list");
    if (!r) { lua_pushnil(L); return 1; }
    push_all(L, o, 4);
    return 4;
}

void tc_grid_open(lua_State *L) {
    static const luaL_Reg funcs[] = {{"gridview", l_gridview}, {"gridspr", l_gridspr}, {"grid_ray", l_grid_ray}, {"portal_transform", l_portal_transform}, {"grid_project", l_grid_project}, {NULL, NULL}};
    lua_pushglobaltable(L);
    luaL_setfuncs(L, funcs, 0);
    lua_pop(L, 1);
}
