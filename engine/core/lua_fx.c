#include <string.h>
#include "fx.h"
#include "p8.h"
#include "fx_part.h"

static int opt_int(lua_State *L, int i, int dflt) { return lua_isnoneornil(L, i) ? dflt : p8_int(L, i); }
static const char *str_arg(lua_State *L, int i) { return lua_type(L, i) == LUA_TSTRING ? lua_tostring(L, i) : ""; }

static int l_shake(lua_State *L) { tc_fx_shake(opt_int(L, 1, 4), opt_int(L, 2, 10)); return 0; }
static int l_flash(lua_State *L) { tc_fx_flash(opt_int(L, 1, 6), lua_toboolean(L, 2)); return 0; }
static int l_freeze(lua_State *L) { tc_fx_freeze(opt_int(L, 1, 4)); return 0; }
static int l_particles(lua_State *L) { (void)L; tc_fx_particles(); return 0; }
static int l_count(lua_State *L) { lua_pushinteger(L, tc_fx_particle_count()); return 1; }
static int l_clear(lua_State *L) { (void)L; tc_fx_clear(); return 0; }
static int l_transitioning(lua_State *L) { lua_pushboolean(L, tc_fx_transitioning()); return 1; }
static int l_mid(lua_State *L) { lua_pushboolean(L, tc_fx_transition_mid()); return 1; }

static int fixed(lua_State *L, int tbl, const char *key, int dflt) {
    lua_getfield(L, tbl, key);
    int v = lua_isnumber(L, -1) ? (int)(p8_num(L, -1) * 65536.0f) : dflt;
    lua_pop(L, 1);
    return v;
}

static int named(lua_State *L, int tbl, const char *key, const char *const *names, int n) {
    lua_getfield(L, tbl, key);
    int v = -1;
    if (lua_type(L, -1) == LUA_TSTRING) for (int i = 0; i < n; i++) if (!strcmp(lua_tostring(L, -1), names[i])) v = i;
    lua_pop(L, 1);
    return v;
}

static void read_opts(lua_State *L, int tbl, tc_fx_opts *e) {
    static const char *const SHAPES[] = {"pixel", "dot", "disc", "line", "rect"}, *const FADES[] = {"none", "shrink", "dither", "blink"};
    e->speed = fixed(L, tbl, "speed", 0);
    e->angle = fixed(L, tbl, "angle", TC_FX_NOANGLE);
    e->spread = fixed(L, tbl, "spread", TC_FX_NOANGLE);
    e->gravity = fixed(L, tbl, "gravity", TC_FX_NOVAL);
    e->friction = fixed(L, tbl, "friction", TC_FX_NOVAL);
    e->vx = fixed(L, tbl, "vx", 0);
    e->vy = fixed(L, tbl, "vy", 0);
    e->life = fixed(L, tbl, "life", 0) >> 16;
    e->size = fixed(L, tbl, "size", 0) >> 16;
    e->w = fixed(L, tbl, "w", 0) >> 16;
    e->h = fixed(L, tbl, "h", 0) >> 16;
    e->shape = named(L, tbl, "shape", SHAPES, 5);
    e->fade = named(L, tbl, "fade", FADES, 4);
    lua_getfield(L, tbl, "color");
    if (lua_isnil(L, -1)) { lua_pop(L, 1); lua_getfield(L, tbl, "color"); }
    e->color = lua_isnumber(L, -1) ? (p8_int(L, -1) <= 1 ? p8_int(L, -1) : 1) : lua_type(L, -1) == LUA_TSTRING && !strcmp(lua_tostring(L, -1), "paper") ? 0 : -1;
    lua_pop(L, 1);
    lua_getfield(L, tbl, "screen");
    e->screen = lua_toboolean(L, -1);
    lua_pop(L, 1);
}

static int l_emit(lua_State *L) {
    tc_fx_opts e = { .shape = -1, .fade = -1, .color = -1, .angle = TC_FX_NOANGLE, .spread = TC_FX_NOANGLE, .gravity = TC_FX_NOVAL, .friction = TC_FX_NOVAL };
    int opts = lua_istable(L, 5) ? 5 : lua_istable(L, 4) ? 4 : 0;
    e.kind = str_arg(L, 1);
    e.n = lua_isnumber(L, 4) ? p8_int(L, 4) : 0;
    if (opts) read_opts(L, opts, &e);
    int n = tc_fx_emit(&e, p8_int(L, 2), p8_int(L, 3));
    if (!n) p8_note(e.kind, "emit(kind, x, y): kinds are explosion sparks dust smoke debris confetti trail rain snow");
    lua_pushinteger(L, n);
    return 1;
}

