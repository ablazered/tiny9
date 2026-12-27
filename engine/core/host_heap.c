/* Core memory blocks from the C heap for the web page and the tiny9 CLI. Build with -DTC_ARENA_HOST -DTC_SCREEN_HOST -DTC_LEASE_HOST. */
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "arena.h"

static void *take(size_t n) {                  /* aligned_alloc is not available on every target, so the raw pointer is stored in front of the aligned block. */
    uint8_t *raw = malloc(n + 32), *p;
    if (!raw) return NULL;
    p = (uint8_t *)(((uintptr_t)raw + 16 + 15) & ~(uintptr_t)15);
    ((void **)(void *)p)[-1] = raw;
    memset(p, 0, n);
    return p;
}
static void give(void *p) { if (p) free(((void **)p)[-1]); }

typedef struct { void *p; size_t cap; } held;
static void *grow(held *h, size_t need) {
    if (need > h->cap) {
        void *n = take(need);
        if (!n) return NULL;
        give(h->p);
        h->p = n; h->cap = need;
    }
    return h->p;
}
static held arena, screen;
void *tc_host_arena(size_t need) { return grow(&arena, need); }
void *tc_host_screen(size_t need) { return grow(&screen, need); }
void *tc_host_lease(tc_lease_kind k, size_t bytes) { (void)k; return take(bytes); }
void tc_host_unlease(void *p, size_t bytes) { (void)bytes; give(p); }
void *tc_host_music(void *p, size_t old, size_t n) { (void)old; if (!n) { free(p); return NULL; } return realloc(p, n); }
