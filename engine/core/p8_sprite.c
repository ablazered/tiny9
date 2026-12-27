/* Text sprites: '.', ' ' or '0' is transparent, 'o' is opaque paper, '#' or any other mark is ink. */
#include "p8.h"
#include <string.h>
#include "tc.h"
#include "algo_cost.h"

typedef struct { uint16_t w, h; uint8_t bits[]; } sprite_t;

static int mark_of(char c) { return c == ' ' || c == '.' || c == '0' ? 0 : c == 'o' ? 2 : 1; }

static int d_sprite(lua_State *L) {
    enum { MAX_SIDE = 256 };
    int h = 0, w = 0;
    luaL_Buffer text;
    luaL_buffinit(L, &text);
    if (lua_type(L, 1) == LUA_TTABLE) {
        for (lua_Integer i = 1; i <= (lua_Integer)luaL_len(L, 1) && h < MAX_SIDE; i++, h++) {
            lua_geti(L, 1, i);
            if (!lua_isstring(L, -1)) return luaL_error(L, "sprite{...}: row %d is not a string", (int)i);
            luaL_addvalue(&text);
            luaL_addchar(&text, '\n');
        }
    } else if (lua_type(L, 1) == LUA_TSTRING) {
        lua_pushvalue(L, 1);
        luaL_addvalue(&text);
    } else return luaL_error(L, "sprite{...} takes a table of strings, one per row");
    luaL_pushresult(&text);
    size_t n;
    const char *s = lua_tolstring(L, -1, &n);
    int row = 0;
    for (size_t i = 0, run = 0; i <= n; i++) {
        if (i == n || s[i] == '\n') { if (run || i < n) { if ((int)run > w) w = (int)run; row++; } run = 0; }
        else run++;
    }
    h = row > MAX_SIDE ? MAX_SIDE : row;
    w = w > MAX_SIDE ? MAX_SIDE : w;
    if (w < 1 || h < 1) {                        /* An empty picture (a blank row, {}) becomes a 1x1 transparent picture, so the frame is not stopped. */
        p8_note_line(L, "sprite-empty", "sprite{} has no ink rows: a 1x1 empty picture is made");
        w = 1; h = 1;
    }
    int rb = (w + 7) / 8;
    sprite_t *sp = lua_newuserdatauv(L, sizeof *sp + 2 * (size_t)rb * (size_t)h, 0);
    memset(sp->bits, 0, 2 * (size_t)rb * (size_t)h);
    sp->w = (uint16_t)w; sp->h = (uint16_t)h;
    uint8_t *mask = sp->bits + rb * h;
    const char *p = s;
    for (int y = 0; y < h; y++, p++) {
        for (int x = 0; x < w && p < s + n && *p != '\n'; x++, p++) {
            int m = mark_of(*p);
            if (m) mask[y * rb + x / 8] |= (uint8_t)(0x80 >> (x & 7));
            if (m == 1) sp->bits[y * rb + x / 8] |= (uint8_t)(0x80 >> (x & 7));
        }
        while (p < s + n && *p != '\n') p++;
    }
    luaL_setmetatable(L, "tiny.sprite");
    return 1;
}

int p8_sprite_image(lua_State *L, int idx, tc_image *im) {
    sprite_t *sp = luaL_testudata(L, idx, "tiny.sprite");
    if (!sp) return 0;
    int rb = (sp->w + 7) / 8;
    *im = (tc_image){sp->bits, sp->bits + rb * sp->h, rb, 0, 0, sp->w, sp->h};
    return 1;
}

static int sprite_index(lua_State *L) {
    sprite_t *sp = luaL_checkudata(L, 1, "tiny.sprite");
    tc_algo_units(TC_LIB_SPRITE_FIELD);
    const char *k = lua_type(L, 2) == LUA_TSTRING ? lua_tostring(L, 2) : "";
    if (!strcmp(k, "w")) lua_pushinteger(L, sp->w);
    else if (!strcmp(k, "h")) lua_pushinteger(L, sp->h);
    else lua_pushnil(L);
    return 1;
}

static int sprite_newindex(lua_State *L) {
    p8_note_line(L, "sprite-field", "a sprite{} is a picture, not a table: the field write is ignored");
    return 0;
}

static int d_spr(lua_State *L) {
    sprite_t *sp = luaL_testudata(L, 1, "tiny.sprite");
    if (!sp) {
        if (!lua_isnoneornil(L, 1)) p8_note("spr", "spr(n, ...) is not available on Tiny9: there is no sprite sheet; make images with img = sprite{\"..##..\", \".#..#.\"} and draw spr(img, x, y)");
        return 0;
    }
    p8_draw_call();
    int f = lua_type(L, 4) == LUA_TNUMBER ? 6 : 4;       /* spr() also accepts the form spr(img, x, y, w, h, flip_x, flip_y). */
    int rb = (sp->w + 7) / 8;
    tc_sprite s = { sp->w, sp->h, sp->bits, sp->bits + rb * sp->h };
    tc_color(1);
    p8_sheet_pen();
    tc_blit(&s, p8_int(L, 2), p8_int(L, 3), TC_OPAQUE | (lua_toboolean(L, f) ? TC_FLIP_X : 0) | (lua_toboolean(L, f + 1) ? TC_FLIP_Y : 0));
    return 0;
}


void p8_sprite_open(lua_State *L) {
    static const luaL_Reg funcs[] = {{"sprite", d_sprite}, {"spr", d_spr}, {NULL, NULL}};
    lua_pushglobaltable(L);
    luaL_setfuncs(L, funcs, 0);
    lua_pop(L, 1);
    luaL_newmetatable(L, "tiny.sprite");
    lua_pushcfunction(L, sprite_index);
    lua_setfield(L, -2, "__index");
    lua_pushcfunction(L, sprite_newindex);
    lua_setfield(L, -2, "__newindex");
    lua_pop(L, 1);
}
