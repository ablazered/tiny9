/* lua_array.h - the array() global of run_lua.c (). */
#ifndef TC_LUA_ARRAY_H
#define TC_LUA_ARRAY_H
#include <stdint.h>
#include "lua.h"
#include "algo.h"

/* Registers array(n, [kind], [bytes]). Call after tc_blob_open: a blob may be the source of the bytes. */
void tc_array_open(lua_State *L);
/* Returns the bytes of the array() userdata at idx in memory order, or NULL for other values. *len gets the byte count. */
const uint8_t *tc_array_bytes(lua_State *L, int idx, uint32_t *len);
/* Fills *v from the array() userdata at idx. Returns 0 when the value is not an array. */
int tc_array_view(lua_State *L, int idx, tc_view *v);
#endif
