#include <math.h>
#include <string.h>
#include "p8.h"
#include "blit.h"
#include "lua_array.h"
#include "sheet.h"
#include "tc.h"

static int has(lua_State *L, int i) { return !lua_isnoneornil(L, i); }
static void pen_from(lua_State *L, int i) { if (has(L, i)) p8_set_pen(p8_int(L, i)); }

static int g_tri(lua_State *L) {
    int v[6];
    for (int i = 0; i < 6; i++) v[i] = p8_int(L, i + 1);
    pen_from(L, 7);
    p8_c_tri(v[0], v[1], v[2], v[3], v[4], v[5]);
    return 0;
}

static int g_trifill(lua_State *L) {
    int v[6];
    for (int i = 0; i < 6; i++) v[i] = p8_int(L, i + 1);
    pen_from(L, 7);
    p8_c_trifill(v[0], v[1], v[2], v[3], v[4], v[5]);
    return 0;
}

static int vertices(lua_State *L, int idx, int limit, int32_t out[2 * TC_POLY_MAX]) {
    tc_view v;
    size_t len;
    int n = 0, max = 2 * limit;
    if (lua_type(L, idx) == LUA_TTABLE) {
        int count = (int)luaL_len(L, idx);
        for (int i = 1; i <= count && i <= max; i++) { lua_geti(L, idx, i); out[n++] = p8_i32(L, -1); lua_pop(L, 1); }
    } else if (tc_array_view(L, idx, &v)) {
        for (uint32_t i = 0; i < v.n && n < max; i++) out[n++] = tcv_get(&v, i);
    } else if (lua_type(L, idx) == LUA_TSTRING) {
        const char *s = lua_tolstring(L, idx, &len);
        for (size_t i = 0; i + 4 <= len && n < max; i += 4)
            out[n++] = (int32_t)((uint32_t)(uint8_t)s[i] | (uint32_t)(uint8_t)s[i + 1] << 8 | (uint32_t)(uint8_t)s[i + 2] << 16 | (uint32_t)(uint8_t)s[i + 3] << 24);
    } else luaL_argerror(L, idx, "a table {x0, y0, x1, y1, ...}, an array() or a string of int32 pairs expected");
    return n / 2;
}

static int point_limit(lua_State *L, int idx) {
    if (!has(L, idx)) return TC_POLY_MAX;
    int32_t n = p8_i32(L, idx);
    return n < 0 ? 0 : n > TC_POLY_MAX ? TC_POLY_MAX : n;
}

static int g_poly(lua_State *L) {
    int32_t p[2 * TC_POLY_MAX];
    int closed = !(lua_type(L, 2) == LUA_TBOOLEAN && !lua_toboolean(L, 2)), c = lua_type(L, 2) == LUA_TBOOLEAN ? 3 : 2;
    int n = vertices(L, 1, point_limit(L, c + 1), p);
    pen_from(L, c);
    p8_solid();
    tc_poly(p, n, closed);
    return 0;
}

static int g_polyfill(lua_State *L) {
    int32_t p[2 * TC_POLY_MAX];
    int n = vertices(L, 1, point_limit(L, 3), p);
    pen_from(L, 2);
    p8_dither();
    tc_polyfill(p, n);
    return 0;
}

/* Converts to 1/256 (scales) or 1/65536 (turns) units, limited so that the arithmetic of tc_rspr cannot overflow. */
static int fixed(float v, float unit, int limit) {
    float f = floorf(v * unit + 0.5f);
    return f != f ? 0 : f > (float)limit ? limit : f < (float)-limit ? -limit : (int)f;
}

/* angle is in turns, counterclockwise on screen. x, y is the center of the picture. w, h of a sheet tile are in tiles. */
static int g_rspr(lua_State *L) {
    tc_image im;
    float turns = has(L, 4) ? p8_num(L, 4) : 0.0f;
    int x = p8_int(L, 2), y = p8_int(L, 3), angle = fixed(turns - floorf(turns), 65536.0f, 1 << 30), sx = 256, sy = 256;
    if (lua_istable(L, 5)) {
        lua_geti(L, 5, 1); lua_geti(L, 5, 2);
        sx = fixed(p8_num(L, -2), 256.0f, 1 << 20); sy = lua_isnil(L, -1) ? sx : fixed(p8_num(L, -1), 256.0f, 1 << 20);
        lua_pop(L, 2);
    } else if (has(L, 5)) sx = sy = fixed(p8_num(L, 5), 256.0f, 1 << 20);
    if (p8_sprite_image(L, 1, &im)) {
        tc_color(1);
        p8_sheet_pen();
        tc_rspr(&im, x, y, angle, sx, sy, TC_BLIT_SKIP_CLEAR, 1);
    } else p8_sheet_pen(), tc_sheet_rspr(p8_int(L, 1), has(L, 6) ? p8_num(L, 6) : 1.0f, has(L, 7) ? p8_num(L, 7) : 1.0f, x, y, angle, sx, sy);
    return 0;
}

