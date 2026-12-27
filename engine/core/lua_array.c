/* array(n, [kind], [bytes]): typed arrays stored packed outside Lua tables, indexed from 0. */
#include "lua_array.h"
#include <stdio.h>
#include <string.h>
#include "lauxlib.h"
#include "algo_cost.h"
#include "lua_blob.h"
#include "p8.h"
#include "tc.h"

#define META "tc.array"

typedef enum { K_U8 = TC_AK_U8, K_I8 = TC_AK_I8, K_U16 = TC_AK_U16, K_I16 = TC_AK_I16, K_I32 = TC_AK_I32, K_F32 = TC_AK_F32, K_COUNT } kind_t;
static const char *const KIND_NAME[K_COUNT] = {"u8", "i8", "u16", "i16", "i32", "f32"};
static const uint8_t KIND_SIZE[K_COUNT] = {1, 1, 2, 2, 4, 4};
enum { MAX_BYTES = 1 << 26 };    /* The limit keeps n * size within an int. */

typedef struct { uint32_t n; uint32_t kind; } arr;
typedef struct { int32_t i; float f; } cell;

static uint8_t *data_of(arr *a) { return (uint8_t *)(a + 1); }
static const void *meta_id;

static arr *self(lua_State *L) {
    arr *a = (arr *)lua_touserdata(L, 1);
    int ok = a && lua_getmetatable(L, 1);
    if (ok) { ok = lua_topointer(L, -1) == meta_id; lua_pop(L, 1); }
    if (!ok) luaL_typeerror(L, 1, META);
    return a;
}

/* Chip cost model, added to the VM instruction: an element access costs 1 op (2 through __index or __newindex), bulk work costs by bytes. */
static void charge(uint32_t ops) { tc_chip_acc.lua_ops += ops; }
static void charge_fill(uint32_t bytes) { tc_algo_units((uint64_t)bytes * TC_ALGO_FILL_BYTE_64THS / 64); }

/* level is the stack level of the indexing Lua function: 0 on the fast path, 1 inside a C metamethod. */
static void note_range(lua_State *L, int level, const char *what, lua_Integer i, uint32_t n) {
    lua_Debug ar;
    char key[64], msg[128];
    if (!lua_getstack(L, level, &ar) || !lua_getinfo(L, "Sl", &ar)) ar.currentline = 0;
    snprintf(key, sizeof key, "array@%s:%d", ar.currentline > 0 ? ar.short_src : "?", ar.currentline);
    snprintf(msg, sizeof msg, "%s: index %ld is outside 0..%ld (reads give 0, writes are ignored) at line %d", what, (long)i, (long)n - 1, ar.currentline);
    p8_note(key, msg);
}

static void cell_from_num(int isint, lua_Integer iv, lua_Number fv, cell *c) {
    if (isint) { c->i = (int32_t)iv; c->f = (float)iv; return; }
    c->f = (float)fv;
    c->i = p8_floor_i32(c->f);
}

static void cell_from_lua(lua_State *L, int idx, cell *c) {
    if (lua_type(L, idx) == LUA_TNUMBER) cell_from_num(lua_isinteger(L, idx), lua_tointeger(L, idx), lua_tonumber(L, idx), c);
    else { c->f = p8_num(L, idx); c->i = p8_i32(L, idx); }
}

static void cell_get(kind_t k, const uint8_t *p, cell *c) {
    switch (k) {
    case K_U8: c->i = p[0]; break;
    case K_I8: c->i = (int8_t)p[0]; break;
    case K_U16: c->i = tcv_ld_u16(p, 0); break;
    case K_I16: c->i = tcv_ld_i16(p, 0); break;
    case K_I32: c->i = tcv_ld_i32(p, 0); break;
    case K_F32: c->f = tcv_ld_f32(p, 0); c->i = p8_floor_i32(c->f); return;
    case K_COUNT: break;
    }
    c->f = (float)c->i;
}

static void cell_put(kind_t k, const cell *c, uint8_t *p) {
    switch (k) {
    case K_U8: case K_I8: p[0] = (uint8_t)c->i; break;
    case K_U16: case K_I16: tcv_st_u16(p, 0, (uint16_t)c->i); break;
    case K_I32: tcv_st_i32(p, 0, c->i); break;
    case K_F32: tcv_st_f32(p, 0, c->f); break;
    case K_COUNT: break;
    }
}

static int key_of(lua_State *L, int idx, lua_Integer *out) {
    if (lua_type(L, idx) != LUA_TNUMBER) return 0;
    *out = lua_isinteger(L, idx) ? lua_tointeger(L, idx) : p8_i32(L, idx);
    return 1;
}

