/* The memory of the cartridge core: one block from the host, split into buffers that accessors return. The core does not call malloc. */
#ifndef TC_ARENA_H
#define TC_ARENA_H
#include <stddef.h>
#include <stdint.h>
#include "board.h"
#include "hib.h"
#include "modem_rx_int.h"

typedef union { mrx_ws rx; } tc_arena;
typedef struct {
    uint8_t *pool, *file, *scratch, *data, *save;
    uint8_t *fb, *fb_saved, *screen, *panel_prev, *snap, *hint_rows;
    int16_t *col_top, *tops;
    float *col_depth;
    uint32_t gen;                                                      /* Counts the splits of the block. A buffer from a previous split is stale. */
} tc_blocks;
enum { TC_DEPTH_COL_BYTES = 266, TC_EDGE_STRIPE_BYTES = 780, TC_PLANET_ROW_BYTES = 12 };
static inline size_t tc_depth_bytes(int w) { return (size_t)w * TC_DEPTH_COL_BYTES; }
static inline size_t tc_edge_bytes(int w) { return (size_t)(w / 8 + 1) * TC_EDGE_STRIPE_BYTES; }
static inline uint32_t tc_planet_rows(const tc_board *b) { return b->heap >= TC_MB(1) ? 4096u : 512u; }   /* a board with a small heap has no use for a large global grid */
static inline int tc_planet_parts(const tc_board *b, int parts) { return b->heap >= TC_MB(1) ? parts : 1; }

extern tc_arena *tc_mem_p;
#define tc_mem (*tc_mem_p)               /* tc_mem is set when a program or the shell runs (tc_arena_blocks). Only the receiver uses tc_mem.rx (over pool and file) directly. */

/* Leases: zeroed buffers from tc_host_lease, taken on first use and given back at the end of the program (tc_arena_release). */
typedef enum { TC_LEASE_DEPTH, TC_LEASE_EDGE, TC_LEASE_PLANET, TC_LEASE_PARTICLES, TC_LEASE_TIMERS, TC_LEASE_PLANET_LIT, TC_LEASE_TERRAIN_LIT, TC_LEASE_NOISE, TC_LEASE_PANELS, TC_LEASE_RAY_PANELS, TC_LEASE_POPUPS, TC_LEASE_TEXTBUF, TC_LEASE_SCENE3, TC_LEASE_GROUND, TC_LEASES } tc_lease_kind;
/* Kinds from TC_LEASE_TIMERS on are leased only with TC_ARENA_HOST (a chip without PSRAM). Other builds keep them static. */
enum { TC_PLANET_LIT_BYTES = 12288, TC_TERRAIN_LIT_BYTES = 4096, TC_NOISE_BYTES = 8192, TC_PANELS_BYTES = 4096, TC_POPUPS_BYTES = 5632, TC_TEXTBUF_BYTES = 4096 };
extern uint8_t *tc_leased[TC_LEASES];
uint8_t *tc_arena_lease(tc_lease_kind k);          /* Taken on first use. NULL: no host memory or no room in the program's budget. */
static inline uint8_t *tc_arena_leased(tc_lease_kind k) { return tc_leased[k]; }
#ifdef TC_ARENA_HOST
static inline int tc_ondemand(tc_lease_kind k) { return tc_arena_lease(k) != NULL; }
#else
static inline int tc_ondemand(tc_lease_kind k) { (void)k; return 1; }
#endif
size_t tc_lease_size(tc_lease_kind k, const tc_board *b);
uint32_t tc_arena_leased_bytes(void);              /* Bytes that use the program's budget: leases that are not apart from the budget, and tc_arena_charge() bytes. */
int tc_arena_charge(size_t n);                     /* Counts n bytes of the program's C memory against its budget. Returns 1, or 0 if there is no room (nothing is counted then). */
void tc_arena_uncharge(size_t n);
/* Resizes music block p (p NULL: new, n 0: free). NULL: failed, nothing changed. The block can move: stop the song or hold the audio lock. */
void *tc_arena_music(void *p, size_t old, size_t n);
void *tc_host_music(void *p, size_t old, size_t n);
void tc_arena_release(void);
void *tc_host_lease(tc_lease_kind k, size_t bytes);   /* Returns zeroed, 16-byte aligned memory for lease k, or NULL. The host can use k to give each lease its own place. */
void tc_host_unlease(void *p, size_t bytes);       /* Ends a lease. Leases end in the reverse order of the tc_host_lease() calls. */
int tc_host_lease_apart(const void *p);            /* 1: the lease is engine memory outside the program's budget (weak default). 0: the lease shares the program's memory. */

/* Host block of need bytes, 16-aligned, valid until the next tc_board_set. On NULL, tc_board_set fails and changes nothing. */
void *tc_host_arena(size_t need);
size_t tc_arena_need(const tc_board *b);
/* Screen-sized buffers: 16-aligned, zeroed by the core, preferably in fast memory, valid until the next tc_board_set. NULL: none that big. */
size_t tc_screen_need(const tc_board *b);
void *tc_host_screen(size_t need);
const tc_blocks *tc_arena_blocks(void);

/* program = 1: the program keeps pointers into the pool, so lending the pool is refused until the next launch. 0: the shell. */
uint8_t *tc_arena_pool(int program);
uint8_t *tc_arena_file(void);
uint8_t *tc_arena_scratch(void);      /* Every call changes tc_arena_scratch_epoch(), so a reader of earlier bytes can detect that the bytes may be gone. */
uint32_t tc_arena_scratch_epoch(void);
int tc_arena_state_regions(tc_hib_region *r);
uint8_t *tc_arena_data(void);          /* Owned by the program, like the pool: filled by a launch and valid until the next launch. */

/* Lends pool and file, or returns -1 while a program holds the pool. lost() runs once before a take-back, not on tc_arena_return. */
int tc_arena_lend(void (*lost)(void));
void tc_arena_return(void);
#endif
