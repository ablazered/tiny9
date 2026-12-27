/* Functions that PICO-8 does not have. Drawing uses the pen color. An optional last color argument sets the pen. */
#include <string.h>
#include "p8.h"
#include "run.h"
#include "tc.h"
#include "lua_glue.h"
#include "lua_array.h"
#include "gray.h"
#include "pic.h"
#include "algo.h"

static void pen_from(lua_State *L, int i) { if (!lua_isnoneornil(L, i)) p8_set_pen(p8_int(L, i)); }

/* Unlike pset(x, y, c), which makes c the pen as in PICO-8, psetc leaves the pen unchanged. */
static int e_psetc(lua_State *L) { p8_c_psetc(p8_int(L, 1), p8_int(L, 2), p8_int(L, 3)); return 0; }

static int e_hline(lua_State *L) { int x0 = p8_int(L, 1), x1 = p8_int(L, 2), y = p8_int(L, 3); pen_from(L, 4); p8_c_hline(x0, x1, y); return 0; }

static int e_rect_wh(lua_State *L) { p8_draw_call(); int x = p8_int(L, 1), y = p8_int(L, 2), w = p8_int(L, 3), h = p8_int(L, 4); pen_from(L, 5); p8_c_rect_wh(x, y, w, h); return 0; }
static int e_rectfill_wh(lua_State *L) { p8_draw_call(); int x = p8_int(L, 1), y = p8_int(L, 2), w = p8_int(L, 3), h = p8_int(L, 4); pen_from(L, 5); p8_c_rectfill_wh(x, y, w, h); return 0; }

static int e_text_scaled(lua_State *L) {
    char s[256];
    size_t n;
    const char *p = luaL_checklstring(L, 1, &n);
    n = n > 255 ? 255 : n;
    memcpy(s, p, n);
    s[n] = 0;
    int x = p8_int(L, 2), y = p8_int(L, 3), sx = p8_int(L, 4), sy = lua_isnoneornil(L, 6) ? sx : p8_int(L, 6);
    pen_from(L, 5);
    lua_pushinteger(L, p8_c_text_scaled(s, x, y, sx, sy));
    return 1;
}

/* bits is a 1-bit image: rows MSB first, each row padded to a byte. */
static int e_blit(lua_State *L) {
    p8_draw_call();
    size_t n;
    const uint8_t *bits = (const uint8_t *)luaL_checklstring(L, 1, &n);
    int w = p8_int(L, 2), h = p8_int(L, 3), x = p8_int(L, 4), y = p8_int(L, 5), flags = p8_int(L, 6);
    pen_from(L, 7);
    if (w < 1 || h < 1 || w > TC_MAX_SPRITE || h > TC_MAX_SPRITE || (uint64_t)h * (uint64_t)((w + 7) / 8) > n)
        return luaL_error(L, "blit: bad sprite size or data shorter than w,h need");
    p8_c_blit(bits, w, h, x, y, flags);
    return 0;
}

static const uint8_t *bytes_arg(lua_State *L, int i, size_t *n) {
    uint32_t len;
    const uint8_t *a = tc_array_bytes(L, i, &len);
    if (a) { *n = len; return a; }
    if (lua_type(L, i) != LUA_TSTRING) luaL_argerror(L, i, "a string or an array() expected");
    return (const uint8_t *)lua_tolstring(L, i, n);
}
static int e_blit_pal(lua_State *L) {
    p8_draw_call();
    size_t pix_n, pal_n;
    const uint8_t *pix = bytes_arg(L, 1, &pix_n), *pal = bytes_arg(L, 7, &pal_n);
    const int w = p8_int(L, 2), h = p8_int(L, 3), stride = p8_int(L, 4), x = p8_int(L, 5), y = p8_int(L, 6), flags = p8_int(L, 8);
    if (p8_c_blit_pal(pix, pix_n > INT32_MAX ? INT32_MAX : (int)pix_n, w, h, stride, x, y, pal, pal_n > INT32_MAX ? INT32_MAX : (int)pal_n, flags) < 0)
        return luaL_error(L, "blit_pal: a bad depth (flags bits 0-1 are 0, 1 or 2), w or h outside 1..65535, a stride below a row, or pix or pal too short");
    lua_pushinteger(L, 0);
    return 1;
}

