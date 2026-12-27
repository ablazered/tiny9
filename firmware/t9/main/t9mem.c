/* Lua and WASM share one memory area and one heap because they never run together. */
#include <stdio.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "multi_heap.h"
#include "t9.h"
#include "t9mem.h"

/* PSRAM left free for allocations after this block. See T9_PSRAM_RESERVE_KB in boards/tools/board_memory.py. */
enum { RESERVE = T9_PSRAM_RESERVE_KB * 1024, ARENA_ALIGN = 64 };
static uint8_t *block;
static size_t total;
static multi_heap_handle_t heap;

int t9mem_init(void) {
    size_t big = heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    printf("t9mem: PSRAM before the area: free %u KB, largest block %u KB, reserve %u KB\n", (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024), (unsigned)(big / 1024), (unsigned)(RESERVE / 1024));
    if (big <= RESERVE + 512 * 1024) return -1;
    total = (big - RESERVE) & ~(size_t)4095;
    block = heap_caps_aligned_alloc(4096, total, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!block) return -1;
    memset(block, 0, total);
    heap = multi_heap_register(block, total);
    printf("t9mem: engine area %u KB at %p\n", (unsigned)(total / 1024), block);
    return heap ? 0 : -1;
}

void t9mem_psram(const char *step) { printf("t9mem: PSRAM outside the area after %s: free %u B, largest block %u B\n", step, (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM)); }

static int mine(const void *p) { return (const uint8_t *)p >= block && (const uint8_t *)p < block + total; }
void *t9_malloc(size_t n) { return multi_heap_malloc(heap, n); }
void *t9_malloc_high(size_t n) {
    enum { SLACK = 256 };
    multi_heap_info_t i;
    multi_heap_get_info(heap, &i);
    void *below = i.largest_free_block > n + SLACK ? t9_malloc(i.largest_free_block - n - SLACK) : NULL, *p = t9_malloc(n);
    t9_free(below);
    return p;
}
void *t9_calloc(size_t n, size_t m) { void *p = t9_malloc(n * m); if (p) memset(p, 0, n * m); return p; }
void *t9_realloc(void *p, size_t n) {
    if (!p) return t9_malloc(n);
    if (!mine(p)) {                                      /* A libc block (for example from strdup) moves into the engine heap when the engine resizes it. */
        void *q = t9_malloc(n);
        size_t old = heap_caps_get_allocated_size(p);
        if (q) { memcpy(q, p, n < old ? n : old); heap_caps_free(p); }
        return q;
    }
    return multi_heap_realloc(heap, p, n);
}
void t9_free(void *p) { if (!p) return; if (mine(p)) multi_heap_free(heap, p); else heap_caps_free(p); }
void *t9_heap_calloc_aligned(size_t align, size_t n) {
    void *p = multi_heap_aligned_alloc(heap, n, align);
    if (p) memset(p, 0, n);
    else {
        multi_heap_info_t i;
        multi_heap_get_info(heap, &i);
        printf("t9mem: no %u bytes for a lease: the heap holds %u KB, %u KB free (largest block %u KB)\n", (unsigned)n, (unsigned)(i.total_allocated_bytes / 1024), (unsigned)(i.total_free_bytes / 1024),
               (unsigned)(i.largest_free_block / 1024));
    }
    return p;
}

void t9mem_stats(size_t *used, size_t *free_total, size_t *largest) {
    multi_heap_info_t i;
    multi_heap_get_info(heap, &i);
    *used = i.total_allocated_bytes; *free_total = i.total_free_bytes; *largest = i.largest_free_block;
}

int t9mem_promise(size_t promised) {
    multi_heap_info_t i;
    multi_heap_get_info(heap, &i);
    const int ok = t9mem_promise_ok(i.largest_free_block, promised);
    printf("t9mem: the board promises its program %u KB: the area of %u KB has %u KB free in %u KB at most in one block after the hibernation buffers: %s\n", (unsigned)(promised / 1024), (unsigned)(total / 1024),
           (unsigned)(i.total_free_bytes / 1024), (unsigned)(i.largest_free_block / 1024), ok ? "kept" : "NOT KEPT");
    return ok ? 0 : -1;
}

uint8_t *t9mem_heap(size_t *len) { *len = total; return block; }
size_t t9mem_total(void) { return total; }
