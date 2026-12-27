/* The list is an array() of any kind. n is the number of records. */
#include "gfx_list.h"
#include "lua_algo.h"
#include "lua_array.h"

static tc_view list_arg(lua_State *L, int i) {
    tc_view v;
    if (!tc_array_view(L, i, &v)) luaL_argerror(L, i, "an array() expected");
    return v;
}

static uint32_t count(lua_State *L, int i) {
    const int32_t n = p8_i32(L, i);
    return n < 0 ? 0 : (uint32_t)n;
}

static int kind_arg(lua_State *L, int i) {
    static const char *const names[TC_DLIST_KINDS] = {"pset", "line", "rect", "rectfill", "circ", "circfill"};
    if (lua_type(L, i) == LUA_TSTRING) {
        const char *s = lua_tostring(L, i);
        for (int k = 0; k < TC_DLIST_KINDS; k++) if (strcmp(s, names[k]) == 0) return k;
    } else if (lua_isinteger(L, i)) {
        const lua_Integer k = lua_tointeger(L, i);
        if (k >= 0 && k < TC_DLIST_KINDS) return (int)k;
    }
    return luaL_argerror(L, i, "\"pset\", \"line\", \"rect\", \"rectfill\", \"circ\" or \"circfill\" expected");
}

static int l_drawlist(lua_State *L) {
    const int kind = kind_arg(L, 1);
    const tc_view v = list_arg(L, 2);
    const uint32_t n = count(L, 3);
    const int32_t stride = lua_isnoneornil(L, 4) ? tc_dlist_width(kind) : p8_i32(L, 4);
    if (stride < tc_dlist_width(kind)) return luaL_argerror(L, 4, "a record is at least as wide as the shape's fields (pset 2, line and rects 4, circles 3)");
    const int color = lua_isnoneornil(L, 5) ? -1 : p8_int(L, 5) & 15;
    const int dash = lua_isnoneornil(L, 6) ? 0 : p8_int(L, 6);
    lua_pushinteger(L, tc_dlist_draw(kind, &v, n, (uint32_t)stride, color, dash));
    return 1;
}

static int l_shapelist(lua_State *L) {
    const tc_view v = list_arg(L, 1);
    const int drawn = tc_dlist_shapes(&v, count(L, 2));
    if (drawn < 0) return luaL_argerror(L, 1, "a record has a kind outside 0..9 (SHAPE_*)");
    lua_pushinteger(L, drawn);
    return 1;
}

void tc_dlist_open(lua_State *L) {
    static const luaL_Reg globals[] = {{"drawlist", l_drawlist}, {"shapelist", l_shapelist}, {NULL, NULL}};
    static const struct { const char *name; int v; } consts[] = {   /* shapelist and the SHAPE_* constants exist only in Lua. The DLIST_* constants of both runtimes are in api.def. */
        {"SHAPE_PSET", TC_SHAPE_PSET}, {"SHAPE_LINE", TC_SHAPE_LINE}, {"SHAPE_RECT", TC_SHAPE_RECT}, {"SHAPE_RECTFILL", TC_SHAPE_RECTFILL}, {"SHAPE_CIRC", TC_SHAPE_CIRC},
        {"SHAPE_CIRCFILL", TC_SHAPE_CIRCFILL}, {"SHAPE_OVALFILL", TC_SHAPE_OVALFILL}, {"SHAPE_TRI", TC_SHAPE_TRI}, {"SHAPE_TRIFILL", TC_SHAPE_TRIFILL}, {"SHAPE_QUADFILL", TC_SHAPE_QUADFILL},
        {"SHAPE_OUTLINE", TC_SHAPE_OUTLINE}, {"SHAPE_PAPER", TC_SHAPE_PAPER}, {"SHAPE_HALO", TC_SHAPE_HALO}};
    lua_pushglobaltable(L);
    luaL_setfuncs(L, globals, 0);
    for (size_t k = 0; k < sizeof consts / sizeof consts[0]; k++) { lua_pushinteger(L, consts[k].v); lua_setfield(L, -2, consts[k].name); }
    lua_pop(L, 1);
}
