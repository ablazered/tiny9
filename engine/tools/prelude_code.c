/* Compiles a part of the API prelude to Lua bytecode without debug information: text on stdin, bytecode on stdout. */
#include <stdio.h>
#include "lua.h"
#include "lauxlib.h"

extern int tc_lua_p8;
/* Stubs for the chip model counters of core/gfx.c. The Lua core updates these counters. */
static unsigned ccalls;
unsigned int *const tc_lua_ccalls_p = &ccalls;
void tc_lua_charge_tostr(int is_float, int len) { (void)is_float; (void)len; }
void tc_lua_charge_format(int conv) { (void)conv; }
void tc_lua_charge_lib(int what) { (void)what; }

static int writer(lua_State *L, const void *p, size_t n, void *ud) { (void)L; (void)ud; return fwrite(p, 1, n, stdout) != n; }

int main(void) {
    static char text[1 << 16];
    const size_t n = fread(text, 1, sizeof text, stdin);
    if (n == sizeof text) { fprintf(stderr, "prelude_code: the text is over 64 KB\n"); return 1; }
    lua_State *L = luaL_newstate();
    if (!L) return 1;
    tc_lua_p8 = 1;
    if (luaL_loadbufferx(L, text, n, "=p8", "t") != LUA_OK) { fprintf(stderr, "prelude_code: %s\n", lua_tostring(L, -1)); return 1; }
    if (lua_dump(L, writer, NULL, 1) || fflush(stdout)) { fprintf(stderr, "prelude_code: cannot write\n"); return 1; }
    lua_close(L);
    return 0;
}