static int l_weather(lua_State *L) {
    const char *k = str_arg(L, 1);
    float density = lua_isnoneornil(L, 2) ? 0.5f : p8_num(L, 2);
    density = density < 0 ? 0 : density > 1 ? 1 : density;
    int per30 = !strcmp(k, "snow") ? 1536 : 4 * 256;
    tc_fx_weather(k[0] ? k : NULL, (int)(density * (float)per30) * 30 / tc_fps());
    return 0;
}

static int l_popup(lua_State *L) {              /* popup(text, x, y, [frames=36], [scale=1]): x is the center of the text */
    int x = p8_int(L, 2), y = p8_int(L, 3), frames = opt_int(L, 4, 36), scale = opt_int(L, 5, 1);
    p8_tostr(L);
    if (tc_fx_popup(lua_tostring(L, -1), x, y, frames, scale)) return luaL_error(L, "popup: not enough memory for the popups (the program holds the rest of its memory)");
    return 0;
}

static int l_ease_id(lua_State *L) { lua_pushinteger(L, tc_ease_id(str_arg(L, 1))); return 1; }
static int l_ease_at(lua_State *L) { lua_pushnumber(L, (lua_Number)tc_ease_at(p8_int(L, 1), p8_num(L, 2))); return 1; }
static int l_ease(lua_State *L) {
    int id = tc_ease_id(str_arg(L, 1));
    if (id < 0) { p8_note(str_arg(L, 1), "ease(name, t): unknown easing; names are those of easings.net (outQuad, inOutCubic, outBack, outBounce, ...) or linear"); id = 0; }
    lua_pushnumber(L, (lua_Number)tc_ease_at(id, p8_num(L, 2)));
    return 1;
}

static int l_transition(lua_State *L) {
    int k = tc_fx_transition_kind(str_arg(L, 1));
    if (k < 0) { p8_note("transition", "transition(kind, frames, [f]): kinds are fade wipe wipe_left wipe_right wipe_up wipe_down iris blinds dissolve"); k = TC_FX_FADE; }
    tc_fx_transition(k, opt_int(L, 2, 30), opt_int(L, 3, tc_width() / 2), opt_int(L, 4, tc_height() / 2), opt_int(L, 5, TC_FX_TR_BOTH));
    return 0;
}

static int l_bigprint(lua_State *L) {
    fx_pen pen;
    fx_pen_begin(&pen, p8_int(L, 5) > 1 || lua_isnoneornil(L, 5));
    tc.clip_x0 = pen.clip_x0; tc.clip_y0 = pen.clip_y0; tc.clip_x1 = pen.clip_x1; tc.clip_y1 = pen.clip_y1;   /* Keep the clip rectangle of the game. */
    int w = tc_text_scaled(str_arg(L, 1), p8_int(L, 2), p8_int(L, 3), opt_int(L, 4, 2), opt_int(L, 4, 2));
    fx_pen_end(&pen);
    lua_pushinteger(L, w);
    return 1;
}

static int l_jingle(lua_State *L) { tc_music_jingle(p8_int(L, 1)); return 0; }

static int l_music_sample(lua_State *L) {
    size_t n;
    const char *s = luaL_checklstring(L, 2, &n);
    lua_pushinteger(L, tc_music_sample(p8_int(L, 1), s, (int)n, p8_int(L, 3)));
    return 1;
}

static const luaL_Reg funcs[] = {
    {"shake", l_shake}, {"flash", l_flash}, {"freeze", l_freeze}, {"emit", l_emit}, {"particles", l_particles}, {"particle_count", l_count},
    {"weather", l_weather}, {"popup", l_popup}, {"ease", l_ease}, {"transitioning", l_transitioning}, {"fx_clear", l_clear},
    {"_ease_id", l_ease_id}, {"_ease_at", l_ease_at}, {"_transition", l_transition}, {"_transition_mid", l_mid}, {"_bigprint", l_bigprint}, {"_jingle", l_jingle}, {"_music_sample", l_music_sample},
    {NULL, NULL}
};

void tc_fx_open(lua_State *L) {
    lua_pushglobaltable(L);
    luaL_setfuncs(L, funcs, 0);
    lua_pop(L, 1);
}
