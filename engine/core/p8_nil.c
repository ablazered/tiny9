/* Metatables that make Lua accept nil, booleans and numbers where a table or number is expected, instead of raising an error. */
#include "p8.h"
#include <stdio.h>

static void to_number(lua_State *L, int i) {
    if (lua_isnil(L, i)) lua_pushinteger(L, 0);
    else if (lua_type(L, i) == LUA_TBOOLEAN) lua_pushinteger(L, lua_toboolean(L, i));
    else return;
    lua_replace(L, i);
}

static void to_text(lua_State *L, int i) {
    if (lua_isnil(L, i) || lua_type(L, i) == LUA_TBOOLEAN) {
        luaL_tolstring(L, i, NULL);
        lua_replace(L, i);
    }
}

static const char *kind(lua_State *L, int i) { return lua_isnil(L, i) ? "nil" : lua_type(L, i) == LUA_TBOOLEAN ? "boolean" : "number"; }

static void note_value(lua_State *L, int i, int text) {
    const char *k = kind(L, i), *what = text ? (lua_isnil(L, i) ? "\"nil\"" : "text") : (lua_isnil(L, i) ? "0" : "a number");
    char msg[80];
    snprintf(msg, sizeof msg, "%s used as %s", k, what);
    p8_note_line(L, text ? "value-as-text" : "value-as-number", msg);
}

static int lenient_arith(lua_State *L) {
    int op = (int)lua_tointeger(L, lua_upvalueindex(1));
    note_value(L, lua_isnil(L, 1) || lua_type(L, 1) == LUA_TBOOLEAN ? 1 : 2, 0);
    to_number(L, 1);
    to_number(L, 2);
    lua_settop(L, (op == LUA_OPUNM || op == LUA_OPBNOT) ? 1 : 2);
    lua_arith(L, op);
    return 1;
}

static int lenient_compare(lua_State *L) {
    int op = (int)lua_tointeger(L, lua_upvalueindex(1));
    note_value(L, lua_isnil(L, 1) || lua_type(L, 1) == LUA_TBOOLEAN ? 1 : 2, 0);
    to_number(L, 1);
    to_number(L, 2);
    lua_pushboolean(L, lua_compare(L, 1, 2, op));
    return 1;
}

static int lenient_concat(lua_State *L) {
    note_value(L, lua_isnil(L, 1) || lua_type(L, 1) == LUA_TBOOLEAN ? 1 : 2, 1);
    to_text(L, 1);
    to_text(L, 2);
    lua_settop(L, 2);
    lua_concat(L, 2);
    return 1;
}

static int lenient_index(lua_State *L) {
    char msg[96];
    if (lua_type(L, 2) == LUA_TSTRING) snprintf(msg, sizeof msg, "%s indexed (.%.40s): the result is nil", kind(L, 1), lua_tostring(L, 2));
    else snprintf(msg, sizeof msg, "%s indexed: the result is nil", kind(L, 1));
    p8_note_line(L, "value-index", msg);
    return 0;
}

static int lenient_newindex(lua_State *L) {
    char msg[64];
    snprintf(msg, sizeof msg, "write into %s ignored", kind(L, 1));
    p8_note_line(L, "value-newindex", msg);
    return 0;
}

static int lenient_len(lua_State *L) {
    char msg[64];
    snprintf(msg, sizeof msg, "length of %s is 0", kind(L, 1));
    p8_note_line(L, "value-len", msg);
    lua_pushinteger(L, 0);
    return 1;
}

static int no_items(lua_State *L) { (void)L; return 0; }

static int lenient_pairs(lua_State *L) {
    char msg[64];
    snprintf(msg, sizeof msg, "pairs(%s) has no items", kind(L, 1));
    p8_note_line(L, "value-pairs", msg);
    lua_pushcfunction(L, no_items);
    return 1;
}

static int lenient_call(lua_State *L) {
    p8_note_line(L, "number-call", "a number was called; the number is the result");
    lua_pushvalue(L, 1);
    return 1;
}

typedef struct { const char *event; int op; } Op;

static void set_fn(lua_State *L, const char *event, lua_CFunction f, int op, int with_op) {
    if (with_op) { lua_pushinteger(L, op); lua_pushcclosure(L, f, 1); } else lua_pushcfunction(L, f);
    lua_setfield(L, -2, event);
}

static void install(lua_State *L, int numeric, int text, int call) {
    static const Op ARITH[] = {{"__add", LUA_OPADD}, {"__sub", LUA_OPSUB}, {"__mul", LUA_OPMUL}, {"__div", LUA_OPDIV}, {"__idiv", LUA_OPIDIV},
                               {"__mod", LUA_OPMOD}, {"__pow", LUA_OPPOW}, {"__unm", LUA_OPUNM}, {"__band", LUA_OPBAND}, {"__bor", LUA_OPBOR},
                               {"__bxor", LUA_OPBXOR}, {"__shl", LUA_OPSHL}, {"__shr", LUA_OPSHR}, {"__bnot", LUA_OPBNOT}};
    static const Op COMPARE[] = {{"__lt", LUA_OPLT}, {"__le", LUA_OPLE}};
    lua_createtable(L, 0, 20);
    if (numeric) {
        for (size_t i = 0; i < sizeof ARITH / sizeof ARITH[0]; i++) set_fn(L, ARITH[i].event, lenient_arith, ARITH[i].op, 1);
        for (size_t i = 0; i < sizeof COMPARE / sizeof COMPARE[0]; i++) set_fn(L, COMPARE[i].event, lenient_compare, COMPARE[i].op, 1);
    }
    set_fn(L, "__len", lenient_len, 0, 0);
    if (text) set_fn(L, "__concat", lenient_concat, 0, 0);
    set_fn(L, "__index", lenient_index, 0, 0);
    set_fn(L, "__newindex", lenient_newindex, 0, 0);
    set_fn(L, "__pairs", lenient_pairs, 0, 0);
    if (call) set_fn(L, "__call", lenient_call, 0, 0);
    lua_setmetatable(L, -2);
}

void p8_nil_open(lua_State *L) {
    lua_pushnil(L);
    install(L, 1, 1, 0);
    lua_pop(L, 1);
    lua_pushboolean(L, 0);
    install(L, 1, 1, 0);
    lua_pop(L, 1);
    lua_pushinteger(L, 0);
    install(L, 0, 0, 1);
    lua_pop(L, 1);
}
