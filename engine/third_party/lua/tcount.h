/* tcount.h - per-opcode instruction counter of the host builds (-DTC_LUA_OPCOUNT, tools/sources.sh), read by core/lua_cost.c for the chip cost model.
 * Without TC_LUA_OPCOUNT (the firmware) the macros are empty: the interpreter's loop has no extra work. */
#ifndef TC_TCOUNT_H
#define TC_TCOUNT_H
#ifdef TC_LUA_OPCOUNT
#define TC_LUA_OP_SLOTS 84                  /* the 83 opcodes of lopcodes.h (lvm.c checks it) and the slot of one pattern-matching step */
#define TC_LUA_MATCH_SLOT 83
extern unsigned int tc_lua_opcnt[TC_LUA_OP_SLOTS];
#define TC_OP_COUNT(op) (tc_lua_opcnt[op]++)
#define TC_MATCH_COUNT() (tc_lua_opcnt[TC_LUA_MATCH_SLOT]++)
#else
#define TC_OP_COUNT(op) ((void)0)
#define TC_MATCH_COUNT() ((void)0)
#endif
#endif
