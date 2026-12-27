#ifndef TC_LUA_SHEET_H
#define TC_LUA_SHEET_H
#include "lua.h"

/* Call after tc_p8_open. The call replaces the stubs and frees the previous program's sheets and maps. */
void tc_sheet_open(lua_State *L);
#endif
