#include "lua_scene3.h"
#include "lauxlib.h"
#include "lua_array.h"
#include "scene3.h"
#include "p8.h"
#include <stdio.h>
#include <string.h>

static int drawn(int lost) {
    if (lost > 0) { char m[160]; snprintf(m, sizeof m, "draw3: %d triangles are left out, this board draws at most %d in a scene (mesh3 nearer or simpler models)", lost, tc_scene3_tris(tc_board_now())); p8_note("draw3", m); }
    return lost;
}
static float opt(lua_State *L, int i, float d) { return lua_isnoneornil(L, i) ? d : p8_num(L, i); }

static int l_tex3(lua_State *L) {
    size_t n = 0; uint32_t an = 0;
    const uint8_t *p = tc_array_bytes(L, 4, &an);
    if (p) n = an; else p = (const uint8_t *)luaL_checklstring(L, 4, &n);
    const int r = tc_tex3(p8_int(L, 1), p8_int(L, 2), p8_int(L, 3), p, n);
    if (r == -1) return luaL_error(L, "tex3: the number is 0 to 63, the sides are powers of two from 8 to 256, and pix holds w*h bytes");
    if (r) return luaL_error(L, "tex3: not enough memory for the texture");
    return 0;
}
static int l_cam3(lua_State *L) {
    if (lua_isuserdata(L, 1)) {
        tc_cam r;
        tc_lua_camera(L, 1, &r);
        if (tc_cam3_like(r.v)) return luaL_error(L, "cam3: not enough memory for the scene");
        return 0;
    }
    const tc_view3 c = { p8_num(L, 1), p8_num(L, 2), p8_num(L, 3), opt(L, 4, 0), opt(L, 5, 0), opt(L, 6, 0) };
    if (tc_cam3(&c)) return luaL_error(L, "cam3: not enough memory for the scene");
    return 0;
}
static int l_mesh3(lua_State *L) {
    const tc_bytes v = tc_lua_bytes(L, 1, TC_AK_F32, "an array(3*n, \"f32\") of corners expected"), f = tc_lua_bytes(L, 2, TC_AK_I16, "an array(16*n, \"i16\") of faces expected");
    const float pose[4] = { opt(L, 5, 0), opt(L, 6, 0), opt(L, 7, 0), opt(L, 8, 0) };
    const int nf = (int)(f.len / (TC_FACE3_FIELDS * 2)), first = lua_isnoneornil(L, 3) ? 0 : p8_int(L, 3);
    const int r = tc_mesh3((const float *)(const void *)v.p, (int)(v.len / 12), (const int16_t *)(const void *)f.p, nf, first, lua_isnoneornil(L, 4) ? nf : p8_int(L, 4), pose);
    if (r < 0) return luaL_error(L, "mesh3: a face names a corner that verts does not have, or cam3 has not been called in this frame");
    lua_pushinteger(L, r);
    return 1;
}
static int l_draw3(lua_State *L) {
    const int r = tc_draw3(lua_isnoneornil(L, 1) ? -1 : p8_int(L, 1), lua_isnoneornil(L, 2) ? 1 : p8_int(L, 2));
    if (r < 0) return luaL_error(L, "draw3: bg is -1 to 255, scale 1 or 2, and cam3 starts the scene");
    lua_pushinteger(L, drawn(r));
    return 1;
}

void tc_scene3_open(lua_State *L) {
    static const luaL_Reg funcs[] = {{"tex3", l_tex3}, {"cam3", l_cam3}, {"mesh3", l_mesh3}, {"draw3", l_draw3}, {NULL, NULL}};
    lua_pushglobaltable(L);
    luaL_setfuncs(L, funcs, 0);
    lua_pop(L, 1);
}

static int floats(const uint8_t *a, int len, float *f, int n, int need) { memset(f, 0, (size_t)n * 4); if (len / 4 < need) return -1; memcpy(f, a, (size_t)(len / 4 < n ? len / 4 : n) * 4); return 0; }
int p8_c_draw3(int bg, int scale) { return drawn(tc_draw3(bg, scale)); }
int p8_c_tex3(int id, int w, int h, const uint8_t *pix, int len) { return tc_tex3(id, w, h, pix, (size_t)len); }
int p8_c_cam3(const uint8_t *args, int len) {
    float f[CAM_FIELDS];
    if (!floats(args, len, f, CAM_FIELDS, CAM_FIELDS)) return tc_cam3_like(f);
    if (floats(args, len, f, 6, 4)) return -1;
    const tc_view3 c = { f[0], f[1], f[2], f[3], f[4], f[5] };
    return tc_cam3(&c);
}
int p8_c_mesh3(const uint8_t *verts, int vl, const uint8_t *faces, int fl, int first, int n, const uint8_t *args, int len) {
    float f[4];
    floats(args, len, f, 4, 0);
    return tc_mesh3((const float *)(const void *)verts, vl / 12, (const int16_t *)(const void *)faces, fl / (TC_FACE3_FIELDS * 2), first, n, f);
}
