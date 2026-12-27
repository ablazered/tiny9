/* Timers count update frames as tweens do, so they stop during hit-stop and while the system menu is open. fx_clear() and a new program remove them. */
#include "fx.h"
#include "gfx_cost.h"
#include "tc_state.h"
#include "arena.h"

enum { SLOTS = TC_TIMERS, GEN_STEP = 512 };       /* A handle is slot + 1 + GEN_STEP * generation, so the handle of a canceled timer never matches a later timer in the same slot. */

typedef struct { int left, period, gen; uint16_t due; uint8_t live, repeat; } timer_slot;
_Static_assert(sizeof(timer_slot) == TC_TIMER_BYTES, "blocks.inc sizes the timers' lease by TC_TIMER_BYTES");
#ifdef TC_ARENA_HOST
/* Without PSRAM, internal RAM is too small for a static table. The table is leased from the program's heap on the first timer_start. */
#define slot ((timer_slot *)tc_arena_leased(TC_LEASE_TIMERS))
static int have(int take) { return slot || (take && tc_arena_lease(TC_LEASE_TIMERS)); }
#else
static timer_slot slot[SLOTS];
static int have(int take) { (void)take; return 1; }
#endif

static int index_of(int h) {
    int i = (int)((unsigned)h - 1 & (GEN_STEP - 1));
    return h > 0 && i < SLOTS && have(0) && slot[i].live && slot[i].gen == h / GEN_STEP ? i : -1;
}

void tc_timer_clear(void) { if (have(0)) for (int i = 0; i < SLOTS; i++) slot[i].live = slot[i].due = 0; }
void tc_timer_reset(void) { if (have(0)) for (int i = 0; i < SLOTS; i++) slot[i].live = slot[i].due = slot[i].gen = 0; }

int tc_timer_start(int frames, int repeat) {
    if (!have(1)) return 0;
    for (int i = 0; i < SLOTS; i++) {
        if (slot[i].live) continue;
        slot[i].live = 1;
        slot[i].left = slot[i].period = frames < 1 ? 1 : frames;
        slot[i].repeat = repeat != 0;
        slot[i].due = 0;
        slot[i].gen++;
        return i + 1 + GEN_STEP * slot[i].gen;
    }
    return 0;
}

void tc_timer_cancel(int h) { int i = index_of(h); if (i >= 0) slot[i].live = slot[i].due = 0; }

void tc_timer_tick(void) {
    int live = 0;
    if (!have(0)) return;
    for (int i = 0; i < SLOTS; i++) {
        if (!slot[i].live) continue;
        live++;
        if (--slot[i].left > 0) continue;
        if (slot[i].due < UINT16_MAX) slot[i].due++;
        if (slot[i].repeat) slot[i].left = slot[i].period; else slot[i].left = 1 << 30;   /* A one-shot timer waits until its run-out is collected. */
    }
    tc_chip_acc.pixels += (uint32_t)(live + TC_COST_TIMERS_PER_UNIT - 1) / TC_COST_TIMERS_PER_UNIT;
}

int tc_timer_next(void) {
    if (!have(0)) return 0;
    for (int i = 0; i < SLOTS; i++) {
        if (!slot[i].live || !slot[i].due) continue;
        slot[i].due--;
        int h = i + 1 + GEN_STEP * slot[i].gen;
        if (!slot[i].repeat) slot[i].live = slot[i].due = 0;
        return h;
    }
    return 0;
}
