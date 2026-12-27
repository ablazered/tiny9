/* Lua bindings of sheet.h. Arguments follow p8.h: a missing argument is 0, fractions are floored. */
#include "lua_sheet.h"
#include <string.h>
#include "lauxlib.h"
#include "algo_cost.h"
#include "gfx_cost.h"
#include "lua_array.h"
#include "lua_blob.h"
#include "p8.h"
#include "sheet.h"
#include "tc.h"

static int has(lua_State *L, int i) { return !lua_isnoneornil(L, i); }

static const uint8_t *source(lua_State *L, int idx, size_t *len) {
    uint32_t n;
    const uint8_t *p;
    if (lua_type(L, idx) == LUA_TSTRING) return (const uint8_t *)lua_tolstring(L, idx, len);
    if ((p = tc_blob_bytes(L, idx, &n)) == NULL) p = tc_array_bytes(L, idx, &n);
    *len = n;
    return p;
}

static int check(lua_State *L, int arg, int rc) {
    if (rc == SHEET_BAD_ARGS) return luaL_argerror(L, arg, "size out of range (sheets: 1..4096 per side, 1048576 pixels, 65536 tiles; maps: 524288 cells)");
    if (rc == SHEET_NO_MEMORY) return luaL_error(L, "not enough memory for the sheet or map");
    return 0;
}

static int push_sheet(lua_State *L) {
    const tc_sheet *s = tc_sheet_current();
    lua_pushinteger(L, tc_sheet_index());
    lua_pushinteger(L, s ? s->w : 0); lua_pushinteger(L, s ? s->h : 0); lua_pushinteger(L, s ? s->tw : 0); lua_pushinteger(L, s ? s->th : 0);
    return 5;
}

static const uint8_t *from_offset(lua_State *L, const uint8_t *p, size_t *n, int arg) {
    lua_Integer off = has(L, arg) ? p8_i32(L, arg) : 0;
    if (off < 0 || (size_t)off > *n) { luaL_argerror(L, arg, "offset outside the bytes"); return NULL; }
    *n -= (size_t)off;
    return p + off;
}

static int l_sheet(lua_State *L) {
    if (!has(L, 1)) return push_sheet(L);
    int i = p8_int(L, 1), rc;
    if (lua_type(L, 2) == LUA_TNUMBER) rc = tc_sheet_create(i, p8_int(L, 2), p8_int(L, 3), p8_int(L, 4), p8_int(L, 5));
    else if (has(L, 2)) {
        size_t n;
        const uint8_t *p = source(L, 2, &n);
        if (!p) return luaL_argerror(L, 2, "a string, an array or a data() blob expected");
        p = from_offset(L, p, &n, 7);
        rc = tc_sheet_load(i, p, n, p8_int(L, 3), p8_int(L, 4), p8_int(L, 5), p8_int(L, 6));
    } else rc = tc_sheet_select(i);
    check(L, 1, rc);
    return push_sheet(L);
}

static int l_spr(lua_State *L) {
    if (lua_type(L, 1) == LUA_TUSERDATA && lua_isfunction(L, lua_upvalueindex(1))) {
        int n = lua_gettop(L);
        lua_pushvalue(L, lua_upvalueindex(1));
        lua_insert(L, 1);
        lua_call(L, n, 0);
        return 0;
    }
    int f = lua_type(L, 4) == LUA_TNUMBER ? 6 : 4;
    p8_sheet_pen();
    tc_sheet_spr(p8_int(L, 1), p8_int(L, 2), p8_int(L, 3), has(L, 4) ? p8_num(L, 4) : 1.0f, has(L, 5) ? p8_num(L, 5) : 1.0f, lua_toboolean(L, f), lua_toboolean(L, f + 1));
    return 0;
}

static int l_sspr(lua_State *L) {
    int sw = p8_int(L, 3), sh = p8_int(L, 4);
    p8_sheet_pen();
    tc_sheet_sspr(p8_int(L, 1), p8_int(L, 2), sw, sh, p8_int(L, 5), p8_int(L, 6), has(L, 7) ? p8_int(L, 7) : sw, has(L, 8) ? p8_int(L, 8) : sh,
                  lua_toboolean(L, 9), lua_toboolean(L, 10));
    return 0;
}