static int read_elem(lua_State *L, int via_call, arr *a, lua_Integer i, lua_Integer *iv, lua_Number *fv) {
    charge(1 + (uint32_t)via_call);
    if (i < 0 || i >= (lua_Integer)a->n) { note_range(L, via_call, "array read", i, a->n); *iv = 0; return 1; }
    cell c;
    cell_get((kind_t)a->kind, data_of(a) + (size_t)i * KIND_SIZE[a->kind], &c);
    if (a->kind == K_F32) { *fv = c.f; return 2; }
    *iv = c.i;
    return 1;
}

static void write_elem(lua_State *L, int via_call, arr *a, lua_Integer i, const cell *c) {
    charge(1 + (uint32_t)via_call);
    if (i < 0 || i >= (lua_Integer)a->n) { note_range(L, via_call, "array write", i, a->n); return; }
    cell_put((kind_t)a->kind, c, data_of(a) + (size_t)i * KIND_SIZE[a->kind]);
}

/* VM fast path for integer-index access to arrays, called from third_party/lua/lvm.c. Other keys and nil writes use a_index/a_newindex. */
static int fast_get(lua_State *L, const void *meta, void *mem, lua_Integer i, lua_Integer *iv, lua_Number *fv) {
    return meta == meta_id ? read_elem(L, 0, (arr *)mem, i, iv, fv) : 0;
}

static int fast_set(lua_State *L, const void *meta, void *mem, lua_Integer i, int isint, lua_Integer iv, lua_Number fv) {
    if (meta != meta_id) return 0;
    cell c;
    cell_from_num(isint, iv, fv, &c);
    write_elem(L, 0, (arr *)mem, i, &c);
    return 1;
}

static int a_index(lua_State *L) {
    arr *a = self(L);
    lua_Integer i, iv;
    lua_Number fv;
    if (!key_of(L, 2, &i)) {
        lua_pushvalue(L, 2);
        lua_rawget(L, lua_upvalueindex(1));
        return 1;
    }
    if (read_elem(L, 1, a, i, &iv, &fv) == 2) lua_pushnumber(L, fv); else lua_pushinteger(L, iv);
    return 1;
}

static int a_newindex(lua_State *L) {
    arr *a = self(L);
    lua_Integer i;
    if (!key_of(L, 2, &i)) { p8_note("array-field", "an array has only the indices 0..#a-1 and the methods fill, copy, pack"); return 0; }
    cell c;
    cell_from_lua(L, 3, &c);
    write_elem(L, 1, a, i, &c);
    return 0;
}

static int a_len(lua_State *L) { lua_pushinteger(L, self(L)->n); return 1; }

static int a_tostring(lua_State *L) {
    arr *a = self(L);
    lua_pushfstring(L, "array(%d, \"%s\")", (int)a->n, KIND_NAME[a->kind]);
    return 1;
}

static uint32_t from_index(lua_State *L, int idx, uint32_t len, uint32_t *start) {
    lua_Integer i = lua_isnoneornil(L, idx) ? 0 : p8_i32(L, idx);
    *start = 0;
    if (i >= 0 && i < (lua_Integer)len) { *start = (uint32_t)i; return len - (uint32_t)i; }
    if (i != 0 || len != 0) note_range(L, 1, "array range", i, len);
    return 0;
}

static uint32_t count_at(lua_State *L, int idx, uint32_t avail) {
    if (lua_isnoneornil(L, idx)) return avail;
    lua_Integer n = p8_i32(L, idx);
    return n < 0 ? 0 : (uint32_t)n < avail ? (uint32_t)n : avail;
}

static int a_fill(lua_State *L) {
    arr *a = self(L);
    uint32_t start, n;
    n = count_at(L, 4, from_index(L, 3, a->n, &start));
    kind_t k = (kind_t)a->kind;
    size_t sz = KIND_SIZE[k];
    uint8_t *p = data_of(a) + start * sz, one[4];
    cell c;
    cell_from_lua(L, 2, &c);
    cell_put(k, &c, one);
    if (sz == 1) memset(p, one[0], n);
    else for (uint32_t j = 0; j < n; j++) memcpy(p + j * sz, one, sz);
    charge_fill(n * (uint32_t)sz);
    return 0;
}

