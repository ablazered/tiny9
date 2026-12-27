/* A grid is an array() and its width. Cell (x, y) is grid[y * w + x], counted from 0. A nonzero cell is a wall. */
#include "lua_algo.h"
#include "lua_array.h"

enum { MAX_CELLS = 1 << 24 };

static tc_view array_at(lua_State *L, int i) {
    tc_view v;
    if (!tc_array_view(L, i, &v)) luaL_argerror(L, i, "an array expected");
    return v;
}

static int width_at(lua_State *L, int i, const tc_view *grid) {
    int w = p8_i32(L, i);
    if (w < 1) luaL_argerror(L, i, "the width of the grid (1 or more) expected");
    if (grid->n > MAX_CELLS) luaL_argerror(L, i, "the grid is too big (16777216 cells at most)");
    return w;
}

static int32_t *scratch_ints(lua_State *L, size_t count) { return tc_algo_scratch(L, count * sizeof(int32_t)); }

static const tc_view *optional_cost(lua_State *L, int i, tc_view *store, int cells) {
    if (lua_isnoneornil(L, i)) return NULL;
    *store = array_at(L, i);
    if (store->n < (uint32_t)cells) luaL_argerror(L, i, "the cost array is smaller than the grid");
    return store;
}

static int a_flood(lua_State *L) {
    tc_view a = array_at(L, 1);
    int w = width_at(L, 2, &a), cells = w * (int)(a.n / (uint32_t)w);
    tc_cell v = {p8_i32(L, 5), p8_num(L, 5)};
    int32_t *stack = scratch_ints(L, (size_t)cells);
    int n = tc_flood(&a, w, p8_i32(L, 3), p8_i32(L, 4), &v, tc_algo_flag(L, 6), stack);
    lua_pushinteger(L, n);
    return 1;
}

static int a_distmap(lua_State *L) {
    tc_view out = array_at(L, 1), grid = array_at(L, 2), cost;
    int w = width_at(L, 3, &grid), cells = w * (int)(grid.n / (uint32_t)w);
    if (out.n < (uint32_t)cells) return luaL_argerror(L, 1, "the output array is smaller than the grid");
    const tc_view *c = optional_cost(L, 7, &cost, cells);
    int32_t *scratch = scratch_ints(L, 4 * (size_t)cells);
    int n = tc_distmap(&out, &grid, c, w, p8_i32(L, 4), p8_i32(L, 5), tc_algo_flag(L, 6), scratch);
    lua_pushinteger(L, n);
    return 1;
}

static int l_astar(lua_State *L) {
    tc_view grid = array_at(L, 1), cost;
    int w = width_at(L, 2, &grid), cells = w * (int)(grid.n / (uint32_t)w);
    const tc_view *c = optional_cost(L, 8, &cost, cells);
    int32_t *scratch = scratch_ints(L, 4 * (size_t)cells);
    int n = tc_astar(&grid, c, w, p8_i32(L, 3), p8_i32(L, 4), p8_i32(L, 5), p8_i32(L, 6), tc_algo_flag(L, 7), scratch);
    if (!n) { lua_pushnil(L); return 1; }
    lua_createtable(L, n, 0);
    for (int i = 0; i < n; i++) {
        int cell = scratch[3 * (size_t)cells + (size_t)i];
        lua_createtable(L, 2, 0);
        lua_pushinteger(L, cell % w); lua_rawseti(L, -2, 1);
        lua_pushinteger(L, cell / w); lua_rawseti(L, -2, 2);
        lua_rawseti(L, -2, i + 1);
    }
    return 1;
}

static int l_raycast(lua_State *L) {
    tc_view grid = array_at(L, 1);
    int w = width_at(L, 2, &grid);
    tc_ray_hit hit;
    float maxd = lua_isnoneornil(L, 7) ? 1e30f : p8_num(L, 7);
    if (!tc_raycast(&grid, w, p8_num(L, 3), p8_num(L, 4), p8_num(L, 5), p8_num(L, 6), maxd, &hit)) { lua_pushnil(L); return 1; }
    p8_push(L, hit.dist);
    lua_pushinteger(L, hit.cx);
    lua_pushinteger(L, hit.cy);
    lua_pushinteger(L, hit.side);
    p8_push(L, hit.u);
    return 5;
}

static int l_fov(lua_State *L) {
    tc_view opaque = array_at(L, 1), out = array_at(L, 6);
    int w = width_at(L, 2, &opaque), cells = w * (int)(opaque.n / (uint32_t)w);
    if (out.n < (uint32_t)cells) return luaL_argerror(L, 6, "the output array is smaller than the grid");
    int radius = p8_i32(L, 5);
    if (radius > TC_FOV_MAX_RADIUS) { p8_note("fov-radius", "fov: the radius is limited to 64"); }
    int n = tc_fov(&opaque, &out, w, p8_i32(L, 3), p8_i32(L, 4), radius);
    lua_pushinteger(L, n);
    return 1;
}

