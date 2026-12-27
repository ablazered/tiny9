/* data("name") for Lua carts (read-only blobs outside the Lua heap, readable like strings) and _require_part. */
#include "lua_blob.h"
#include <stdio.h>
#include <string.h>
#include "lauxlib.h"
#include "arena.h"
#include "expand.h"
#include "p8.h"

#define META "tc.blob"

void tc_lua_code_part(lua_State *L);

int tc_str_unpack(lua_State *L, const char *fmt, const char *data, size_t ld, lua_Integer ipos);   /* From third_party/lua/lstrlib.c. */

/* Data cart blobs share one scratch window. epoch: window use count at blob creation (0: the cart's own blob). A new use voids the blob. */
typedef struct { const uint8_t *p; uint32_t len, epoch; } blob_ud;

__attribute__((weak)) int tc_expand_names(void (*name)(void *, const uint8_t *, uint32_t), void *ctx) { (void)name; (void)ctx; return 0; }
__attribute__((weak)) int tc_expand_read(const uint8_t *name, uint32_t n, const uint8_t **p, uint32_t *len, char *why, unsigned why_len) { (void)name; (void)n; (void)p; (void)len; (void)why; (void)why_len; return -1; }

__attribute__((weak)) int tc_expand_carts(void) { return 0; }
__attribute__((weak)) int tc_data_read(const char *name, int off, uint8_t *dst, int len) { (void)name; (void)off; (void)dst; (void)len; return -1; }
__attribute__((weak)) uint32_t tc_arena_scratch_epoch(void) { return 0; }

static void check_fresh(lua_State *L, const blob_ud *b) {
    if (b->epoch && b->epoch != tc_arena_scratch_epoch()) luaL_error(L, "data: this blob of a data cart was replaced by a later data(name) of another one: read what you need before the next");
}

static const uint8_t *blob_base;
static const tc_blob_table *blob_tab;

static blob_ud *self(lua_State *L) { blob_ud *b = (blob_ud *)luaL_checkudata(L, 1, META); check_fresh(L, b); return b; }

static size_t start_pos(lua_Integer pos, size_t len) {
    if (pos > 0) return (size_t)pos;
    if (pos == 0) return 1;
    if (pos < -(lua_Integer)len) return 1;
    return len + (size_t)pos + 1;
}
static size_t end_pos(lua_Integer pos, size_t len) {
    if (pos > (lua_Integer)len) return len;
    if (pos >= 0) return (size_t)pos;
    if (pos < -(lua_Integer)len) return 0;
    return len + (size_t)pos + 1;
}

const uint8_t *tc_blob_bytes(lua_State *L, int idx, uint32_t *len) {
    const blob_ud *b = (const blob_ud *)luaL_testudata(L, idx, META);
    if (!b) return NULL;
    check_fresh(L, b);
    *len = b->len;
    return b->p;
}

static int b_len(lua_State *L) { lua_pushinteger(L, (lua_Integer)self(L)->len); return 1; }

static int b_byte(lua_State *L) {
    blob_ud *b = self(L);
    lua_Integer pi = luaL_optinteger(L, 2, 1);
    size_t i = start_pos(pi, b->len), j = end_pos(luaL_optinteger(L, 3, pi), b->len);
    if (i > j) return 0;
    int n = (int)(j - i + 1);
    luaL_checkstack(L, n, "blob slice too long");
    for (int k = 0; k < n; k++) lua_pushinteger(L, b->p[i - 1 + (size_t)k]);
    return n;
}

static int b_sub(lua_State *L) {
    blob_ud *b = self(L);
    size_t i = start_pos(luaL_checkinteger(L, 2), b->len), j = end_pos(luaL_optinteger(L, 3, -1), b->len);
    if (i > j) lua_pushliteral(L, "");
    else lua_pushlstring(L, (const char *)b->p + i - 1, j - i + 1);
    return 1;
}

static int b_unpack(lua_State *L) {
    blob_ud *b = self(L);
    return tc_str_unpack(L, luaL_checkstring(L, 2), (const char *)b->p, b->len, luaL_optinteger(L, 3, 1));
}

static int b_tostring(lua_State *L) {
    lua_pushfstring(L, "data(%d bytes)", (int)self(L)->len);
    return 1;
}

static int b_readonly(lua_State *L) { return luaL_error(L, "data is read-only"); }

static const luaL_Reg methods[] = {{"byte", b_byte}, {"sub", b_sub}, {"unpack", b_unpack}, {NULL, NULL}};
static const luaL_Reg metamethods[] = {{"__len", b_len}, {"__tostring", b_tostring}, {"__newindex", b_readonly}, {NULL, NULL}};

