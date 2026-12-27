#ifndef TC_ALGO_RESORT_H
#define TC_ALGO_RESORT_H
#include <stdint.h>
#include <string.h>

enum { TC_RESORT_ITEM_MAX = 32 };

/* Returns the number of shifts. A result of bound + 1 means that the sort stopped early and the partly sorted array needs a full sort. */
static inline uint32_t tc_resort(void *base, uint32_t n, size_t size, int (*cmp)(const void *, const void *), uint32_t bound) {
    uint8_t *a = base, tmp[TC_RESORT_ITEM_MAX];
    uint32_t shifts = 0;
    for (uint32_t i = 1; i < n; i++) {
        if (cmp(a + (size_t)(i - 1) * size, a + (size_t)i * size) <= 0) continue;
        memcpy(tmp, a + (size_t)i * size, size);
        uint32_t j = i;
        while (j > 0 && cmp(a + (size_t)(j - 1) * size, tmp) > 0) {
            memcpy(a + (size_t)j * size, a + (size_t)(j - 1) * size, size);
            j--;
            if (++shifts > bound) { memcpy(a + (size_t)j * size, tmp, size); return shifts; }
        }
        memcpy(a + (size_t)j * size, tmp, size);
    }
    return shifts;
}
#endif
