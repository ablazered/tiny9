/* Plain interpreter for the solver, built from the engine's Lua (32-bit numbers, PICO-8 syntax off). */
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include <stdio.h>

extern int tc_lua_p8;
int main(int c, char **v) {
    tc_lua_p8 = 1;
    lua_State *L = luaL_newstate();
    luaL_openlibs(L);
    lua_newtable(L);
    for (int i = 2; i < c; i++) { lua_pushstring(L, v[i]); lua_rawseti(L, -2, i - 1); }
    lua_setglobal(L, "arg");
    if (luaL_dofile(L, v[1])) { fprintf(stderr, "%s\n", lua_tostring(L, -1)); return 1; }
    return 0;
}
unsigned int ccalls; unsigned int *const tc_lua_ccalls_p = &ccalls;
long tc_lua_fuel = 1L << 62;
void tc_lua_charge_lib(int w) { (void)w; }
void tc_lua_charge_tostr(int a, int b) { (void)a; (void)b; }
void tc_lua_charge_format(int c) { (void)c; }
