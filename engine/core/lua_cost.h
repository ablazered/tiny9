/* Price of Lua VM instructions by opcode class (host builds with TC_LUA_OPCOUNT). Weight 1000 is one instruction at the chip's lua coefficient (boards/chips/esp32s3.json). */
#ifndef TC_LUA_COST_H
#define TC_LUA_COST_H
#include <stdint.h>

enum {
    TC_LC_MOVE,
    TC_LC_ARITH,
    TC_LC_DIV,
    TC_LC_JUMP,
    TC_LC_FOR,
    TC_LC_GETFIELD,
    TC_LC_GETGLOBAL, /* read of a field of an upvalue table (the globals, tables kept in upvalues) */
    TC_LC_SETFIELD,
    TC_LC_GETINDEX,
    TC_LC_SETINDEX,
    TC_LC_CALL,      /* calls, tail calls, generic-for iterator calls, metamethod fallbacks */
    TC_LC_RETURN,
    TC_LC_ALLOC,
    TC_LC_CONCAT,
    TC_LC_MATCH,     /* one step of a string pattern match (not an opcode) */
    TC_LC_CLASSES
};

/* Memory access classes cost more as the live Lua heap grows (data cache misses). The price is hot + cold share of heap * (cold - hot). */
uint32_t tc_lua_weight_at(int cls, uint32_t heap);    /* Returns thousandths of a price unit per instruction of class cls. heap is the program's live Lua heap in bytes on the device. */
int tc_lua_class_of(int opcode);                      /* The slot after the last opcode is the string match step. */

void tc_lua_cost_reset(void);       /* Clears the counts. Call when a program callback starts. */
uint64_t tc_lua_cost_instructions(void);   /* VM instructions executed by the program's callbacks since process start (not the price). */
uint32_t tc_lua_cost_take(void);    /* Returns and clears the price units since the last reset or take, priced at the live heap (tc_lua_heap_device) at callback end. */
#endif
