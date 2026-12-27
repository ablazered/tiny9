/* Host stubs for the modem receiver in a build without gfx.c: the memory block and the board. */
#include "arena.h"

static _Alignas(16) uint8_t block[sizeof(mrx_ws) + 16];
tc_arena *tc_mem_p = (tc_arena *)(void *)block;
const tc_board *tc_board_cur = TC_BOARD_FIRST;
const tc_blocks *tc_arena_blocks(void) {
    static const tc_blocks b = { .pool = block, .file = block + sizeof(mrx_ws) / 2, .scratch = block, .data = block, .save = block };
    return &b;
}
