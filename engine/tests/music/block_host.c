/* Board and music memory for programs that link core/audio.c without gfx.c. */
#include <stdlib.h>
#include "arena.h"

const tc_board *tc_board_cur = TC_BOARD_FIRST;
uint32_t tc_lua_mem_cap = 1u << 30;
void *tc_arena_music(void *p, size_t old, size_t n) { (void)old; if (!n) { free(p); return NULL; } return realloc(p, n); }
