#include "arena.h"
#include "fx.h"
#include "cols.h"
#include "scene3.h"

#define ALIGN16(n) (((size_t)(n) + 15u) & ~(size_t)15u)
static size_t planet_bytes(const tc_board *b) { return (size_t)tc_planet_rows(b) * TC_PLANET_ROW_BYTES; }
#define BLOCK_MAX (ALIGN16(TC_BOARD_MAX_POOL) + ALIGN16(TC_BOARD_MAX_FILE) + 2 * ALIGN16(TC_BOARD_MAX_BODY) + ALIGN16(TC_BOARD_MAX_SAVE))
#define LEASE_MAX (TC_BOARD_MAX_LEASE_SCREEN + ALIGN16(4096 * TC_PLANET_ROW_BYTES) + ALIGN16(TC_FX_MAX_PARTICLES * TC_FX_PARTICLE_BYTES) + ALIGN16(TC_TIMERS * TC_TIMER_BYTES) + ALIGN16(TC_PAR_MAX * TC_PLANET_LIT_BYTES) + ALIGN16(TC_PAR_MAX * TC_TERRAIN_LIT_BYTES) + ALIGN16(TC_NOISE_BYTES) + 2 * ALIGN16(TC_PANELS_BYTES) + ALIGN16(TC_POPUPS_BYTES) + ALIGN16(TC_TEXTBUF_BYTES) + ALIGN16(TC_SCENE3_BYTES_MAX) + ALIGN16(TC_GROUND_BYTES_MAX))

/* boards/tools/board_emit.py computes the same sum as tc_screen_need for the static default. */
static size_t picture_bytes(const tc_board *b) { return ALIGN16((size_t)((b->w + 7) / 8) * b->h); }
size_t tc_screen_need(const tc_board *b) {
    return 5 * picture_bytes(b) + ALIGN16((size_t)((b->w + 7) / 8) * TC_HINTS_ZONE_H) + 2 * ALIGN16((size_t)b->w * sizeof(int16_t)) + ALIGN16((size_t)b->w * sizeof(float));
}

#ifndef TC_ARENA_HOST
static _Alignas(16) uint8_t static_block[BLOCK_MAX] TC_BIG_BSS;
__attribute__((weak)) void *tc_host_arena(size_t need) { return need <= sizeof static_block ? static_block : 0; }
#else
__attribute__((weak)) void *tc_host_arena(size_t need) { (void)need; return 0; }
#endif
#ifndef TC_SCREEN_HOST
static _Alignas(16) uint8_t static_screen[TC_BOARD_MAX_SCREEN];
__attribute__((weak)) void *tc_host_screen(size_t need) { return need <= sizeof static_screen ? static_screen : 0; }
#endif
#ifndef TC_LEASE_HOST
static _Alignas(16) uint8_t lease_region[LEASE_MAX] TC_BIG_BSS;
static size_t lease_top;
__attribute__((weak)) void *tc_host_lease(tc_lease_kind k, size_t bytes) {
    (void)k;
    if (bytes > sizeof lease_region - lease_top) return 0;
    uint8_t *p = lease_region + lease_top;
    lease_top += bytes;
    memset(p, 0, bytes);
    return p;
}
__attribute__((weak)) void tc_host_unlease(void *p, size_t bytes) { (void)p; lease_top -= bytes; }
/* Space freed in the middle of the music region is reused only after all blocks are freed, so the region is twice the heap limit. */
static _Alignas(16) uint8_t music_region[2 * TC_BOARD_MAX_HEAP] TC_BIG_BSS;
static size_t music_top, music_live;
__attribute__((weak)) void *tc_host_music(void *p, size_t old, size_t n) {
    uint8_t *q = p;
    const int last = q && q + ALIGN16(old) == music_region + music_top;
    if (!n) {
        if (!q) return 0;
        if (last) music_top -= ALIGN16(old);
        if (!--music_live) music_top = 0;
        return 0;
    }
    if (q && !last && n <= old) return q;
    if (last) music_top -= ALIGN16(old);
    if (ALIGN16(n) > sizeof music_region - music_top) { if (last) music_top += ALIGN16(old); return 0; }
    uint8_t *r = music_region + music_top;
    if (q && r != q) memcpy(r, q, old < n ? old : n);
    music_top += ALIGN16(n);
    music_live += !q;
    return r;
}
#endif
__attribute__((weak)) int tc_host_lease_apart(const void *p) { (void)p; return 1; }   /* Returns 1 when leases are separate from the program's memory. Firmware with leases in the program's heap returns 0. */

tc_arena *tc_mem_p;
static tc_blocks blocks;

size_t tc_arena_need(const tc_board *b) {
    return ALIGN16(b->pool) + ALIGN16(b->file_max) + 2 * ALIGN16(b->body_max) + ALIGN16(b->save);
}

