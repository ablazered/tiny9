#include "arena.h"
#include "hib.h"

static void (*lessee_lost)(void);
static uint8_t program_holds;

static void take_back(void) {
    void (*lost)(void) = lessee_lost;
    lessee_lost = 0;
    if (lost) lost();
}

uint8_t *tc_arena_pool(int program) {
    take_back();
    program_holds = (uint8_t)(program != 0);
    return tc_arena_blocks()->pool;
}

uint8_t *tc_arena_file(void) {
    take_back();
    return tc_arena_blocks()->file;
}

static TC_STATE uint32_t scratch_epoch = 1;   /* A data() blob holds the epoch of its creation (lua_blob.c), so a snapshot must restore this counter. */
uint8_t *tc_arena_scratch(void) { scratch_epoch++; return tc_arena_blocks()->scratch; }
uint32_t tc_arena_scratch_epoch(void) { return scratch_epoch; }
/* A snapshot must save the pool, not refill it. Compiled Lua function arrays in the pool point to strings in the restored Lua heap. */
int tc_arena_state_regions(tc_hib_region *r) {
    const tc_blocks *k = tc_arena_blocks();
    const tc_board *b = tc_board_now();
    r[0] = (tc_hib_region){ k->save, (uint32_t)b->save, TC_HIB_WHOLE };
    r[1] = (tc_hib_region){ k->scratch, (uint32_t)b->body_max, TC_HIB_WHOLE };
    r[2] = (tc_hib_region){ k->pool, (uint32_t)b->pool, TC_HIB_WHOLE };
    return 3;
}
uint8_t *tc_arena_data(void) { return tc_arena_blocks()->data; }

int tc_arena_lend(void (*lost)(void)) {
    if (program_holds) return -1;
    lessee_lost = lost;
    return 0;
}

void tc_arena_return(void) { lessee_lost = 0; }