static uint8_t *u8_arg(lua_State *L, int i, uint32_t *n) {
    tc_view v;
    if (!tc_array_view(L, i, &v) || v.kind != TC_AK_U8) luaL_argerror(L, i, "an array(n, \"u8\") expected");
    *n = (uint32_t)v.n;
    return (uint8_t *)(uintptr_t)v.p;
}
static int int_or(lua_State *L, int i, int def) { return lua_isnoneornil(L, i) ? def : p8_int(L, i); }
static int e_gray(lua_State *L) {
    p8_draw_call();
    if (lua_isnoneornil(L, 1)) { tc_gray_show(); return 0; }
    uint32_t n;
    uint8_t *g = u8_arg(L, 1, &n);
    tc_gray_show();
    const int32_t w = int_or(L, 7, tc_width()), v[6] = { int_or(L, 5, 0), int_or(L, 6, 0), w, int_or(L, 8, tc_height()), (w + 3) & ~3, int_or(L, 9, 1) };
    if (p8_c_gray(g, n > INT32_MAX ? INT32_MAX : (int)n, (const uint8_t *)v, sizeof v, int_or(L, 2, TC_PIC_BAYER), int_or(L, 3, 40), int_or(L, 4, 205)))
        return luaL_error(L, "gray: G holds w*h bytes (w rounded up to 4), scale is 1 or 2, and the part lies on the screen with x and w*scale multiples of 8");
    lua_pushvalue(L, 1);
    lua_setfield(L, LUA_REGISTRYINDEX, "tc_gray");      /* The registry reference keeps the array alive while drawing writes to the array. */
    return 0;
}
static int e_shade(lua_State *L) { lua_pushinteger(L, p8_c_shade(p8_int(L, 1))); return 1; }
static int e_mark(lua_State *L) { p8_c_mark(lua_isnoneornil(L, 1) || (lua_type(L, 1) == LUA_TNUMBER ? lua_tonumber(L, 1) != 0 : lua_toboolean(L, 1))); return 0; }
static int e_glow(lua_State *L) { p8_draw_call(); p8_c_glow(p8_int(L, 1), p8_int(L, 2), p8_int(L, 3), p8_int(L, 4), int_or(L, 5, 100)); return 0; }
static int e_light(lua_State *L) {
    p8_draw_call();
    int32_t p[4 * TC_LIGHTS];
    int n = (lua_gettop(L) - 1) / 4;
    if (n > TC_LIGHTS) n = TC_LIGHTS;
    for (int i = 0; i < 4 * n; i++) p[i] = p8_int(L, i + 2);
    tc_light(p8_int(L, 1), p, n);
    return 0;
}
static int e_reflect(lua_State *L) {
    p8_draw_call();
    const float v[5] = { 0, 0, 0, 0, (float)int_or(L, 3, 0) };
    p8_c_reflect(p8_int(L, 1), int_or(L, 2, 2), NULL, 0, (const uint8_t *)v, sizeof v);
    return 0;
}
static int e_smear(lua_State *L) {
    p8_draw_call();
    uint32_t n;
    uint8_t *tmp = u8_arg(L, 1, &n);
    const float v[3] = { p8_num(L, 2), p8_num(L, 3), p8_num(L, 4) };
    if (p8_c_smear(tmp, n > INT32_MAX ? INT32_MAX : (int)n, (const uint8_t *)v, sizeof v)) return luaL_error(L, "smear: after gray(), tmp holds as many bytes as the picture, and amount is 0 to 1");
    return 0;
}

