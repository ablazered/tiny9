/* Gets the Lua compiler error of a program that the engine repairs and runs. The repair hides the faulty line. */
#include <stdio.h>
#include "lauxlib.h"
#include "lua.h"
#include "tinyk.h"

int syntax_error(const char *src, size_t n, char *msg, size_t cap) {
    lua_State *L = luaL_newstate();
    if (!L) return 0;
    int bad = luaL_loadbufferx(L, src, n, "=prog", "t") != LUA_OK;
    if (bad) snprintf(msg, cap, "%s", lua_tostring(L, -1));
    lua_close(L);
    return bad;
}