static int a_copy(lua_State *L) {
    arr *a = self(L), *s = (arr *)luaL_testudata(L, 2, META);
    uint32_t blen = 0, si, di;
    const uint8_t *sp = s ? data_of(s) : tc_blob_bytes(L, 2, &blen);
    if (!sp) return luaL_argerror(L, 2, "an array or a data() blob expected");
    kind_t sk = s ? (kind_t)s->kind : K_U8, dk = (kind_t)a->kind;
    uint32_t have = from_index(L, 3, s ? s->n : blen, &si), room = from_index(L, 4, a->n, &di);
    uint32_t n = count_at(L, 5, have < room ? have : room);
    size_t ss = KIND_SIZE[sk], ds = KIND_SIZE[dk];
    if (sk == dk) memmove(data_of(a) + di * ds, sp + si * ss, n * ds);
    else for (uint32_t j = 0; j < n; j++) {
        cell c;
        cell_get(sk, sp + (si + j) * ss, &c);
        cell_put(dk, &c, data_of(a) + (di + j) * ds);
    }
    tc_algo_units(sk == dk ? (uint64_t)n * ds * TC_ALGO_COPY_BYTE_64THS / 64 : (uint64_t)n * TC_ALGO_COPY_CONVERT_UNITS);
    return 0;
}

static int a_pack(lua_State *L) {
    arr *a = self(L);
    uint32_t start, n = count_at(L, 3, from_index(L, 2, a->n, &start));
    size_t sz = KIND_SIZE[a->kind];
    lua_pushlstring(L, (const char *)data_of(a) + start * sz, n * sz);
    tc_algo_units((uint64_t)n * sz * TC_ALGO_EQUAL_BYTE_64THS / 64);
    return 1;
}

const uint8_t *tc_array_bytes(lua_State *L, int idx, uint32_t *len) {
    arr *a = (arr *)luaL_testudata(L, idx, META);
    if (!a) return NULL;
    *len = a->n * KIND_SIZE[a->kind];
    return data_of(a);
}

int tc_array_view(lua_State *L, int idx, tc_view *v) {
    arr *a = (arr *)luaL_testudata(L, idx, META);
    if (!a) return 0;
    v->p = data_of(a);
    v->n = a->n;
    v->kind = (int)a->kind;
    return 1;
}

static int l_array(lua_State *L) {
    lua_Integer n = p8_i32(L, 1);
    kind_t k = K_I32;
    if (!lua_isnoneornil(L, 2)) {
        const char *name = luaL_checkstring(L, 2);
        for (k = K_U8; k < K_COUNT && strcmp(name, KIND_NAME[k]); k++) {}
        if (k == K_COUNT) return luaL_argerror(L, 2, "kind must be \"u8\", \"i8\", \"u16\", \"i16\", \"i32\" or \"f32\"");
    }
    if (n < 0 || n > MAX_BYTES / KIND_SIZE[k]) return luaL_argerror(L, 1, "size must be 0 .. 67108864 bytes");
    size_t bytes = (size_t)n * KIND_SIZE[k], have = 0;
    const char *src = NULL;
    uint32_t blen;
    if (lua_type(L, 3) == LUA_TSTRING) src = lua_tolstring(L, 3, &have);
    else if (!lua_isnoneornil(L, 3)) {
        src = (const char *)tc_blob_bytes(L, 3, &blen);
        if (!src) return luaL_argerror(L, 3, "a string or a data() blob expected");
        have = blen;
    }
    lua_Integer off = lua_isnoneornil(L, 4) ? 0 : p8_i32(L, 4);
    if (off < 0 || (src && (size_t)off > have)) return luaL_argerror(L, 4, "offset outside the bytes");
    if (src) { src += off; have -= (size_t)off; }
    arr *a = (arr *)lua_newuserdatauv(L, sizeof *a + bytes, 0);
    a->n = (uint32_t)n;
    a->kind = (uint32_t)k;
    memset(data_of(a), 0, bytes);
    if (src) memcpy(data_of(a), src, have < bytes ? have : bytes);
    luaL_setmetatable(L, META);
    tc_algo_units((uint64_t)bytes * TC_ALGO_NEW_BYTE_64THS / 64);
    return 1;
}

extern int (*tc_lua_udget)(lua_State *L, const void *meta, void *mem, lua_Integer i, lua_Integer *iv, lua_Number *fv);
extern int (*tc_lua_udset)(lua_State *L, const void *meta, void *mem, lua_Integer i, int isint, lua_Integer iv, lua_Number fv);

void tc_array_open(lua_State *L) {
    static const luaL_Reg methods[] = {{"fill", a_fill}, {"copy", a_copy}, {"pack", a_pack}, {NULL, NULL}};
    static const luaL_Reg metamethods[] = {{"__len", a_len}, {"__tostring", a_tostring}, {"__newindex", a_newindex}, {NULL, NULL}};
    tc_lua_udget = fast_get;
    tc_lua_udset = fast_set;
    if (luaL_newmetatable(L, META)) {
        meta_id = lua_topointer(L, -1);
        luaL_setfuncs(L, metamethods, 0);
        luaL_newlib(L, methods);
        lua_pushcclosure(L, a_index, 1);
        lua_setfield(L, -2, "__index");
    }
    lua_pop(L, 1);
    lua_pushcfunction(L, l_array);
    lua_setglobal(L, "array");
}
