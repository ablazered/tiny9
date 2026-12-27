#include "lua_cols.h"
#include "lauxlib.h"
#include "lua_array.h"

tc_bytes tc_lua_bytes(lua_State *L, int i, int kind, const char *what) {
    tc_view v;
    tc_bytes b = {NULL, 0};
    if (!tc_array_view(L, i, &v) || v.kind != kind) luaL_argerror(L, i, what);
    b.p = v.p; b.len = (size_t)v.n * (size_t)tcv_size(kind);
    return b;
}

void tc_lua_camera(lua_State *L, int i, tc_cam *c) {
    tc_bytes raw = tc_lua_bytes(L, i, TC_AK_F32, "the camera: an array(41, \"f32\") expected");
    const char *why;
    if (tc_cam_parse(&raw, c, &why)) luaL_argerror(L, i, why);
}

/* terrain(h,p,n,pats,cam,[detail,m]). h: n*n f32 meters (row: north, column: east). p: n*n u8 ids 1..k. pats: 4*k u16. cam: 41 f32. */
static int l_terrain(lua_State *L) {
    tc_terrain_in in = {{NULL, 0}, {NULL, 0}, {NULL, 0}, {NULL, 0}, p8_int(L, 3), 0};
    tc_cam c;
    const char *why;
    in.h = tc_lua_bytes(L, 1, TC_AK_F32, "an array(n*n, \"f32\") of heights expected");
    in.mat = tc_lua_bytes(L, 2, TC_AK_U8, "an array(n*n, \"u8\") of material ids expected");
    in.pats = tc_lua_bytes(L, 4, TC_AK_U16, "an array(4*k, \"u16\") of patterns expected");
    tc_lua_camera(L, 5, &c);
    if (!lua_isnoneornil(L, 6)) { in.detail = tc_lua_bytes(L, 6, TC_AK_U8, "an array(m*m, \"u8\") expected"); in.m = p8_int(L, 7); }
    if (tc_terrain(&in, &c, &why)) return luaL_error(L, "%s", why);
    return 0;
}

/* planet(heights,surface,pats,cam). heights, surface: u8 arrays of cam gw*gh cells. Row 0 is at the south pole, column 0 at longitude -180. */
static int l_planet(lua_State *L) {
    tc_planet_in in;
    tc_cam c;
    const char *why;
    in.h = tc_lua_bytes(L, 1, TC_AK_U8, "an array(gw*gh, \"u8\") of height levels expected");
    in.mat = tc_lua_bytes(L, 2, TC_AK_U8, "an array(gw*gh, \"u8\") of material ids expected");
    in.pats = tc_lua_bytes(L, 3, TC_AK_U16, "an array(4*k, \"u16\") of patterns expected");
    tc_lua_camera(L, 4, &c);
    if (tc_planet(&in, &c, &why)) return luaL_error(L, "%s", why);
    return 0;
}

static int l_terrain_top(lua_State *L) { lua_pushinteger(L, tc_col_top(p8_int(L, 1))); return 1; }
static int l_terrain_dist(lua_State *L) { lua_pushinteger(L, p8_c_terrain_dist(p8_int(L, 1))); return 1; }

/* cam_project(cam,gx,gz,h) returns sx,sy,depth, or nil behind the camera. gx,gz: cells, like the camera position. h: meters above datum. */
static int l_cam_project(lua_State *L) {
    tc_cam c;
    float sx, sy, z;
    tc_lua_camera(L, 1, &c);
    if (!tc_cam_project(&c, p8_num(L, 2), p8_num(L, 3), p8_num(L, 4), &sx, &sy, &z)) { lua_pushnil(L); return 1; }
    p8_push(L, sx); p8_push(L, sy); p8_push(L, z);
    return 3;
}

void tc_cols_open(lua_State *L) {
    static const luaL_Reg funcs[] = {{"terrain", l_terrain}, {"planet", l_planet}, {"terrain_top", l_terrain_top}, {"terrain_dist", l_terrain_dist}, {"cam_project", l_cam_project}, {NULL, NULL}};
    lua_pushglobaltable(L);
    luaL_setfuncs(L, funcs, 0);
    lua_pop(L, 1);
}
