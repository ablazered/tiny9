/* Force-included into the engine to redirect malloc and related calls to the heap in t9mem.c, which supports snapshots. */
#include <stddef.h>
void *t9_malloc(size_t n);
void *t9_calloc(size_t n, size_t m);
void *t9_realloc(void *p, size_t n);
void t9_free(void *p);
#define malloc t9_malloc
#define calloc t9_calloc
#define realloc t9_realloc
#define free t9_free
