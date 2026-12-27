#include <stdlib.h>
#include "test.h"
#include "arena.h"
#include "fx.h"
#include "cols.h"
#include "scene3.h"

int test_failures;
enum { BIG_NEED = 3801088, SMALL_NEED = 32768, CLASSIC_NEED = 29696 };
void tc_host_save_load(uint8_t *buf, int len) { memset(buf, 0, (size_t)len); }
static int stored; static char stored_text[4];
void tc_host_save_store(const uint8_t *buf, int len) { stored++; if (len >= 3) memcpy(stored_text, buf, 3); }

static void *held[16]; static size_t held_len[16]; static int held_n, lease_calls, lease_refuse, lease_shared;
void *tc_host_lease(tc_lease_kind k, size_t bytes) {
    (void)k;
    lease_calls++;
    if (lease_refuse || held_n == 16) return NULL;
    held[held_n] = aligned_alloc(16, (bytes + 15) & ~(size_t)15);
    memset(held[held_n], 0, bytes);
    held_len[held_n] = bytes;
    return held[held_n++];
}
int tc_host_lease_apart(const void *p) { (void)p; return !lease_shared; }
void tc_host_unlease(void *p, size_t bytes) {
    CHECK(held_n > 0 && p == held[held_n - 1] && bytes == held_len[held_n - 1]);
    free(held[--held_n]);
}

static size_t asked, last_need;
static int calls, refuse;
static uint8_t *given;
void *tc_host_arena(size_t need) {
    calls++;
    last_need = need;
    if (refuse) return NULL;
    free(given);
    given = (uint8_t *)aligned_alloc(16, (need + 15) & ~(size_t)15);
    memset(given, 0xA5, need);                       /* Filled with 0xA5, not zeros, because the core must clear the memory that it relies on. */
    asked = need;
    return given;
}

static void check_layout(const tc_board *b) {
    const tc_blocks *k = tc_arena_blocks();
    const size_t a = 16;
    CHECK(k->pool == given);
    CHECK_EQ(k->file - k->pool, (long)((b->pool + a - 1) & ~(a - 1)));
    CHECK_EQ(k->scratch - k->file, (long)((b->file_max + a - 1) & ~(a - 1)));
    CHECK_EQ(k->data - k->scratch, (long)((b->body_max + a - 1) & ~(a - 1)));
    CHECK_EQ(k->save - k->data, (long)((b->body_max + a - 1) & ~(a - 1)));
    CHECK_EQ((k->save + (((size_t)b->save + a - 1) & ~(a - 1))) - given, (long)asked);
    CHECK(tc_planet_rows(b) == (b->heap >= (1u << 20) ? 4096u : 512u));
    CHECK_EQ(asked, tc_arena_need(b));
    for (uint32_t i = 0; i < b->save; i++) CHECK_EQ(k->save[i], 0);
}

static void check_state_regions(const tc_board *b) {
    const tc_blocks *k = tc_arena_blocks();
    tc_hib_region r[TC_HIB_REGIONS_MAX];
    CHECK_EQ(tc_arena_state_regions(r), 3);
    CHECK(r[0].base == k->save && r[0].len == b->save && r[0].mode == TC_HIB_WHOLE);
    CHECK(r[1].base == k->scratch && r[1].len == b->body_max && r[1].mode == TC_HIB_WHOLE);
    CHECK(r[2].base == k->pool && r[2].len == b->pool && r[2].mode == TC_HIB_WHOLE);
}