/* kbd(): nil while the keyboard is open or there is nothing to read, false after a cancel, else the text (read once). */
static int e_kbd_open(lua_State *L) {
    size_t n;
    const char *prompt = luaL_checklstring(L, 1, &n), *def = luaL_optlstring(L, 2, "", &n);
    const int maxlen = lua_isnoneornil(L, 3) ? 16 : p8_int(L, 3), flags = lua_isnoneornil(L, 4) ? 0 : p8_int(L, 4);
    lua_pushboolean(L, tc_kbd_open(prompt, def, maxlen, flags) == 0);
    return 1;
}
static int e_kbd(lua_State *L) {
    char text[TC_KBD_BYTES];
    const int n = tc_kbd(text, sizeof text);
    if (n == -1) lua_pushnil(L);
    else if (n == -2) lua_pushboolean(L, 0);
    else lua_pushlstring(L, text, (size_t)n);
    return 1;
}

static int e_btnr(lua_State *L) { lua_pushboolean(L, p8_c_btnr(p8_int(L, 1))); return 1; }

static int e_clip_reset(lua_State *L) { (void)L; tc_clip_reset(); return 0; }

static int e_sfx_block(lua_State *L) {
    size_t n;
    const char *b = luaL_checklstring(L, 1, &n);
    if (n != 12) return luaL_error(L, "sfx: a sound block must be 12 bytes");
    tc_sfx((const uint8_t *)b);
    return 0;
}

static int e_save_put(lua_State *L) {
    size_t n;
    int off = p8_int(L, 1);
    const char *s = luaL_checklstring(L, 2, &n);
    if (tc_save_put(off, s, (int)n)) return tc_fail(L, "save_put: out of range");
    lua_pushboolean(L, 1);
    return 1;
}

static int e_has(lua_State *L) { char name[256]; tc_checkstr(L, 1, name); lua_pushboolean(L, tc_has(name)); return 1; }

static int e_rndi(lua_State *L) {
    const int a = p8_int(L, 1);
    if (lua_isnoneornil(L, 2)) { lua_pushinteger(L, (lua_Integer)(int)tc_rnd((uint32_t)a)); return 1; }
    const int b = p8_int(L, 2);
    if (b < a) return luaL_error(L, "rndi(a, b): b (%d) is below a (%d)", b, a);
    lua_pushinteger(L, a + (lua_Integer)tc_rnd((uint32_t)((int64_t)b - a + 1)));
    return 1;
}

/* music_mute(track, [on]) mutes the track when on is omitted or nil. false or 0 unmutes the track. */
static int e_music_mute(lua_State *L) {
    const int track = tc_checkint(L, 1);
    tc_music_mute(track, lua_isnoneornil(L, 2) || (lua_type(L, 2) == LUA_TNUMBER ? lua_tonumber(L, 2) != 0 : lua_toboolean(L, 2)));
    return 0;
}

static int e_music_pause(lua_State *L) {
    lua_pushboolean(L, tc_music_pause(lua_isnoneornil(L, 1) || (lua_type(L, 1) == LUA_TNUMBER ? lua_tonumber(L, 1) != 0 : lua_toboolean(L, 1))));
    return 1;
}

void p8_ext_open(lua_State *L) {
    static const luaL_Reg funcs[] = {
        {"psetc", e_psetc}, {"hline", e_hline}, {"rect_wh", e_rect_wh}, {"rectfill_wh", e_rectfill_wh}, {"text_scaled", e_text_scaled}, {"blit", e_blit}, {"blit_pal", e_blit_pal}, {"gray", e_gray}, {"shade", e_shade}, {"mark", e_mark}, {"glow", e_glow}, {"light", e_light}, {"reflect", e_reflect}, {"smear", e_smear}, {"kbd_open", e_kbd_open}, {"kbd", e_kbd},
        {"clip_reset", e_clip_reset}, {"_sfx_block", e_sfx_block}, {"btnr", e_btnr}, {"rndi", e_rndi}, {"has", e_has}, {"save_put", e_save_put}, {"music_mute", e_music_mute}, {"music_pause", e_music_pause}, {NULL, NULL}
    };
    lua_pushglobaltable(L);
    luaL_setfuncs(L, funcs, 0);
    lua_pop(L, 1);
}
