#ifndef TC_LUA_COLS_H
#define TC_LUA_COLS_H
#include "lua.h"
#include "cols.h"
#include "p8.h"
#include "p8_c.h"

tc_bytes tc_lua_bytes(lua_State *L, int i, int kind, const char *what);   /* Returns the bytes of an array() argument of that kind (algo.h TC_AK_*), or raises an argument error. */
void tc_lua_camera(lua_State *L, int i, tc_cam *c);
void tc_cols_open(lua_State *L);        /* Call after tc_array_open. */
#endif
