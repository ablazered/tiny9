/* Conversion of a 1-bit frame to RGB565 (high byte first) with software rotation for the AXS15231B over QSPI. rot: 1 = clockwise, 3 = counterclockwise. */
#include "panels.h"

size_t t9_axs15231b_band(const uint8_t *phys, int w, int h, int stride, int rot, int y0, int rows, uint16_t ink, uint16_t paper, uint8_t *out, size_t cap) {
    const int nh = w;
    if (w < 1 || h < 1 || (rot != 1 && rot != 3) || rows < 1 || y0 < 0 || y0 + rows > nh || stride < (w + 7) / 8 || cap < (size_t)h * (size_t)rows * 2) return 0;
    const uint8_t b[2][2] = { { (uint8_t)(paper >> 8), (uint8_t)paper }, { (uint8_t)(ink >> 8), (uint8_t)ink } };
    uint8_t *o = out;
    for (int r = 0; r < rows; r++) {
        const int lx = rot == 1 ? y0 + r : w - 1 - (y0 + r);
        const uint8_t *p = phys + (lx >> 3) + (rot == 1 ? (size_t)(h - 1) * (size_t)stride : 0);
        const int step = rot == 1 ? -stride : stride, sh = 7 - (lx & 7);
        for (int x = 0; x < h; x++, p += step) {
            const uint8_t *c = b[(*p >> sh) & 1];
            *o++ = c[0];
            *o++ = c[1];
        }
    }
    return (size_t)(o - out);
}