static int l_sprlist(lua_State *L) {
    tc_view v;
    int n = p8_int(L, 2);
    if (!tc_array_view(L, 1, &v) || v.kind != TC_AK_F32) return luaL_argerror(L, 1, "an f32 array() expected");
    if (n < 0 || (uint32_t)n > v.n / TC_SPRLIST_FIELDS) return luaL_argerror(L, 2, "more records than the array holds (11 numbers each)");
    p8_sheet_pen();
    tc_sheet_sprlist((const float *)v.p, n);
    return 0;
}

static int l_map(lua_State *L) {
    int mw, mh, cx = p8_int(L, 1), cy = p8_int(L, 2);
    tc_map_dims(&mw, &mh);
    p8_sheet_pen();
    tc_sheet_map(cx, cy, p8_int(L, 3), p8_int(L, 4), has(L, 5) ? p8_int(L, 5) : mw - cx, has(L, 6) ? p8_int(L, 6) : mh - cy, p8_int(L, 7));
    return 0;
}

static int l_tline(lua_State *L) {
    if (lua_gettop(L) == 1) { tc_sheet_tline_bits(p8_int(L, 1)); return 0; }
    tc_sheet_tline(p8_int(L, 1), p8_int(L, 2), p8_int(L, 3), p8_int(L, 4), p8_num(L, 5), p8_num(L, 6), p8_num(L, 7), p8_num(L, 8), has(L, 7), p8_int(L, 9));
    return 0;
}

static int l_sget(lua_State *L) { lua_pushinteger(L, tc_sheet_get(p8_int(L, 1), p8_int(L, 2))); return 1; }
static int l_sset(lua_State *L) { tc_sheet_set(p8_int(L, 1), p8_int(L, 2), has(L, 3) ? p8_int(L, 3) : SHEET_INK); return 0; }
static int l_mget(lua_State *L) { lua_pushinteger(L, tc_map_get(p8_int(L, 1), p8_int(L, 2))); return 1; }
static int l_mset(lua_State *L) { tc_map_set(p8_int(L, 1), p8_int(L, 2), p8_int(L, 3)); return 0; }

static int l_fget(lua_State *L) {
    int v = tc_sheet_flags(p8_int(L, 1));
    if (has(L, 2)) lua_pushboolean(L, (v >> (p8_int(L, 2) & 7)) & 1);
    else lua_pushinteger(L, v);
    return 1;
}

static int l_fset(lua_State *L) {
    int n = p8_int(L, 1);
    if (!lua_isnumber(L, 2) && (lua_type(L, 2) == LUA_TSTRING || lua_type(L, 2) == LUA_TUSERDATA)) {
        size_t len;
        const uint8_t *p = source(L, 2, &len);
        if (!p) return luaL_argerror(L, 2, "a number, a string, an array or a data() blob expected");
        p = from_offset(L, p, &len, 3);
        for (size_t k = 0; k < len && (!has(L, 4) || (lua_Integer)k < p8_i32(L, 4)); k++) tc_sheet_set_flags(n + (int)k, p[k]);
        tc_chip_acc.lua_ops += 4 + (uint32_t)len / 64;
        return 0;
    }
    if (!has(L, 3)) { tc_sheet_set_flags(n, p8_int(L, 2) & 255); return 0; }
    int bit = 1 << (p8_int(L, 2) & 7), v = tc_sheet_flags(n);
    tc_sheet_set_flags(n, lua_toboolean(L, 3) ? v | bit : v & ~bit);
    return 0;
}

static int l_palt(lua_State *L) {            /* palt(bits): a set bit 15 - c makes color c transparent. */
    if (!has(L, 1)) { tc_sheet_palt_reset(); return 0; }
    if (!has(L, 2)) {
        int b = p8_int(L, 1);
        tc_sheet_palt(SHEET_CLEAR, (b >> 15) & 1); tc_sheet_palt(SHEET_PAPER, (b >> 14) & 1); tc_sheet_palt(SHEET_INK, (b >> 8) & 1);
        return 0;
    }
    tc_sheet_palt(tc_sheet_class(p8_int(L, 1) & 15), lua_toboolean(L, 2));
    return 0;
}

