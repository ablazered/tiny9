/* The engine heap: one zeroed PSRAM block at the same address every boot, so a snapshot can restore it. */
#ifndef T9_MEM_H
#define T9_MEM_H
#include <stddef.h>
#include <stdint.h>

static inline int t9mem_promise_ok(size_t largest_free, size_t promised) { return largest_free >= promised; }

int t9mem_init(void);                           /* Returns 0 on success. Call once, before the engine starts. */
void *t9_malloc(size_t n);
void *t9_calloc(size_t n, size_t m);
void *t9_malloc_high(size_t n);                 /* Allocates at the end of the biggest free block. Freeing the buffer before program memory is taken then does not split the free memory. */
void *t9_realloc(void *p, size_t n);
void t9_free(void *p);
void *t9_heap_calloc_aligned(size_t align, size_t n);
uint8_t *t9mem_heap(size_t *len);
int t9mem_promise(size_t promised);             /* Returns 0 if the board's promised heap fits in the area. Call after t9_hibernate_init. */
void t9mem_psram(const char *step);
void t9mem_stats(size_t *used, size_t *free_total, size_t *largest);
size_t t9mem_total(void);
#endif
