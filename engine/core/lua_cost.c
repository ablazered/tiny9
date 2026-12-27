#include "lua_cost.h"
#include "run.h"
#include "lua.h"
#include "lopcodes.h"
#include "tcount.h"

#ifdef TC_LUA_OPCOUNT

#define SHARE_ONE 1024u

/* In thousandths of a price unit (530 ns on ESP32-S3). Hot: a small live heap. Cold: 448 KB or more, where table accesses miss the data cache. */
static const uint16_t weight_hot[TC_LC_CLASSES] = {
    [TC_LC_MOVE] = 208,
    [TC_LC_ARITH] = 340,
    [TC_LC_DIV] = 615,
    [TC_LC_JUMP] = 322,
    [TC_LC_FOR] = 483,
    [TC_LC_GETFIELD] = 585,
    [TC_LC_GETGLOBAL] = 642,
    [TC_LC_SETFIELD] = 642,
    [TC_LC_GETINDEX] = 453,
    [TC_LC_SETINDEX] = 509,
    [TC_LC_CALL] = 566,
    [TC_LC_RETURN] = 1660,
    [TC_LC_ALLOC] = 10943,
    [TC_LC_CONCAT] = 3902,
    [TC_LC_MATCH] = 1000,
};
static const uint16_t weight_cold[TC_LC_CLASSES] = {
    [TC_LC_MOVE] = 208,
    [TC_LC_ARITH] = 340,
    [TC_LC_DIV] = 615,
    [TC_LC_JUMP] = 322,
    [TC_LC_FOR] = 483,
    [TC_LC_GETFIELD] = 2598,
    [TC_LC_GETGLOBAL] = 2850,
    [TC_LC_SETFIELD] = 4189,
    [TC_LC_GETINDEX] = 453,
    [TC_LC_SETINDEX] = 3327,
    [TC_LC_CALL] = 8429,
    [TC_LC_RETURN] = 1660,
    [TC_LC_ALLOC] = 10943,
    [TC_LC_CONCAT] = 3902,
    [TC_LC_MATCH] = 1000,
};

/* Cold share at 32 KB heap steps from 64 KB to 448 KB: ((heap - 64 KB) / 384 KB)^0.45. A table makes all hosts round the same way. */
static const uint16_t share_knot[13] = { 0, 335, 457, 549, 625, 691, 750, 803, 853, 900, 943, 985, 1024 };
#define KNOT_BASE (64u << 10)
#define KNOT_STEP (32u << 10)
#define KNOTS 13u

static uint32_t cold_share(uint32_t heap) {
    if (heap <= KNOT_BASE) return 0;
    const uint32_t k = (heap - KNOT_BASE) / KNOT_STEP;
    if (k >= KNOTS - 1) return SHARE_ONE;
    const uint32_t f = (heap - KNOT_BASE) % KNOT_STEP;
    return share_knot[k] + ((uint32_t)share_knot[k + 1] - share_knot[k]) * f / KNOT_STEP;
}

uint32_t tc_lua_weight_at(int cls, uint32_t heap) {
    return weight_hot[cls] + ((uint32_t)weight_cold[cls] - weight_hot[cls]) * cold_share(heap) / SHARE_ONE;
}

