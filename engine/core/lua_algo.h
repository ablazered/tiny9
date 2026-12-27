#ifndef TC_LUA_ALGO_H
#define TC_LUA_ALGO_H
#include "lua.h"
#include "lauxlib.h"
#include "algo.h"
#include "p8.h"
#include "tc.h"

/* Registers the library and resets noise() for a new program. Call after tc_array_open and tc_sheet_open. */
void tc_algo_open(lua_State *L);
void tc_algo_add_methods(lua_State *L, const luaL_Reg *methods);
void *tc_algo_scratch(lua_State *L, size_t bytes);   /* Working memory for one call, 8-byte aligned. The next call reuses the memory. Leaves one value on the stack. */
uint32_t *tc_algo_order(lua_State *L, const void *key, uint32_t n);   /* Order memo of n + 1 numbers, kept between calls. NULL when n is large. Leaves one value on the stack. */
void tc_algo_grid_open(lua_State *L);
void tc_algo_bulk_open(lua_State *L);
void tc_algo_ser_open(lua_State *L);

void tc_algo_geom_open(lua_State *L);
void tc_algo_box_open(lua_State *L);
void tc_algo_xform_open(lua_State *L);
void tc_algo_sort_open(lua_State *L);

static inline int tc_algo_flag(lua_State *L, int i) { return lua_isboolean(L, i) ? lua_toboolean(L, i) : lua_isnumber(L, i) && lua_tonumber(L, i) != 0; }
tc_span tc_algo_span_at(lua_State *L, const tc_view *v, int ii, int ni, int si, uint32_t i_default, uint32_t step_default);
tc_view tc_algo_array_arg(lua_State *L, int i);
void tc_algo_math_open(lua_State *L);
void tc_dlist_open(lua_State *L);
#endif