static void check_leases(const tc_board *b) {
    const size_t a = 16;
    const size_t want[TC_LEASES] = { (tc_depth_bytes(b->w) + a - 1) & ~(a - 1), (tc_edge_bytes(b->w) + a - 1) & ~(a - 1), ((size_t)tc_planet_rows(b) * 12 + a - 1) & ~(a - 1), ((size_t)tc_fx_particle_cap_of(b) * TC_FX_PARTICLE_BYTES + a - 1) & ~(a - 1), (size_t)TC_TIMERS * TC_TIMER_BYTES,
        (size_t)tc_planet_parts(b, b->col_cores < TC_PAR_MAX ? b->col_cores : TC_PAR_MAX) * TC_PLANET_LIT_BYTES, (size_t)(b->col_cores < TC_PAR_MAX ? b->col_cores : TC_PAR_MAX) * TC_TERRAIN_LIT_BYTES, TC_NOISE_BYTES, TC_PANELS_BYTES, TC_PANELS_BYTES, TC_POPUPS_BYTES, TC_TEXTBUF_BYTES, (tc_scene3_bytes(b) + a - 1) & ~(a - 1), ((size_t)b->w * b->h * 2 + a - 1) & ~(a - 1) };
    CHECK_EQ(tc_arena_leased_bytes(), 0);
    CHECK(tc_arena_leased(TC_LEASE_DEPTH) == NULL);
    lease_shared = 1;
    const uint32_t cap = tc_lua_mem_cap;
    tc_lua_mem_cap = 1u << 30;
    size_t total = 0;
    const int calls0 = lease_calls;
    for (int k = 0; k < TC_LEASES; k++) {
        CHECK_EQ(tc_lease_size((tc_lease_kind)k, b), want[k]);
        uint8_t *p = tc_arena_lease((tc_lease_kind)k);
        CHECK(p != NULL && p == tc_arena_leased((tc_lease_kind)k) && tc_arena_lease((tc_lease_kind)k) == p);
        for (size_t i = 0; p && i < want[k]; i += 997) CHECK_EQ(p[i], 0);
        total += want[k];
        CHECK_EQ(tc_arena_leased_bytes(), total);
    }
    CHECK_EQ(lease_calls - calls0, TC_LEASES);
    tc_arena_release();
    CHECK_EQ(held_n, 0);
    CHECK_EQ(tc_arena_leased_bytes(), 0);
    CHECK(tc_arena_leased(TC_LEASE_DEPTH) == NULL);
    tc_lua_mem_cap = cap;
    lease_shared = 0;
}

static void check_timer_lease(void) {
    const int calls0 = lease_calls;
    tc_timer_reset(); tc_timer_clear(); tc_timer_tick(); tc_timer_cancel(1);
    CHECK_EQ(tc_timer_next(), 0);
    CHECK(tc_arena_leased(TC_LEASE_TIMERS) == NULL && lease_calls == calls0);
    lease_shared = 1;
    const uint32_t cap = tc_lua_mem_cap;
    tc_lua_mem_cap = TC_TIMERS * TC_TIMER_BYTES - 16;
    CHECK_EQ(tc_timer_start(3, 0), 0);
    CHECK(tc_arena_leased(TC_LEASE_TIMERS) == NULL && held_n == 0);
    tc_lua_mem_cap = cap;
    lease_refuse = 1;
    CHECK_EQ(tc_timer_start(3, 0), 0);
    lease_refuse = 0;
    const int h = tc_timer_start(2, 0);
    CHECK_EQ(h, 1 + 512);                                                                 /* Handle of slot 0, generation 1. */
    CHECK_EQ(tc_arena_leased_bytes(), TC_TIMERS * TC_TIMER_BYTES);
    for (int i = 1; i < TC_TIMERS; i++) CHECK(tc_timer_start(1000, 1) > 0);
    CHECK_EQ(tc_timer_start(1, 0), 0);
    CHECK_EQ(held_n, 1);
    tc_timer_tick(); tc_timer_tick();
    CHECK_EQ(tc_timer_next(), h);
    CHECK_EQ(tc_timer_next(), 0);
    tc_arena_release();
    CHECK(tc_arena_leased(TC_LEASE_TIMERS) == NULL && tc_arena_leased_bytes() == 0);
    CHECK_EQ(tc_timer_next(), 0);
    CHECK_EQ(tc_timer_start(2, 0), 1 + 512);
    tc_arena_release();
    lease_shared = 0;
}