static const uint8_t op_class[NUM_OPCODES] = {
    [OP_MOVE] = TC_LC_MOVE, [OP_LOADI] = TC_LC_MOVE, [OP_LOADF] = TC_LC_MOVE, [OP_LOADK] = TC_LC_MOVE, [OP_LOADKX] = TC_LC_MOVE,
    [OP_LOADFALSE] = TC_LC_MOVE, [OP_LFALSESKIP] = TC_LC_MOVE, [OP_LOADTRUE] = TC_LC_MOVE, [OP_LOADNIL] = TC_LC_MOVE,
    [OP_GETUPVAL] = TC_LC_MOVE, [OP_SETUPVAL] = TC_LC_MOVE, [OP_VARARG] = TC_LC_MOVE, [OP_VARARGPREP] = TC_LC_MOVE, [OP_EXTRAARG] = TC_LC_MOVE,
    [OP_GETTABUP] = TC_LC_GETGLOBAL, [OP_GETFIELD] = TC_LC_GETFIELD, [OP_SELF] = TC_LC_GETFIELD,
    [OP_SETTABUP] = TC_LC_SETFIELD, [OP_SETFIELD] = TC_LC_SETFIELD,
    [OP_GETTABLE] = TC_LC_GETINDEX, [OP_GETI] = TC_LC_GETINDEX,
    [OP_SETTABLE] = TC_LC_SETINDEX, [OP_SETI] = TC_LC_SETINDEX, [OP_SETLIST] = TC_LC_SETINDEX,
    [OP_NEWTABLE] = TC_LC_ALLOC, [OP_CLOSURE] = TC_LC_ALLOC, [OP_CONCAT] = TC_LC_CONCAT,
    [OP_ADDI] = TC_LC_ARITH, [OP_ADDK] = TC_LC_ARITH, [OP_SUBK] = TC_LC_ARITH, [OP_MULK] = TC_LC_ARITH, [OP_MODK] = TC_LC_DIV,
    [OP_POWK] = TC_LC_DIV, [OP_DIVK] = TC_LC_DIV, [OP_IDIVK] = TC_LC_DIV, [OP_BANDK] = TC_LC_ARITH, [OP_BORK] = TC_LC_ARITH,
    [OP_BXORK] = TC_LC_ARITH, [OP_SHRI] = TC_LC_ARITH, [OP_SHLI] = TC_LC_ARITH, [OP_ADD] = TC_LC_ARITH, [OP_SUB] = TC_LC_ARITH,
    [OP_MUL] = TC_LC_ARITH, [OP_MOD] = TC_LC_DIV, [OP_POW] = TC_LC_DIV, [OP_DIV] = TC_LC_DIV, [OP_IDIV] = TC_LC_DIV,
    [OP_BAND] = TC_LC_ARITH, [OP_BOR] = TC_LC_ARITH, [OP_BXOR] = TC_LC_ARITH, [OP_SHL] = TC_LC_ARITH, [OP_SHR] = TC_LC_ARITH,
    [OP_UNM] = TC_LC_ARITH, [OP_BNOT] = TC_LC_ARITH, [OP_NOT] = TC_LC_ARITH, [OP_LEN] = TC_LC_ARITH,
    [OP_MMBIN] = TC_LC_CALL, [OP_MMBINI] = TC_LC_CALL, [OP_MMBINK] = TC_LC_CALL,
    [OP_CLOSE] = TC_LC_JUMP, [OP_TBC] = TC_LC_JUMP, [OP_JMP] = TC_LC_JUMP, [OP_EQ] = TC_LC_JUMP, [OP_LT] = TC_LC_JUMP, [OP_LE] = TC_LC_JUMP,
    [OP_EQK] = TC_LC_JUMP, [OP_EQI] = TC_LC_JUMP, [OP_LTI] = TC_LC_JUMP, [OP_LEI] = TC_LC_JUMP, [OP_GTI] = TC_LC_JUMP, [OP_GEI] = TC_LC_JUMP,
    [OP_TEST] = TC_LC_JUMP, [OP_TESTSET] = TC_LC_JUMP,
    [OP_CALL] = TC_LC_CALL, [OP_TAILCALL] = TC_LC_CALL, [OP_TFORCALL] = TC_LC_CALL,
    [OP_RETURN] = TC_LC_RETURN, [OP_RETURN0] = TC_LC_RETURN, [OP_RETURN1] = TC_LC_RETURN,
    [OP_FORLOOP] = TC_LC_FOR, [OP_FORPREP] = TC_LC_FOR, [OP_TFORPREP] = TC_LC_FOR, [OP_TFORLOOP] = TC_LC_FOR,
};

int tc_lua_class_of(int opcode) {
    return opcode == NUM_OPCODES ? TC_LC_MATCH : op_class[opcode];
}

static uint32_t carry;
static uint64_t instructions;   /* Lua VM instructions run by the callbacks of the program. Pattern-matching steps are not counted. */

void tc_lua_cost_reset(void) {
    for (int i = 0; i < TC_LUA_OP_SLOTS; i++) tc_lua_opcnt[i] = 0;
}

uint64_t tc_lua_cost_instructions(void) { return instructions; }

uint32_t tc_lua_cost_take(void) {
    const uint32_t heap = tc_lua_heap_device();
    uint32_t weight[TC_LC_CLASSES];
    for (int c = 0; c < TC_LC_CLASSES; c++) weight[c] = tc_lua_weight_at(c, heap);
    uint64_t milli = carry;
    for (int i = 0; i < TC_LUA_OP_SLOTS; i++) {
        milli += (uint64_t)tc_lua_opcnt[i] * weight[tc_lua_class_of(i)];
        if (i != TC_LUA_MATCH_SLOT) instructions += tc_lua_opcnt[i];
        tc_lua_opcnt[i] = 0;
    }
    carry = (uint32_t)(milli % 1000);
    return (uint32_t)(milli / 1000);
}
#endif
