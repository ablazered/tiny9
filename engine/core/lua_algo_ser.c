/* Lua serialization. Format v1: version byte 1, then a value as a tag (enum order) and data. Table: n, values 1..n, m, pairs. Ref 0 is the first table. */
#include "lua_algo.h"
#include "algo_cost.h"

enum { TAG_NIL, TAG_FALSE, TAG_TRUE, TAG_INT, TAG_FLOAT, TAG_STRING, TAG_TABLE, TAG_REF, VERSION = 1, MAX_DEPTH = 64,
       LEVEL_SLOTS = 10 };      /* Maximum Lua stack slots per nesting level. A C function has 20 slots, so each level reserves its own. */

/* The output is a userdata at a fixed stack index. luaL_Buffer needs its slot on top of the stack, but nested values push above it. */
typedef struct { lua_State *L; uint8_t *p; size_t len, cap; int buf, ids, nid; } enc;

static void put(enc *e, const void *src, size_t n) {
    if (e->len + n > e->cap) {
        size_t cap = e->cap * 2 > e->len + n ? e->cap * 2 : e->len + n + 256;
        uint8_t *np = lua_newuserdatauv(e->L, cap, 0);
        memcpy(np, e->p, e->len);
        lua_replace(e->L, e->buf);
        e->p = np;
        e->cap = cap;
    }
    memcpy(e->p + e->len, src, n);
    e->len += n;
}

static void put_byte(enc *e, int b) { uint8_t c = (uint8_t)b; put(e, &c, 1); }

static void put_varint(enc *e, uint32_t v) {
    for (; v >= 0x80; v >>= 7) put_byte(e, (int)(v | 0x80));
    put_byte(e, (int)v);
}

static int storable(int t) { return t == LUA_TNIL || t == LUA_TBOOLEAN || t == LUA_TNUMBER || t == LUA_TSTRING || t == LUA_TTABLE; }

static void encode(enc *e, int idx, int depth);

static void encode_table(enc *e, int idx, int depth) {
    lua_State *L = e->L;
    luaL_checkstack(L, LEVEL_SLOTS, "serialize");
    lua_pushvalue(L, idx);
    lua_rawget(L, e->ids);
    if (!lua_isnil(L, -1)) { put_byte(e, TAG_REF); put_varint(e, (uint32_t)lua_tointeger(L, -1) - 1); lua_pop(L, 1); return; }
    lua_pop(L, 1);
    if (depth >= MAX_DEPTH) { p8_note("serialize-depth", "serialize: tables nested deeper than 64 are stored as nil"); put_byte(e, TAG_NIL); return; }
    lua_pushvalue(L, idx);
    lua_pushinteger(L, ++e->nid);
    lua_rawset(L, e->ids);
    lua_Unsigned n = lua_rawlen(L, idx);
    put_byte(e, TAG_TABLE);
    put_varint(e, (uint32_t)n);
    for (lua_Unsigned i = 1; i <= n; i++) {
        lua_rawgeti(L, idx, (lua_Integer)i);
        encode(e, -1, depth + 1);
        lua_pop(L, 1);
    }
    uint32_t m = 0;
    for (int pass = 0; pass < 2; pass++) {
        if (pass) put_varint(e, m);
        lua_pushnil(L);
        while (lua_next(L, idx)) {
            int skip = (lua_isinteger(L, -2) && lua_tointeger(L, -2) >= 1 && (lua_Unsigned)lua_tointeger(L, -2) <= n) || !storable(lua_type(L, -1)) || !storable(lua_type(L, -2));
            if (!skip && pass) { encode(e, -2, depth + 1); encode(e, -1, depth + 1); }
            m += !skip && !pass;
            if (skip && !storable(lua_type(L, -1))) p8_note_line(L, "serialize", "serialize: a function, userdata or thread inside a table is left out");
            lua_pop(L, 1);
        }
    }
}

static void encode(enc *e, int idx, int depth) {
    lua_State *L = e->L;
    idx = lua_absindex(L, idx);
    switch (lua_type(L, idx)) {
    case LUA_TBOOLEAN: put_byte(e, lua_toboolean(L, idx) ? TAG_TRUE : TAG_FALSE); break;
    case LUA_TNUMBER:
        if (lua_isinteger(L, idx)) {
            int32_t i = (int32_t)lua_tointeger(L, idx);
            put_byte(e, TAG_INT);
            put_varint(e, ((uint32_t)i << 1) ^ (uint32_t)(i >> 31));
        } else {
            float f = (float)lua_tonumber(L, idx);
            put_byte(e, TAG_FLOAT);
            put(e, &f, 4);   /* All engine targets are little endian. */
        }
        break;
    case LUA_TSTRING: {
        size_t n;
        const char *s = lua_tolstring(L, idx, &n);
        put_byte(e, TAG_STRING);
        put_varint(e, (uint32_t)n);
        put(e, s, n);
        break;
    }
    case LUA_TTABLE: encode_table(e, idx, depth); break;
    default: put_byte(e, TAG_NIL); break;
    }
}