const char *tc_board_why_not(const tc_board *b) {
    if (b->w < 1 || b->h < 1) return "the display has no pixels";
    if (b->pool > TC_BOARD_MAX_POOL || b->file_max > TC_BOARD_MAX_FILE || b->body_max > TC_BOARD_MAX_BODY) return "pool, cart file or data window exceed this build's limits";
    if (b->save > TC_BOARD_MAX_SAVE || b->save > TC_SAVE_SIZE) return "the save image exceeds this build's limit";
    if (!b->heap || !b->pool || !b->file_max || !b->body_max || !b->save) return "heap, pool, cart file, data window and save image must each be at least 1 byte";
    if (b->bus_hz && (b->bus_hz < 1000 || b->bus_hz > 80000000u)) return "the panel bus clock is outside 1 kHz .. 80 MHz";
    if (b->bus_bits < 1 || b->bus_bits > 16) return "the panel bus carries 1 .. 16 bits per byte";
    if (b->max_refresh_hz > 1000 || (uint32_t)b->panel_row_bytes * b->h > b->panel_frame_bytes) return "the panel transfer numbers are inconsistent (a frame is shorter than its rows, or the refresh cap is above 1000 Hz)";
    if (b->heap > TC_BOARD_MAX_HEAP) return "the Lua heap exceeds this build's limit";
    if (b->modem && sizeof(mrx_ws) > ALIGN16(b->pool) + ALIGN16(b->file_max)) return "the audio receiver does not fit pool + file of this profile";
    return 0;
}

static int blocks_set(const tc_board *b) {
    uint8_t *p = (uint8_t *)tc_host_arena(tc_arena_need(b)), *s;
    if (!p || ((uintptr_t)p & 15)) return -1;
    s = (uint8_t *)tc_host_screen(tc_screen_need(b));
    if (!s || ((uintptr_t)s & 15)) return -1;
    blocks.pool = p;
    blocks.file = blocks.pool + ALIGN16(b->pool);
    blocks.scratch = blocks.file + ALIGN16(b->file_max);
    blocks.data = blocks.scratch + ALIGN16(b->body_max);
    blocks.save = blocks.data + ALIGN16(b->body_max);
    memset(blocks.save, 0, ALIGN16(b->save));
    blocks.fb = s;
    blocks.fb_saved = blocks.fb + picture_bytes(b);
    blocks.screen = blocks.fb_saved + picture_bytes(b);
    blocks.panel_prev = blocks.screen + picture_bytes(b);
    blocks.snap = blocks.panel_prev + picture_bytes(b);
    blocks.hint_rows = blocks.snap + picture_bytes(b);
    blocks.col_top = (int16_t *)(void *)(blocks.hint_rows + ALIGN16((size_t)((b->w + 7) / 8) * TC_HINTS_ZONE_H));
    blocks.tops = (int16_t *)(void *)((uint8_t *)blocks.col_top + ALIGN16((size_t)b->w * sizeof(int16_t)));
    blocks.col_depth = (float *)(void *)((uint8_t *)blocks.tops + ALIGN16((size_t)b->w * sizeof(int16_t)));
    memset(blocks.fb, 0, tc_screen_need(b));
    blocks.gen++;
    tc.fb = blocks.fb;
    tc_mem_p = (tc_arena *)(void *)p;
    return 0;
}

const tc_blocks *tc_arena_blocks(void) {
    if (!tc_mem_p && blocks_set(tc_board_cur)) __builtin_trap();
    return &blocks;
}

uint8_t *tc_leased[TC_LEASES];
static size_t lease_len[TC_LEASES], lease_charged[TC_LEASES], lease_order[TC_LEASES];     /* lease_charged: bytes counted against the program's budget, or 0. lease_order: lease kinds in allocation order, released in reverse. */
static int lease_n;
__attribute__((weak)) uint32_t tc_lua_heap_used(void) { return 0; }
__attribute__((weak)) void tc_lua_collect(void) {}
__attribute__((weak)) uint64_t tc_host_now_us(void) { return 0; }
__attribute__((weak)) int tc_host_audio_latency_ms(void) { return 0; }
__attribute__((weak)) uint32_t tc_lua_idle(uint32_t budget_us) { (void)budget_us; return 0; }
__attribute__((weak)) uint32_t tc_wasm_memory_bytes(void) { return 0; }
__attribute__((weak)) void tc_wasm_memory_limit(uint32_t bytes) { (void)bytes; }