static int mode_of(lua_State *L, int i) {
    static const char *const NAMES[] = {"ink", "xor", "paper", NULL};
    if (!has(L, i)) return 0;
    if (lua_type(L, i) == LUA_TSTRING) return luaL_checkoption(L, i, "ink", NAMES);
    return p8_int(L, i);
}

static int g_drawmode(lua_State *L) { lua_pushinteger(L, tc_drawmode(mode_of(L, 1))); return 1; }

static int g_sprite_outline(lua_State *L) { lua_pushboolean(L, tc_sprite_outline(!has(L, 1) || (lua_type(L, 1) == LUA_TNUMBER ? lua_tonumber(L, 1) != 0 : lua_toboolean(L, 1)))); return 1; }

static int g_dither(lua_State *L) {
    float before = (float)tc_dither(has(L, 1) ? (int)floorf(p8_num(L, 1) * 16.0f + 0.5f) : 16) / 16.0f;
    lua_pushnumber(L, (lua_Number)before);
    return 1;
}

int p8_align(lua_State *L, int i) {
    static const char *const NAMES[] = {"left", "center", "right", NULL};
    return has(L, i) ? (lua_type(L, i) == LUA_TSTRING ? luaL_checkoption(L, i, "left", NAMES) : p8_int(L, i)) : 0;
}

static int g_textbox(lua_State *L) {
    lua_settop(L, 6);                        /* All 6 argument slots are filled first, so the pushed string cannot take the place of a missing argument. */
    p8_tostr(L);
    size_t len;
    const char *s = lua_tolstring(L, -1, &len);
    int x = p8_int(L, 2), y = p8_int(L, 3), w = p8_int(L, 4), align = p8_align(L, 5);
    pen_from(L, 6);
    p8_solid();
    int lines = tc_textbox(s, (int)len, x, y, w, align, 1);
    lua_pushinteger(L, lines * tc_font_h()); lua_pushinteger(L, lines);
    return 2;
}

static int g_textbox_size(lua_State *L) {
    lua_settop(L, 2);
    p8_tostr(L);
    size_t len;
    const char *s = lua_tolstring(L, -1, &len);
    int lines = tc_textbox(s, (int)len, 0, 0, p8_int(L, 2), 0, 0);
    lua_pushinteger(L, lines * tc_font_h()); lua_pushinteger(L, lines);
    return 2;
}

static int g_text_outline(lua_State *L) {
    lua_settop(L, 6);
    p8_tostr(L);
    const char *s = lua_tostring(L, -1);
    int x = p8_int(L, 2), y = p8_int(L, 3);
    int sx = has(L, 5) ? p8_int(L, 5) : 1, sy = has(L, 6) ? p8_int(L, 6) : sx;
    pen_from(L, 4);
    p8_solid();
    lua_pushinteger(L, x + tc_text_outline(s, x, y, sx, sy));
    return 1;
}

static int g_button_icon(lua_State *L) {
    static const char *const names[] = { "left", "right", "up", "down", "a", "b", "x", "y", "start", "select", "lr", "ud", "dpad", NULL };
    int b = -1;
    if (lua_type(L, 1) == LUA_TSTRING) {
        const char *s = lua_tostring(L, 1);
        for (int i = 0; names[i]; i++) {
            int j = 0;
            while (s[j] && names[i][j] && (s[j] | 0x20) == names[i][j]) j++;
            if (!s[j] && !names[i][j]) b = i;
        }
    } else b = p8_int(L, 1);
    int x = p8_int(L, 2), y = p8_int(L, 3);
    if (b < 0 || b > 12) {
        p8_note("button_icon", "button_icon(b, x, y): b is BTN_A..BTN_SELECT, ICON_LR, ICON_UD, ICON_DPAD or a name like \"a\" or \"lr\"");
        lua_pushinteger(L, x);
        return 1;
    }
    pen_from(L, 4);
    lua_pushinteger(L, p8_c_button_icon(b, x, y));
    return 1;
}

static int g_texticons(lua_State *L) { lua_pushboolean(L, tc_text_icons(!has(L, 1) || (lua_type(L, 1) == LUA_TNUMBER ? lua_tonumber(L, 1) != 0 : lua_toboolean(L, 1)))); return 1; }
static int g_textstep(lua_State *L) { lua_pushinteger(L, tc_text_step(has(L, 1) ? p8_int(L, 1) : 0)); return 1; }

void p8_gfx_open(lua_State *L) {
    static const luaL_Reg funcs[] = {
        {"tri", g_tri}, {"trifill", g_trifill}, {"poly", g_poly}, {"polyfill", g_polyfill}, {"rspr", g_rspr}, {"drawmode", g_drawmode}, {"dither", g_dither}, {"sprite_outline", g_sprite_outline},
        {"textbox", g_textbox}, {"textbox_size", g_textbox_size}, {"text_outline", g_text_outline}, {"textstep", g_textstep}, {"texticons", g_texticons}, {"button_icon", g_button_icon}, {NULL, NULL}
    };
    lua_pushglobaltable(L);
    luaL_setfuncs(L, funcs, 0);
    lua_pop(L, 1);
}
