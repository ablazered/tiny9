#include "panels.h"

size_t t9_rgb565_strip(const uint8_t *phys, int w, int h, int stride, int y0, int rows, uint16_t ink, uint16_t paper, uint16_t *out, size_t cap_px) {
    if (w < 1 || rows < 1 || y0 < 0 || y0 + rows > h || stride < (w + 7) / 8 || cap_px < (size_t)w * (size_t)rows) return 0;
    for (int r = 0; r < rows; r++) {
        const uint8_t *src = phys + (size_t)(y0 + r) * (size_t)stride;
        uint16_t *dst = out + (size_t)r * (size_t)w;
        for (int x = 0; x < w; x++) dst[x] = (src[x >> 3] >> (7 - (x & 7))) & 1 ? ink : paper;
    }
    return (size_t)w * (size_t)rows;
}
