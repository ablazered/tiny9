/* The caller does the clipping. */
#ifndef TC_COL_PX_H
#define TC_COL_PX_H
#include "tc_state.h"

static inline void tc_col_put(int x, int y, int ink) {
    if (tc.plain) {
        uint8_t *b = tc.fbp + (size_t)y * (size_t)tc.stride + (size_t)(x >> 3), m = (uint8_t)(0x80 >> (x & 7));
        *b = ink ? (uint8_t)(*b | m) : (uint8_t)(*b & ~m);
    } else tc_put_screen(x, y, ink);
}

/* Rows [y0, y1) of column x in the pattern bits of tc_col_ink. The caller counts the rows for the cost. */
static inline void tc_col_run_raw(int x, int y0, int y1, unsigned ink) {
    if (!tc.plain) { for (int y = y0; y < y1; y++) tc_put_screen(x, y, (int)(ink >> (y & 3) & 1)); return; }
    const size_t stride = (size_t)tc.stride;
    const uint8_t m = (uint8_t)(0x80 >> (x & 7));
    uint8_t *p = tc.fbp + (size_t)y0 * stride + (size_t)(x >> 3);
    int y = y0;
    if (ink == 0 || ink == 15) {
        const uint8_t keep = (uint8_t)~m;
        if (ink) for (; y < y1; y++, p += stride) *p |= m; else for (; y < y1; y++, p += stride) *p &= keep;
        return;
    }
    for (; y < y1; y++, p += stride) *p = (ink >> (y & 3) & 1) ? (uint8_t)(*p | m) : (uint8_t)(*p & ~m);
}

/* Plain screen only. w is 1, 2, 4 or 8 and divides x. rows[y & 3] holds the ink bits in place, mask the block bits. The caller counts rows. */
static inline void tc_col_block_raw(int x, int y0, int y1, uint8_t mask, const uint8_t rows[4]) {
    const size_t stride = (size_t)tc.stride;
    const uint8_t keep = (uint8_t)~mask;
    uint8_t *p = tc.fbp + (size_t)y0 * stride + (size_t)(x >> 3);
    int j = y0 & 3;
    for (int y = y0; y < y1; y++, p += stride, j = (j + 1) & 3) *p = (uint8_t)((*p & keep) | rows[j]);
}
#endif