static int l_fsetr(lua_State *L) {
    int a = p8_int(L, 1), b = p8_int(L, 2);
    for (int n = a; n <= b && n - a < TC_SHEET_MAX_TILES; n++) tc_sheet_set_flags(n, p8_int(L, 3) & 255);
    tc_chip_acc.lua_ops += 4 + (uint32_t)(b >= a ? (b - a) / 64 : 0);
    return 0;
}

static int l_sheetop(lua_State *L) {
    static const char *const OPS[] = {"and", "or", "andnot", "xor", "copy", "fill", NULL};
    int op = luaL_checkoption(L, 1, NULL, OPS), src = has(L, 8) ? p8_int(L, 8) : -1;
    if (op == SHEET_OP_COPY + 1) {
        int n = tc_sheet_fill(p8_int(L, 2), p8_int(L, 3), p8_int(L, 4), p8_int(L, 5), has(L, 6) ? p8_int(L, 6) : SHEET_INK);
        tc_algo_units((uint64_t)n * TC_ALGO_SHEET_FILL_PIXEL);
        return 0;
    }
    if (src >= TC_SHEETS) return luaL_argerror(L, 8, "no such sheet");
    int n = tc_sheet_op(op, p8_int(L, 2), p8_int(L, 3), p8_int(L, 4), p8_int(L, 5), p8_int(L, 6), p8_int(L, 7), src);
    tc_algo_units((uint64_t)n * TC_ALGO_SHEET_OP_PIXEL);
    return 0;
}

static int l_scount(lua_State *L) {
    int w = p8_int(L, 3), h = p8_int(L, 4);
    lua_pushinteger(L, tc_sheet_count(p8_int(L, 1), p8_int(L, 2), w, h));
    tc_algo_units((uint64_t)(w > 0 && h > 0 ? (long)w * h : 0) * TC_ALGO_SHEET_COUNT_PIXEL);
    return 1;
}

static int l_mapsel(lua_State *L) { return check(L, 1, tc_map_select(p8_int(L, 1))); }
static int l_map_size(lua_State *L) { check(L, 1, tc_map_size(p8_int(L, 1), p8_int(L, 2))); return 0; }

static int l_mapload(lua_State *L) {         /* src holds little-endian u16 cells, row by row, from byte `offset` */
    size_t n;
    const uint8_t *p = source(L, 2, &n);
    if (!p) return luaL_argerror(L, 2, "a string, an array or a data() blob expected");
    p = from_offset(L, p, &n, 5);
    check(L, 1, tc_map_load(p8_int(L, 1), p, n, p8_int(L, 3), p8_int(L, 4)));
    return 0;
}

static int l_animtile(lua_State *L) {
    int n = has(L, 1) ? p8_int(L, 1) : -1;
    tc_sheet_animtile(n, has(L, 2) ? p8_int(L, 2) : n);
    return 0;
}

static int l_sheetedge(lua_State *L) { tc_sheet_set_edge(has(L, 1) ? p8_int(L, 1) : SHEET_CLEAR); return 0; }

static int l_sheetpack(lua_State *L) {
    const tc_sheet *s = tc_sheet_current();
    int x = has(L, 1) ? p8_int(L, 1) : 0, y = has(L, 2) ? p8_int(L, 2) : 0, w = has(L, 3) ? p8_int(L, 3) : s ? s->w : 0, h = has(L, 4) ? p8_int(L, 4) : s ? s->h : 0;
    if (!s || w < 1 || h < 1 || (long)w * h > TC_SHEET_MAX_PIXELS) return luaL_error(L, "sheetpack: the size must be 1..%d pixels", TC_SHEET_MAX_PIXELS);
    luaL_Buffer b;
    uint8_t *out = (uint8_t *)luaL_buffinitsize(L, &b, 2 * (size_t)((w + 7) / 8) * (size_t)h);
    size_t n = tc_sheet_pack(out, x, y, w, h);
    luaL_pushresultsize(&b, n);
    return 1;
}