int main(void) {
    const tc_board *small = tc_catalog_find("esp32c3-st7567-128x64"), *big = tc_catalog_find("esp32s3-ls027b7dh01-400x240");
    CHECK_EQ(tc_arena_need(big), BIG_NEED);       /* boards/tools/test_board_memory.py uses the same numbers. */
    CHECK_EQ(tc_arena_need(small), SMALL_NEED);
    CHECK_EQ(tc_arena_need(tc_catalog_find("esp32-ssd1306-128x64")), CLASSIC_NEED);
    CHECK_EQ(tc_screen_need(big), 63808);
    CHECK_EQ(tc_screen_need(small), 6336);
    CHECK_EQ(tc_board_set(small), 0);
    CHECK_EQ(calls, 1);
    check_layout(small);
    check_state_regions(small);
    check_leases(small);
    CHECK_EQ(tc_save_put(0, "abc", 3), 0);
    char got[4] = {0};
    CHECK_EQ(tc_save_get(0, got, 3), 0);
    CHECK(!strcmp(got, "abc"));
    CHECK(tc_arena_blocks()->save[0] == 'a');
    CHECK_EQ(tc_save_put(small->save - 2, "xyz", 3), -1);

    CHECK_EQ(stored, 0);
    CHECK_EQ(tc_board_set(big), 0);
    CHECK_EQ(stored, 1);
    CHECK(!memcmp(stored_text, "abc", 3));
    CHECK(tc_arena_blocks()->save[0] == 0);
    CHECK_EQ(calls, 2);
    CHECK(asked > tc_arena_need(small));
    check_layout(big);
    check_leases(big);
    check_timer_lease();

    const uint32_t cap = tc_lua_mem_cap;
    tc_lua_mem_cap = 4096;
    CHECK(tc_arena_lease(TC_LEASE_PLANET) != NULL && tc_arena_lease(TC_LEASE_DEPTH) != NULL);
    CHECK_EQ(tc_arena_leased_bytes(), 0);
    tc_lua_mem_cap = cap;
    tc_arena_release();
    lease_shared = 1;
    tc_lua_mem_cap = (uint32_t)tc_lease_size(TC_LEASE_PLANET, big) - 16;
    CHECK(tc_arena_lease(TC_LEASE_PLANET) == NULL);
    tc_lua_mem_cap = (uint32_t)(tc_lease_size(TC_LEASE_PLANET, big) + tc_lease_size(TC_LEASE_DEPTH, big));
    CHECK(tc_arena_lease(TC_LEASE_PLANET) != NULL && tc_arena_lease(TC_LEASE_DEPTH) != NULL);
    CHECK(tc_arena_lease(TC_LEASE_EDGE) == NULL);
    CHECK_EQ(held_n, 2);
    tc_lua_mem_cap = cap;
    tc_arena_release();
    lease_refuse = 1;
    CHECK(tc_arena_lease(TC_LEASE_PLANET) == NULL);
    lease_refuse = 0;
    CHECK(tc_arena_lease(TC_LEASE_PLANET) != NULL);
    lease_shared = 0;
    CHECK_EQ(tc_board_set(small), 0);
    CHECK_EQ(held_n, 0);
    CHECK_EQ(tc_board_set(big), 0);

    const size_t before = asked;
    refuse = 1;
    CHECK_EQ(tc_board_set(small), -1);
    CHECK(tc_board_now() == big);
    CHECK_EQ(tc_phys_w(), big->w);
    CHECK_EQ(asked, before);
    CHECK(tc_arena_blocks()->pool == given);
    refuse = 0;
    CHECK_EQ(tc_board_set(small), 0);
    check_layout(small);
    printf(test_failures ? "test_arena: %d FAILED\n" : "test_arena: all passed\n", test_failures);
    return test_failures != 0;
}
