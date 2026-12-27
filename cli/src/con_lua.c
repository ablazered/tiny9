/* con_lua.c - peek and poke: evaluate an expression or assign a global in the loaded game's own Lua state (captured in sim_core.c). */
#include <stdlib.h>
#include <string.h>
#include "lua.h"
#include "lauxlib.h"
#include "console.h"

extern long tc_lua_fuel;
enum { SHOWN = 12, DEPTH = 2, STR_MAX = 200 };

static void show(lua_State *L, int idx, int depth, Buf *o);
static int cmp_str(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
static void show_str(lua_State *L, int idx, Buf *o) {
    size_t n; const char *s = lua_tolstring(L, idx, &n);
    json_str(o, s, n > STR_MAX ? STR_MAX : n);
    if (n > STR_MAX) buf_fmt(o, "...(%zu bytes)", n);
}
static void show_table(lua_State *L, int idx, int depth, Buf *o) {
    idx = lua_absindex(L, idx);
    if (depth >= DEPTH) { buf_fmt(o, "{... %d items}", (int)lua_rawlen(L, idx)); return; }
    int arr = (int)lua_rawlen(L, idx), nh = 0, hcap = 64;
    char **keys = malloc(sizeof(char *) * (size_t)hcap);
    buf_str(o, "{");
    for (int i = 1; i <= arr && i <= SHOWN; i++) { if (i > 1) buf_str(o, ", "); lua_rawgeti(L, idx, i); show(L, -1, depth + 1, o); lua_pop(L, 1); }
    if (arr > SHOWN) buf_fmt(o, ", ...(%d items)", arr);
    lua_pushnil(L);
    while (lua_next(L, idx)) {
        if (!(lua_isinteger(L, -2) && lua_tointeger(L, -2) >= 1 && lua_tointeger(L, -2) <= arr) && nh < hcap) {
            lua_pushvalue(L, -2);
            const char *k = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : lua_type(L, -1) == LUA_TNUMBER ? lua_tostring(L, -1) : "?";
            keys[nh++] = strdup(k);
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
    }
    qsort(keys, (size_t)nh, sizeof *keys, cmp_str);
    for (int i = 0; i < nh; i++) {
        if (i < SHOWN) {
            if (arr || i) buf_str(o, ", ");
            buf_fmt(o, "%s=", keys[i]);
            lua_pushstring(L, keys[i]); lua_rawget(L, idx);
            if (lua_isnil(L, -1)) { lua_pop(L, 1); lua_pushinteger(L, atoll(keys[i])); lua_rawget(L, idx); }
            show(L, -1, depth + 1, o); lua_pop(L, 1);
        }
        free(keys[i]);
    }
    if (nh > SHOWN) buf_fmt(o, ", ...(%d keys)", nh);
    free(keys);
    buf_str(o, "}");
}
static void show(lua_State *L, int idx, int depth, Buf *o) {
    switch (lua_type(L, idx)) {
    case LUA_TNIL: buf_str(o, "nil"); break;
    case LUA_TBOOLEAN: buf_str(o, lua_toboolean(L, idx) ? "true" : "false"); break;
    case LUA_TNUMBER: if (lua_isinteger(L, idx)) buf_fmt(o, "%lld", (long long)lua_tointeger(L, idx)); else buf_fmt(o, "%.14g", (double)lua_tonumber(L, idx)); break;
    case LUA_TSTRING: show_str(L, idx, o); break;
    case LUA_TTABLE: show_table(L, idx, depth, o); break;
    default: buf_str(o, lua_typename(L, lua_type(L, idx))); break;
    }
}

/* Returns 0 and leaves nres values on the Lua stack, or returns 1 with the error message in out. */
static int run_chunk(lua_State *L, const char *code, int nres, Buf *out) {
    tc_lua_fuel = 2000000;
    if (luaL_loadbuffer(L, code, strlen(code), "=console") == LUA_OK && lua_pcall(L, 0, nres, 0) == LUA_OK) return 0;
    buf_fmt(out, "error: %s\n", lua_tostring(L, -1));
    lua_pop(L, 1);
    return 1;
}
static lua_State *game(Buf *out) {
    lua_State *L = con.loaded && !con.r.load_failed ? sim_lua() : NULL;
    if (!L) buf_str(out, "error: no Lua game is loaded (load <file|url>)\n");
    return L;
}
int con_peek(const char *expr, Buf *out) {
    lua_State *L = game(out);
    if (!L) return 1;
    int top = lua_gettop(L);
    Buf code = {0};
    buf_fmt(&code, "return %s", expr);
    int bad = run_chunk(L, (char *)code.p, LUA_MULTRET, out);
    if (!bad) {
        for (int i = top + 1; i <= lua_gettop(L); i++) { if (i > top + 1) buf_str(out, ", "); show(L, i, 0, out); }
        if (lua_gettop(L) == top) buf_str(out, "(no value)");
        buf_str(out, "\n");
    }
    lua_settop(L, top);
    buf_free(&code);
    return bad;
}
int con_poke(const char *stmt, Buf *out) {
    lua_State *L = game(out);
    if (!L) return 1;
    int top = lua_gettop(L), bad = run_chunk(L, stmt, 0, out);
    lua_settop(L, top);
    return bad;
}
