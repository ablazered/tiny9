#include <stdint.h>
#include <stdlib.h>
#include <string.h>

void *memcpy(void *d, const void *s, size_t n) {
    uint8_t *a = d; const uint8_t *b = s;
    if (!(((uintptr_t)a | (uintptr_t)b) & 3)) { uint32_t *wa = d; const uint32_t *wb = s; for (; n >= 4; n -= 4) *wa++ = *wb++; a = (uint8_t *)wa; b = (const uint8_t *)wb; }
    while (n--) *a++ = *b++;
    return d;
}
void *memmove(void *d, const void *s, size_t n) {
    uint8_t *a = d; const uint8_t *b = s;
    if (a < b) while (n--) *a++ = *b++;
    else { a += n; b += n; while (n--) *--a = *--b; }
    return d;
}
void *memset(void *d, int c, size_t n) {
    uint8_t *a = d; uint8_t v = (uint8_t)c;
    if (!((uintptr_t)a & 3) && n >= 4) { uint32_t w = v * 0x01010101u, *wa = d; for (; n >= 4; n -= 4) *wa++ = w; a = (uint8_t *)wa; }
    while (n--) *a++ = v;
    return d;
}
int memcmp(const void *a, const void *b, size_t n) {
    const uint8_t *x = a, *y = b;
    for (; n; n--, x++, y++) if (*x != *y) return *x - *y;
    return 0;
}
void abort(void) { __builtin_trap(); }
