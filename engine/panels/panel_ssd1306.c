/* SSD1306 layout: 1-bit rows (MSB first) to 8-row pages, one byte per column, bit 0 = top row of the page. */
#include "panels.h"

size_t t9_ssd1306_pages(const uint8_t *phys, int w, int h, int stride, uint8_t *out, size_t cap) {
    if (w < 1 || h < 1 || w > 256 || h > 256 || stride < (w + 7) / 8) return 0;
    const int pages = (h + 7) / 8;
    if (cap < (size_t)w * (size_t)pages) return 0;
    for (int p = 0; p < pages; p++)
        for (int x = 0; x < w; x++) {
            unsigned v = 0;
            for (int b = 0; b < 8 && p * 8 + b < h; b++) v |= (unsigned)((phys[(size_t)(p * 8 + b) * (size_t)stride + (size_t)(x >> 3)] >> (7 - (x & 7))) & 1u) << b;
            out[(size_t)p * (size_t)w + (size_t)x] = (uint8_t)v;
        }
    return (size_t)w * (size_t)pages;
}
