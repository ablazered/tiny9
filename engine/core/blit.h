#ifndef TC_BLIT_H
#define TC_BLIT_H
#include <stdint.h>

enum { TC_BLIT_SKIP_INK = 1 << 8, TC_BLIT_SKIP_PAPER = 1 << 9, TC_BLIT_SKIP_CLEAR = 1 << 10 };

static inline uint8_t tc_fetch8(const uint8_t *row, int stride, int x) {
    int i = x >> 3, s = x & 7;
    unsigned hi = (unsigned)i < (unsigned)stride ? row[i] : 0, lo = (unsigned)(i + 1) < (unsigned)stride ? row[i + 1] : 0;
    return (uint8_t)(((hi << 8 | lo) >> (8 - s)) & 0xFF);
}

/* Mask of pixels x0 <= x < x1 in row byte bx (bit 7 is pixel 8 * bx). bx must be in x0 >> 3 .. (x1 - 1) >> 3. */
static inline unsigned tc_edge_mask(int x0, int x1, int bx) {
    int X = bx * 8, lo = (x0 > X ? x0 : X) - X, hi = (x1 < X + 8 ? x1 : X + 8) - X;
    return (0xFFu >> lo) & (0xFFu << (8 - hi)) & 0xFF;
}

uint32_t tc_blit_mode_units(uint32_t rows, uint32_t bytes, int flip_x);
uint32_t tc_blit_units(uint32_t rows, uint32_t bytes, int flip_x);

/* Draws a region of a 1-bit image (MSB first) at screen (x, y): clipped, no camera. Ink is color, other pixels !color. The region must fit the image. */
void tc_blit_rows(const uint8_t *bits, const uint8_t *mask, int stride, int sx, int sy, int w, int h, int x, int y, int flags, int color);

/* Sets (set != 0) or clears pixels x0 <= x < x1 of screen row y. Applies the clip, no cost accounting. */
void tc_blit_span(int y, int x0, int x1, int set);
#endif