static size_t lit_parts(const tc_board *b) { return b->col_cores < 1 ? 1 : b->col_cores > TC_PAR_MAX ? TC_PAR_MAX : (size_t)b->col_cores; }
size_t tc_lease_size(tc_lease_kind k, const tc_board *b) {
    switch (k) {
    case TC_LEASE_DEPTH: return ALIGN16(tc_depth_bytes(b->w));
    case TC_LEASE_EDGE: return ALIGN16(tc_edge_bytes(b->w));
    case TC_LEASE_PLANET: return ALIGN16(planet_bytes(b));
    case TC_LEASE_PARTICLES: return ALIGN16((size_t)tc_fx_particle_cap_of(b) * TC_FX_PARTICLE_BYTES);
    case TC_LEASE_TIMERS: return ALIGN16((size_t)TC_TIMERS * TC_TIMER_BYTES);
    case TC_LEASE_PLANET_LIT: return ALIGN16((size_t)tc_planet_parts(b, (int)lit_parts(b)) * TC_PLANET_LIT_BYTES);
    case TC_LEASE_TERRAIN_LIT: return ALIGN16(lit_parts(b) * TC_TERRAIN_LIT_BYTES);
    case TC_LEASE_NOISE: return ALIGN16(TC_NOISE_BYTES);
    case TC_LEASE_POPUPS: return ALIGN16(TC_POPUPS_BYTES);
    case TC_LEASE_TEXTBUF: return ALIGN16(TC_TEXTBUF_BYTES);
    case TC_LEASE_PANELS: case TC_LEASE_RAY_PANELS: return ALIGN16(TC_PANELS_BYTES);
    case TC_LEASE_SCENE3: return ALIGN16(tc_scene3_bytes(b));
    case TC_LEASE_GROUND: return ALIGN16((size_t)b->w * b->h * 2);
    case TC_LEASES: break;
    }
    return 0;
}
static size_t held_bytes;       /* C memory outside the Lua heap that counts against the program's budget: sheet planes and tile map cells. */
uint32_t tc_arena_leased_bytes(void) { size_t n = held_bytes; for (int i = 0; i < TC_LEASES; i++) n += lease_charged[i]; return (uint32_t)n; }

/* On a board, the Lua heap and this C memory share one area. Uncounted C memory leaves Lua short of its budget. */
int tc_arena_charge(size_t n) {
    const uint64_t held = (uint64_t)tc_wasm_memory_bytes() + tc_arena_leased_bytes() + n;
    if ((uint64_t)tc_lua_heap_used() + held > tc_lua_mem_cap) tc_lua_collect();
    if ((uint64_t)tc_lua_heap_used() + held > tc_lua_mem_cap) return 0;
    held_bytes += n;
    tc_wasm_memory_limit(tc_lua_mem_cap - tc_arena_leased_bytes());
    return 1;
}
void tc_arena_uncharge(size_t n) { held_bytes = n > held_bytes ? 0 : held_bytes - n; }

static size_t music_held;
void *tc_arena_music(void *p, size_t old, size_t n) {
    if (n > old && !tc_arena_charge(n - old)) return 0;
    void *q = tc_host_music(p, old, n);
    if (n && !q) { if (n > old) tc_arena_uncharge(n - old); return 0; }
    if (n < old) { tc_arena_uncharge(old - n); tc_wasm_memory_limit(tc_lua_mem_cap - tc_arena_leased_bytes()); }
    music_held += n - old;
    return q;
}

uint8_t *tc_arena_lease(tc_lease_kind k) {
    if (tc_leased[k]) return tc_leased[k];
    size_t n = tc_lease_size(k, tc_board_cur);
    uint8_t *p = (uint8_t *)tc_host_lease(k, n);
    if (!p) return 0;
    size_t charged = tc_host_lease_apart(p) ? 0 : n;
    uint64_t held = (uint64_t)tc_wasm_memory_bytes() + tc_arena_leased_bytes() + charged;
    if ((uint64_t)tc_lua_heap_used() + held > tc_lua_mem_cap) tc_lua_collect();
    if ((uint64_t)tc_lua_heap_used() + held > tc_lua_mem_cap) { tc_host_unlease(p, n); return 0; }
    tc_leased[k] = p; lease_len[k] = n; lease_charged[k] = charged; lease_order[lease_n++] = (size_t)k;
    tc_wasm_memory_limit(tc_lua_mem_cap - tc_arena_leased_bytes());
    return p;
}

void tc_arena_release(void) {
    if (!lease_n && !music_held) return;
    tc_audio_reset();
    while (lease_n) {
        int k = (int)lease_order[--lease_n];
        tc_host_unlease(tc_leased[k], lease_len[k]);
        tc_leased[k] = 0; lease_len[k] = 0; lease_charged[k] = 0;
    }
}

int tc_board_set(const tc_board *b) {
    if (!b || tc_board_why_not(b)) return -1;
    tc_arena_release();
    tc_save_flush();                                  /* Flush a changed save before blocks_set reuses the memory that holds the save. */
    if (blocks_set(b)) return -1;
    tc_board_cur = b;
    tc_lua_mem_cap = b->heap;
    tc.scale = 0;
    return 0;
}
