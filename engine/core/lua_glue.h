#ifndef TC_LUA_GLUE_H
#define TC_LUA_GLUE_H
#include <string.h>
#include "lua.h"
#include "lauxlib.h"
#include "lua_blob.h"

typedef struct { const char *name; int value; } api_const;

/* Lua numbers are floats with LUA_32BITS. Fractions are truncated, and NaN becomes 0. */
static inline int tc_checkint(lua_State *S, int i) {
    if (lua_isinteger(S, i)) return (int)lua_tointeger(S, i);
    lua_Number n = luaL_checknumber(S, i);
    return n != n ? 0 : n > 1e9f ? 1000000000 : n < -1e9f ? -1000000000 : (int)n;
}

static inline void tc_checkstr(lua_State *S, int i, char out[256]) {
    size_t n;
    const char *s = luaL_checklstring(S, i, &n);
    n = n > 255 ? 255 : n;
    memcpy(out, s, n);
    out[n] = 0;
}

static inline const uint8_t *tc_checkbytes(lua_State *S, int i, size_t *n) {
    uint32_t blen;
    const uint8_t *b = tc_blob_bytes(S, i, &blen);
    if (b) { *n = blen; return b; }
    return (const uint8_t *)luaL_checklstring(S, i, n);
}

/* For bytes that are read after the call returns. A string stays referenced in the registry, safe from GC, until the next call of this function. */
static inline const uint8_t *tc_checkkept(lua_State *S, int i, size_t *n) {
    uint32_t blen;
    const uint8_t *b = tc_blob_bytes(S, i, &blen);
    if (b) { *n = blen; return b; }
    const char *p = luaL_checklstring(S, i, n);
    lua_pushvalue(S, i);
    lua_setfield(S, LUA_REGISTRYINDEX, "tc_kept_bytes");
    return (const uint8_t *)p;
}

static inline int tc_fail(lua_State *S, const char *msg) {
    lua_pushnil(S);
    lua_pushstring(S, msg);
    return 2;
}
#endif