static int l_serialize(lua_State *L) {
    enc e = {L, NULL, 0, 0, 3, 2, 0};
    lua_settop(L, 1);
    lua_newtable(L);
    e.p = lua_newuserdatauv(L, 256, 0);
    e.cap = 256;
    put_byte(&e, VERSION);
    encode(&e, 1, 0);
    lua_pushlstring(L, (const char *)e.p, e.len);
    tc_algo_units((uint64_t)e.len * TC_ALGO_SERIALIZE_BYTE);
    return 1;
}

/* ---- decoding: every read is bounds-checked; a failure leaves a message in err ---- */
typedef struct { lua_State *L; const uint8_t *p, *end; int ids, nid; const char *err; } dec;

static int fail(dec *d, const char *msg) { d->err = msg; return 0; }

static int get_varint(dec *d, uint32_t *out) {
    uint32_t v = 0;
    for (int shift = 0; shift < 35; shift += 7) {
        if (d->p >= d->end) return fail(d, "the data ends in the middle of a number");
        uint8_t b = *d->p++;
        v |= (uint32_t)(b & 0x7f) << shift;
        if (!(b & 0x80)) { *out = v; return 1; }
    }
    return fail(d, "a number is too long");
}

static int decode(dec *d, int depth);

static int decode_table(dec *d, int depth) {
    lua_State *L = d->L;
    uint32_t n, m, avail;
    if (depth >= MAX_DEPTH) return fail(d, "tables nested too deeply");
    if (!get_varint(d, &n)) return 0;
    avail = (uint32_t)(d->end - d->p);
    if (n > avail) return fail(d, "the data is too short for its table");
    luaL_checkstack(L, LEVEL_SLOTS, "deserialize");
    lua_createtable(L, (int)n, 0);
    lua_pushvalue(L, -1);
    lua_rawseti(L, d->ids, ++d->nid);
    for (uint32_t i = 1; i <= n; i++) {
        if (!decode(d, depth + 1)) return 0;
        lua_rawseti(L, -2, (lua_Integer)i);
    }
    if (!get_varint(d, &m)) return 0;
    if (m > (uint32_t)(d->end - d->p)) return fail(d, "the data is too short for its table");
    for (uint32_t i = 0; i < m; i++) {
        if (!decode(d, depth + 1) || !decode(d, depth + 1)) return 0;
        if (lua_isnil(L, -2) || (lua_type(L, -2) == LUA_TNUMBER && lua_tonumber(L, -2) != lua_tonumber(L, -2))) return fail(d, "a table key is nil or NaN");
        lua_rawset(L, -3);
    }
    return 1;
}

static int decode(dec *d, int depth) {
    lua_State *L = d->L;
    uint32_t v;
    if (d->p >= d->end) return fail(d, "the data ends too early");
    switch (*d->p++) {
    case TAG_NIL: lua_pushnil(L); return 1;
    case TAG_FALSE: lua_pushboolean(L, 0); return 1;
    case TAG_TRUE: lua_pushboolean(L, 1); return 1;
    case TAG_INT:
        if (!get_varint(d, &v)) return 0;
        lua_pushinteger(L, (int32_t)(v >> 1) ^ -(int32_t)(v & 1));
        return 1;
    case TAG_FLOAT: {
        float f;
        if (d->end - d->p < 4) return fail(d, "the data ends in the middle of a number");
        memcpy(&f, d->p, 4);
        d->p += 4;
        lua_pushnumber(L, f);
        return 1;
    }
    case TAG_STRING:
        if (!get_varint(d, &v)) return 0;
        if (v > (uint32_t)(d->end - d->p)) return fail(d, "the data ends in the middle of a string");
        lua_pushlstring(L, (const char *)d->p, v);
        d->p += v;
        return 1;
    case TAG_TABLE: return decode_table(d, depth);
    case TAG_REF:
        if (!get_varint(d, &v)) return 0;
        if (v >= (uint32_t)d->nid) return fail(d, "a reference to a table that does not exist");
        lua_rawgeti(L, d->ids, (lua_Integer)v + 1);
        return 1;
    default: return fail(d, "unknown data");
    }
}

static int fail_nil(lua_State *L, const char *msg) { lua_pushnil(L); lua_pushstring(L, msg); return 2; }

static int l_deserialize(lua_State *L) {
    size_t n;
    const char *s = lua_isstring(L, 1) ? lua_tolstring(L, 1, &n) : NULL;
    if (!s) return fail_nil(L, "a string expected");
    lua_settop(L, 1);
    lua_newtable(L);
    dec d = {L, (const uint8_t *)s, (const uint8_t *)s + n, 2, 0, NULL};
    tc_algo_units((uint64_t)n * TC_ALGO_DESERIALIZE_BYTE);
    if (n < 1 || (uint8_t)s[0] != VERSION) return fail_nil(L, "not data made by serialize (wrong first byte)");
    d.p++;
    if (!decode(&d, 0)) { lua_settop(L, 1); return fail_nil(L, d.err); }
    if (d.p != d.end) { lua_settop(L, 1); return fail_nil(L, "extra bytes after the data"); }
    return 1;
}

void tc_algo_ser_open(lua_State *L) {
    static const luaL_Reg globals[] = {{"serialize", l_serialize}, {"deserialize", l_deserialize}, {NULL, NULL}};
    lua_pushglobaltable(L);
    luaL_setfuncs(L, globals, 0);
    lua_pop(L, 1);
}
