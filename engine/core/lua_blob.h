/* lua_blob.h - the data("name") global of run_lua.c. */
#ifndef TC_LUA_BLOB_H
#define TC_LUA_BLOB_H
#include <stdint.h>
#include "cart.h"
#include "lua.h"

/* Registers data() in the Lua state. With a table, blobs are at base + offset. Without a table, the list is empty and every name gives nil. */
/* Returns the bytes of the data() userdata at idx and stores the byte count in *len. Returns NULL for any other value. */
const uint8_t *tc_blob_bytes(lua_State *L, int idx, uint32_t *len);
void tc_blob_open(lua_State *L, const uint8_t *base, const tc_blob_table *table);
#endif
