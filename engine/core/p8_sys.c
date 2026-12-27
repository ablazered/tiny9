#include "p8.h"
#include "lua_p8.h"
#include <stdio.h>
#include <string.h>
#include "tc.h"
#include "cart.h"

/* Top-level code runs as a coroutine: flip() there yields and ends the frame. Anywhere else flip() does nothing. */
static lua_State *loop;
static int loop_ref;

int tc_p8_loop_alive(void) { return loop != NULL; }

int p8_flip(lua_State *L) { return L == loop ? lua_yield(L, 0) : 0; }

/* Returns NULL or the error text with a traceback. The error text is on top of the stack of L. */
static const char *resume(lua_State *L, lua_State *co, int nargs, void (*prep)(lua_State *)) {
    int nres, st;
    prep(co);
    st = lua_resume(co, L, nargs, &nres);
    if (st == LUA_YIELD) {
        lua_pop(co, nres);
        return NULL;
    }
    if (loop) { luaL_unref(L, LUA_REGISTRYINDEX, loop_ref); loop = NULL; }
    if (st == LUA_OK) return NULL;
    luaL_traceback(L, co, lua_tostring(co, -1), 0);
    return lua_tostring(L, -1);
}

const char *tc_p8_run_top(lua_State *L, void (*prep)(lua_State *)) {
    lua_State *co = lua_newthread(L);
    lua_insert(L, -2);
    lua_xmove(L, co, 1);
    loop = co;
    loop_ref = luaL_ref(L, LUA_REGISTRYINDEX);
    return resume(L, co, 0, prep);
}

const char *tc_p8_loop_step(lua_State *L, void (*prep)(lua_State *)) {
    if (!loop) return NULL;
    return resume(L, loop, 0, prep);
}

void tc_p8_loop_forget(void) { loop = NULL; }

static int s_restart(lua_State *L) { (void)L; tc_defer(tc_restart_program); return 0; }
static int s_menu_open(lua_State *L) { (void)L; tc_host_menu_request(); return 0; }
static int s_menu_item(lua_State *L) {
    tc_menu_item(p8_int(L, 1), lua_isnoneornil(L, 2) ? NULL : lua_tostring(L, 2), p8_int(L, 3));
    return 0;
}

/* controls(t) sets the "How to play" text from a string or a table of KEYS=action lines. nil restores the cart's text, {} shows none. */
static int controls_rank(const char *key) {
    static const char *const names[] = { "dpad", "left", "right", "up", "down", "a", "b", "x", "y", "start", "select" };
    int n = 0;
    while ((key[n] | 0x20) >= 'a' && (key[n] | 0x20) <= 'z') n++;
    for (int i = 0; i < 11; i++) {
        int same = (int)strlen(names[i]) == n;
        for (int j = 0; same && j < n; j++) same = (key[j] | 0x20) == names[i][j];
        if (same) return i;
    }
    return 99;
}

static int s_controls(lua_State *L) {
    if (lua_isnoneornil(L, 1)) { tc_help_set_controls(NULL); return 0; }
    if (lua_type(L, 1) == LUA_TSTRING) { tc_help_set_controls(lua_tostring(L, 1)); return 0; }
    if (!lua_istable(L, 1)) {
        p8_note("controls", "controls{A = \"jump\", B = \"fire\"}: a table of button = action, or one string \"A=jump B=fire\"");
        return 0;
    }
    enum { MAX_KEYS = 24 };
    const char *key[MAX_KEYS];
    int n = 0;
    for (lua_pushnil(L); lua_next(L, 1); lua_pop(L, 1))
        if (lua_type(L, -2) == LUA_TSTRING && n < MAX_KEYS) key[n++] = lua_tostring(L, -2);   /* the table keeps the strings alive */
    for (int i = 1; i < n; i++) {
        const char *k = key[i];
        int j = i;
        for (; j > 0 && (controls_rank(key[j - 1]) > controls_rank(k) || (controls_rank(key[j - 1]) == controls_rank(k) && strcmp(key[j - 1], k) > 0)); j--) key[j] = key[j - 1];
        key[j] = k;
    }
    char text[512] = "";
    size_t at = 0;
    for (int i = 0; i < n && at < sizeof text - 1; i++) {
        lua_getfield(L, 1, key[i]);
        size_t len;
        const char *v = luaL_tolstring(L, -1, &len);
        at += (size_t)snprintf(text + at, sizeof text - at, "%s%s=%.*s", i ? "\n" : "", key[i], (int)len, v);
        lua_pop(L, 2);
    }
    tc_help_set_controls(at < sizeof text ? text : "");
    return 0;
}

/* hints(t, [opts]): sets button-hint labels. nil or {} clears the labels. A call on every frame with the same table does not reset the label timer. */
static int s_hints(lua_State *L) {
    tc_hints_begin();
    int flags = 0;
    if (lua_type(L, 2) == LUA_TSTRING) {
        const char *o = lua_tostring(L, 2);
        if (strstr(o, "pin")) flags |= TC_HINTS_PIN;
    }
    if (lua_istable(L, 1)) {
        for (lua_pushnil(L); lua_next(L, 1); lua_pop(L, 1)) {
            if (lua_type(L, -2) != LUA_TSTRING || lua_type(L, -1) != LUA_TSTRING) continue;
            if (tc_hints_add(lua_tostring(L, -2), lua_tostring(L, -1)) < 0)
                p8_note("hints", "hints{A = \"place\", B = \"delete\"}: the keys are a b x y lr ud dpad left right up down start select");
        }
    } else if (!lua_isnoneornil(L, 1)) p8_note("hints", "hints{A = \"place\", B = \"delete\"}: a table of button = action; hints() clears");
    tc_hints_show(flags);
    return 0;
}

static int s_lang(lua_State *L) { lua_pushstring(L, tc_lang_code(tc_lang())); return 1; }

static int s_engine(lua_State *L) { lua_pushinteger(L, TC_ENGINE_VERSION); return 1; }

const luaL_Reg p8_sys_funcs[] = {
    {"flip", p8_flip}, {"_restart", s_restart}, {"_menu_open", s_menu_open}, {"_menu_item", s_menu_item}, {"controls", s_controls}, {"hints", s_hints}, {"lang", s_lang}, {"engine", s_engine},
    {NULL, NULL}
};
