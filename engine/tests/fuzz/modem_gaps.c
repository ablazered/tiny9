/* Receiver memory for the fuzz targets. In the AddressSanitizer build, this file poisons the gap after each workspace member. */
#include <stddef.h>
#include "arena.h"

static _Alignas(16) uint8_t block[sizeof(mrx_ws) + 16];
tc_arena *tc_mem_p = (tc_arena *)(void *)block;
const tc_board *tc_board_cur = TC_BOARD_FIRST;
const tc_blocks *tc_arena_blocks(void) {
    static const tc_blocks b = { .pool = block, .file = block + sizeof(mrx_ws) / 2, .scratch = block, .data = block, .save = block };
    return &b;
}

#ifdef __SANITIZE_ADDRESS__
void __asan_poison_memory_region(void const volatile *p, size_t n);
#define GAP(m) __asan_poison_memory_region(tc_mem.rx.m, sizeof tc_mem.rx.m)
__attribute__((constructor)) static void poison(void) {
    GAP(gap1); GAP(gap2); GAP(gap3); GAP(gap4); GAP(gap5); GAP(gap6); GAP(gap7); GAP(gap8);
    _Static_assert(offsetof(mrx_ws, gap8) + sizeof tc_mem.rx.gap8 == sizeof(mrx_ws), "one gap for each member of mrx_ws");
}
#endif
