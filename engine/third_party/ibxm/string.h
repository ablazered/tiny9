/* shim: ibxm.c includes "string.h"; the core supplies these (libc natively, core/mem.c freestanding). */
#include <stddef.h>
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