static float field(lua_State *L, const char *name, const char *alt, int k) {
    lua_getfield(L, -1, name);
    if (lua_isnil(L, -1) && alt) { lua_pop(L, 1); lua_getfield(L, -1, alt); }
    if (lua_isnil(L, -1)) { lua_pop(L, 1); lua_rawgeti(L, -1, k); }
    float f = p8_num(L, -1);
    lua_pop(L, 1);
    return f;
}

static uint32_t read_list(lua_State *L, int idx, tc_box *out) {
    uint32_t n = (uint32_t)luaL_len(L, idx);
    for (uint32_t i = 0; i < n; i++) {
        lua_rawgeti(L, idx, (lua_Integer)i + 1);
        out[i] = (tc_box){0, 0, 0, 0};
        if (lua_istable(L, -1)) out[i] = (tc_box){field(L, "x", NULL, 1), field(L, "y", NULL, 2), field(L, "w", "width", 3), field(L, "h", "height", 4)};
        lua_pop(L, 1);
    }
    return n;
}

static uint32_t read_arrays(lua_State *L, int first, tc_box *out) {
    tc_view v[4];
    uint32_t n = UINT32_MAX;
    for (int k = 0; k < 4; k++) { v[k] = array_at(L, first + k); n = v[k].n < n ? v[k].n : n; }
    for (uint32_t i = 0; i < n; i++) {
        float f[4];
        for (int k = 0; k < 4; k++) {
            if (v[k].kind == TC_AK_F32) memcpy(&f[k], v[k].p + 4 * (size_t)i, 4); else f[k] = (float)tcv_get(&v[k], i);
        }
        out[i] = (tc_box){f[0], f[1], f[2], f[3]};
    }
    return n;
}

static uint32_t count_in(lua_State *L, int arg) {
    if (lua_istable(L, arg)) return (uint32_t)luaL_len(L, arg);
    tc_view v = array_at(L, arg);
    return v.n;
}

static int l_overlaps(lua_State *L) {
    int arrays = lua_type(L, 1) == LUA_TUSERDATA, two = arrays ? lua_gettop(L) >= 8 : lua_istable(L, 2);
    uint32_t na = count_in(L, 1), nb = two ? count_in(L, arrays ? 5 : 2) : 0;
    if (na > MAX_CELLS || nb > MAX_CELLS) return luaL_error(L, "overlaps: too many boxes");
    uint32_t n = na + nb;
    uint8_t *mem = tc_algo_scratch(L, (size_t)n * sizeof(tc_box) + tc_overlaps_scratch(n));
    tc_box *r = (tc_box *)mem;
    void *scratch = mem + (size_t)n * sizeof(tc_box);
    if (arrays) { na = read_arrays(L, 1, r); nb = two ? read_arrays(L, 5, r + na) : 0; }
    else { na = read_list(L, 1, r); nb = two ? read_list(L, 2, r + na) : 0; }
    n = na + nb;
    uint32_t found = tc_overlaps(r, n, two ? (int64_t)na : -1, NULL, TC_OVERLAP_MAX_PAIRS, scratch);
    uint64_t *pairs = lua_newuserdatauv(L, (size_t)found * sizeof(uint64_t) + 8, 0);
    tc_overlaps(r, n, two ? (int64_t)na : -1, pairs, found, scratch);
    if (found >= TC_OVERLAP_MAX_PAIRS) p8_note("overlaps-cap", "overlaps: more than 4096 pairs; the rest are dropped");
    const lua_Integer base = arrays ? 0 : 1;
    lua_createtable(L, (int)found, 0);
    for (uint32_t k = 0; k < found; k++) {
        lua_createtable(L, 2, 0);
        lua_pushinteger(L, (lua_Integer)(pairs[k] >> 32) + base); lua_rawseti(L, -2, 1);
        lua_pushinteger(L, (lua_Integer)(pairs[k] & 0xffffffffu) + base); lua_rawseti(L, -2, 2);
        lua_rawseti(L, -2, (lua_Integer)k + 1);
    }
    return 1;
}

void tc_algo_grid_open(lua_State *L) {
    static const luaL_Reg globals[] = {{"astar", l_astar}, {"raycast", l_raycast}, {"fov", l_fov}, {"overlaps", l_overlaps}, {NULL, NULL}};
    static const luaL_Reg methods[] = {{"flood", a_flood}, {"distmap", a_distmap}, {NULL, NULL}};
    lua_pushglobaltable(L);
    luaL_setfuncs(L, globals, 0);
    lua_pop(L, 1);
    tc_algo_add_methods(L, methods);
}