static void push_name(void *ctx, const uint8_t *s, uint32_t n) {
    lua_State *L = ctx;
    lua_pushlstring(L, (const char *)s, n);
    lua_rawseti(L, -2, (lua_Integer)lua_rawlen(L, -2) + 1);
}

static int l_data(lua_State *L) {
    uint32_t own = blob_tab ? blob_tab->count : 0;
    if (lua_isnoneornil(L, 1)) {
        lua_createtable(L, (int)own, 0);
        for (uint32_t i = 0; i < own; i++) push_name(L, blob_tab->blob[i].name, blob_tab->blob[i].name_len);
        tc_expand_names(push_name, L);
        return 1;
    }
    size_t n;
    const char *name = luaL_checklstring(L, 1, &n);
    lua_pushvalue(L, 1);
    if (lua_rawget(L, lua_upvalueindex(1)) != LUA_TNIL) return 1;
    lua_pop(L, 1);
    for (uint32_t i = 0; i < own; i++) {
        const tc_blob *e = &blob_tab->blob[i];
        if (e->name_len != n || memcmp(e->name, name, n)) continue;
        blob_ud *b = (blob_ud *)lua_newuserdatauv(L, sizeof *b, 0);
        *b = (blob_ud){blob_base + e->off, e->len, 0};
        luaL_setmetatable(L, META);
        lua_pushvalue(L, 1);
        lua_pushvalue(L, -2);
        lua_rawset(L, lua_upvalueindex(1));
        return 1;
    }
    const uint8_t *p;
    uint32_t len;
    char why[200];
    int r = tc_expand_read((const uint8_t *)name, (uint32_t)n, &p, &len, why, sizeof why);
    if (r == -2) return luaL_error(L, "data(\"%s\"): %s", name, why);
    if (r == 0) {
        blob_ud *b = (blob_ud *)lua_newuserdatauv(L, sizeof *b, 0);
        *b = (blob_ud){p, len, tc_arena_scratch_epoch()};
        luaL_setmetatable(L, META);
        return 1;
    }
    char key[48], msg[128];
    snprintf(key, sizeof key, "data:%s", name);
    snprintf(msg, sizeof msg, "data: no blob %.60s (own cart, %d expansion carts searched)", name, tc_expand_carts());
    p8_note(key, msg);
    lua_pushnil(L);
    return 1;
}

static int l_require_part(lua_State *L) {
    size_t n;
    const char *name = luaL_checklstring(L, 1, &n);
    lua_pushvalue(L, 1);
    if (lua_rawget(L, lua_upvalueindex(1)) != LUA_TNIL) {
        if (!lua_toboolean(L, -1)) return luaL_error(L, "require(\"%s\"): the part requires itself (a loop), or failed when it was first loaded", name);
        return 1;
    }
    lua_pop(L, 1);
    if (!blob_tab || n + 4 > TC_BLOB_NAME_MAX) return 0;
    for (uint32_t i = 0; i < blob_tab->count; i++) {
        const tc_blob *e = &blob_tab->blob[i];
        if (e->name_len != n + 4 || memcmp(e->name, name, n) || memcmp(e->name + n, ".lua", 4)) continue;
        lua_pushvalue(L, 1);
        lua_pushboolean(L, 0);
        lua_rawset(L, lua_upvalueindex(1));
        lua_pushfstring(L, "=%s.lua", name);
        if (luaL_loadbufferx(L, (const char *)blob_base + e->off, e->len, lua_tostring(L, -1), "t") != LUA_OK) return lua_error(L);
        tc_lua_code_part(L);
        lua_pushvalue(L, 1);
        lua_call(L, 1, 1);
        if (lua_isnil(L, -1)) { lua_pop(L, 1); lua_pushboolean(L, 1); }
        lua_pushvalue(L, 1);
        lua_pushvalue(L, -2);
        lua_rawset(L, lua_upvalueindex(1));
        return 1;
    }
    return 0;
}

void tc_blob_open(lua_State *L, const uint8_t *base, const tc_blob_table *table) {
    blob_base = base;
    blob_tab = table;
    if (luaL_newmetatable(L, META)) {
        luaL_setfuncs(L, metamethods, 0);
        luaL_newlib(L, methods);
        lua_setfield(L, -2, "__index");
    }
    lua_pop(L, 1);
    lua_newtable(L);
    lua_pushcclosure(L, l_data, 1);
    lua_setglobal(L, "data");
    lua_newtable(L);
    lua_pushcclosure(L, l_require_part, 1);
    lua_setglobal(L, "_require_part");
}