/* Wall bitmap for gridview: w columns of ceil(h / 8) bytes. The top row is the most significant bit. Ink is 1, paper and clear are 0. */
static int l_sheetcols(lua_State *L) {
    tc_view v;
    if (!tc_array_view(L, 1, &v) || v.kind != TC_AK_U8) return luaL_argerror(L, 1, "an array(n, \"u8\") expected");
    const tc_sheet *s = tc_sheet_current();
    int off = p8_int(L, 2), x = p8_int(L, 3), y = p8_int(L, 4), w = p8_int(L, 5), h = p8_int(L, 6);
    size_t cb = (size_t)((h + 7) / 8), n = (size_t)w * cb;
    if (!s || w < 1 || h < 1 || w > 256 || h > 256) return luaL_error(L, "sheetcols: w and h must be 1..256");
    if (off < 0 || (size_t)off + n > v.n) return luaL_error(L, "sheetcols: the array holds %d bytes, %d are needed at %d", (int)v.n, (int)n, off);
    memset(v.p + off, 0, n);
    for (int c = 0; c < w; c++) for (int r = 0; r < h; r++) if (tc_sheet_get(x + c, y + r) == SHEET_INK) v.p[(size_t)off + (size_t)c * cb + (size_t)(r >> 3)] |= (uint8_t)(0x80 >> (r & 7));
    tc_chip_acc.pixels += (uint32_t)(w * h) * TC_COST_SHEETCOLS_PIXEL;
    lua_pushinteger(L, (lua_Integer)n);
    return 1;
}

static int l_grab(lua_State *L) {
    int n = tc_sheet_grab(p8_int(L, 1), p8_int(L, 2), p8_int(L, 3), p8_int(L, 4), p8_int(L, 5), p8_int(L, 6), p8_int(L, 7));
    if (n < 0) return luaL_error(L, "grab: sheet %d does not exist (make it with sheet(i, w, h)) or is the target", p8_int(L, 1));
    return 0;
}

static int l_target(lua_State *L) {          /* cls(0) on a target sheet clears to transparent. A new target resets the camera and the clip. */
    if (tc_sheet_target(has(L, 1) ? p8_int(L, 1) : -1) != SHEET_OK) return luaL_error(L, "target: sheet %d does not exist (make it with sheet(i, w, h))", p8_int(L, 1));
    return 0;
}

static int l_font_sheet(lua_State *L) {
    int i = p8_int(L, 1);
    if (tc_sheet_font(i, p8_int(L, 2)) != TC_FONT_SHEET) return luaL_error(L, "font_sheet(i, first): sheet %d must exist (sheet(i, w, h, tw, th)) with tiles at most 8 wide and 32 high", i);
    lua_pushinteger(L, TC_FONT_SHEET);
    return 1;
}

static int l_mapmask(lua_State *L) { tc_map_set_mask(has(L, 1) ? p8_int(L, 1) : 0xFFFF); return 0; }
static int l_mapwrap(lua_State *L) { tc_map_set_wrap((lua_toboolean(L, 1) ? 1 : 0) | (lua_toboolean(L, 2) ? 2 : 0)); return 0; }

static int l_mapmove(lua_State *L) {
    float v[6], out[4];
    for (int i = 0; i < 6; i++) v[i] = p8_num(L, i + 1);
    tc_map_move(v, p8_int(L, 7), has(L, 8) ? p8_int(L, 8) : -1, out);
    for (int i = 0; i < 4; i++) p8_push(L, out[i]);
    return 4;
}

void tc_sheet_open(lua_State *L) {
    static const luaL_Reg funcs[] = {
        {"sheet", l_sheet}, {"sspr", l_sspr}, {"sprlist", l_sprlist}, {"tline", l_tline}, {"map", l_map}, {"sget", l_sget}, {"sset", l_sset}, {"mget", l_mget}, {"mset", l_mset}, {"fget", l_fget}, {"fset", l_fset},
        {"palt", l_palt}, {"sheetop", l_sheetop}, {"scount", l_scount}, {"fsetr", l_fsetr}, {"sheetedge", l_sheetedge}, {"sheetpack", l_sheetpack}, {"sheetcols", l_sheetcols}, {"grab", l_grab}, {"target", l_target}, {"font_sheet", l_font_sheet}, {"mapmask", l_mapmask}, {"mapwrap", l_mapwrap}, {"mapmove", l_mapmove}, {"mapsel", l_mapsel}, {"map_size", l_map_size}, {"mapload", l_mapload}, {"animtile", l_animtile},
        {NULL, NULL}};
    lua_pushglobaltable(L);
    lua_getfield(L, -1, "spr");
    lua_pushcclosure(L, l_spr, 1);
    lua_setfield(L, -2, "spr");
    luaL_setfuncs(L, funcs, 0);
    lua_pop(L, 1);
}
