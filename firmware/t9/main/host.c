#include <stdio.h>
#include <string.h>
#include <time.h>
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "run.h"
#include "arena.h"
#include "t9.h"

/* A wake from sleep launches the cart with the seed of its first launch, so the program starts the same way. */
uint64_t t9_entropy_last;
static uint64_t replay_value;
static int replaying;
void t9_entropy_replay(int on, uint64_t v) { replaying = on; replay_value = v; }
uint64_t tc_host_now_us(void) { return (uint64_t)esp_timer_get_time(); }
#ifdef T9_DEBUG_SHELL
uint64_t tc_host_entropy(void) { return t9_entropy_last = replaying ? replay_value : 0x5eed1234abcd9876ull; }
#else
uint64_t tc_host_entropy(void) { return t9_entropy_last = replaying ? replay_value : ((uint64_t)esp_random() << 32) | esp_random(); }
#endif

#ifdef TC_ARENA_HOST
/* Without PSRAM, the core's block does not fit in static memory and is allocated on the heap. */
static void *block;
#ifdef T9_EMULATE_FREE_KB
static void emulate_free_heap(void) {
    static int done;
    if (done) return;
    done = 1;
    const size_t want = (size_t)T9_EMULATE_FREE_KB * 1024;
    size_t taken = 0, f;
    while ((f = heap_caps_get_free_size(MALLOC_CAP_8BIT)) > want) {
        size_t n = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
        if (n > f - want) n = f - want;
        if (n < 16 || !heap_caps_malloc(n - 8, MALLOC_CAP_8BIT)) break;      /* 8 bytes for the heap's block header. */
        taken += n;
    }
    printf("emulate: internal heap cut by %u B to %u B free (the emulated chip's free_kb %u)\n", (unsigned)taken, (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT), (unsigned)T9_EMULATE_FREE_KB);
}
#endif
void *tc_host_arena(size_t need) {
#ifdef T9_EMULATE_FREE_KB
    emulate_free_heap();
#endif
    heap_caps_free(block);
    block = heap_caps_aligned_alloc(16, need, MALLOC_CAP_8BIT);
    printf("arena: %u bytes %s (largest free block %u)\n", (unsigned)need, block ? "taken" : "NOT AVAILABLE", (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    return block;
}
#endif

/* Leases and music memory count against heap_kb. */
#ifdef T9_FIXED_MEM
#include "t9mem.h"
void *tc_host_lease(tc_lease_kind k, size_t bytes) { (void)k; return t9_heap_calloc_aligned(16, bytes); }
void tc_host_unlease(void *p, size_t bytes) { (void)bytes; t9_free(p); }
void *tc_host_music(void *p, size_t old, size_t n) { (void)old; if (!n) { t9_free(p); return NULL; } return t9_realloc(p, n); }
#else
void *tc_host_lease(tc_lease_kind k, size_t bytes) { (void)k; return heap_caps_aligned_calloc(16, 1, bytes, MALLOC_CAP_8BIT); }
void tc_host_unlease(void *p, size_t bytes) { (void)bytes; heap_caps_free(p); }
void *tc_host_music(void *p, size_t old, size_t n) { (void)old; if (!n) { heap_caps_free(p); return NULL; } return heap_caps_realloc(p, n, MALLOC_CAP_8BIT); }
#endif
int tc_host_lease_apart(const void *p) { (void)p; return 0; }

static uint8_t *shell;                                 /* This copy is kept because the core runs the shell from it. */
static uint32_t shell_len;
#ifdef T9_DEBUG_SHELL
#include "esp_timer.h"
volatile int64_t t9_dbg_shell_us[8];
volatile uint32_t t9_dbg_shell_starts;
#endif
int t9_shell_start(void) {
#ifdef T9_DEBUG_SHELL
    t9_dbg_shell_us[t9_dbg_shell_starts++ & 7] = esp_timer_get_time();
#endif
    if (tc_shell_kind() == TC_SHELL_C) return tc_run_shell(NULL, 0);       /* C shell for boards too small for the Lua launcher */
    if (!shell) shell = t9_cart_load("launcher", &shell_len);
    return shell ? tc_run_shell(shell, shell_len) : -1;
}
void tc_host_exit_to_shell(void) {
#ifdef T9_RECEIVER_IMAGE
    t9_receive_leave();
#else
    t9_shell_start();
#endif
}

/* The phone sets the wall clock on the receive screen. The time survives restart and deep sleep. The result is 0 if the clock was never set. */
int64_t tc_host_unix_time(void) { const time_t t = time(NULL); return t >= 1767225600 ? (int64_t)t : 0; }
