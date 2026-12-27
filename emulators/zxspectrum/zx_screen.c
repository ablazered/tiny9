/* Spectrum screen as 4-bit palette indices for blit_pal. Index: the Spectrum color, plus 8 for the brighter color of the cell. */
#include "zx.h"

uint8_t zx_fb[ZX_SCR_H * ZX_SCR_W / 2];
/* Gray palette, bytes B G R 0. A brighter Spectrum color is darker on the console. */
#define G(v) v, v, v, 0
const uint8_t zx_pal[16 * 4] = {
    G(255), G(200), G(185), G(165), G(145), G(130), G(115), G(100),
    G(90),  G(80),  G(70),  G(60),  G(48),  G(32),  G(16),  G(0),
};
static const uint8_t LUM[8] = { 0, 11, 30, 41, 59, 70, 89, 100 };

const uint8_t zx_colors[16 * 4] = {      /* B G R 0: normal, then BRIGHT */
    0, 0, 0, 0,  215, 0, 0, 0,  0, 0, 215, 0,  215, 0, 215, 0,  0, 215, 0, 0,  215, 215, 0, 0,  0, 215, 215, 0,  215, 215, 215, 0,
    0, 0, 0, 0,  255, 0, 0, 0,  0, 0, 255, 0,  255, 0, 255, 0,  0, 255, 0, 0,  255, 255, 0, 0,  0, 255, 255, 0,  255, 255, 255, 0,
};
void zx_render(int colors) {
    static uint32_t spread[256];                /* Maps 8 bitmap bits to 8 nibbles of a little-endian 32-bit word. A set bit gives the nibble 15. */
    if (!spread[255])
        for (int m = 0; m < 256; m++)
            for (int b = 0; b < 8; b++) if (m & (0x80 >> b)) spread[m] |= 15u << ((b >> 1) * 8 + (b & 1 ? 0 : 4));
    uint32_t unset[256], differ[256];
    for (int a = 0; a < 256; a++) {
        int ink = a & 7, paper = a >> 3 & 7;
        if ((a & 0x80) && zx.flash) { int t = ink; ink = paper; paper = t; }
        const int bright = a >> 3 & 8, swapped = LUM[ink] < LUM[paper];
        const uint32_t set = (uint32_t)(ink | (colors ? bright : swapped ? 0 : 8)) * 0x11111111u;
        unset[a] = (uint32_t)(paper | (colors ? bright : swapped ? 8 : 0)) * 0x11111111u;
        differ[a] = set ^ unset[a];
    }
    for (int y = 0; y < ZX_SCR_H; y++) {
        const uint8_t *row = zx.mem + (0x4000 | (y & 0xC0) << 5 | (y & 7) << 8 | (y & 0x38) << 2);
        const uint8_t *attr = zx.mem + 0x5800 + (y >> 3) * 32;
        uint8_t *out = zx_fb + y * (ZX_SCR_W / 2);
        for (int x = 0; x < 32; x++, out += 4) {
            const uint32_t v = unset[attr[x]] ^ (spread[row[x]] & differ[attr[x]]);
            __builtin_memcpy(out, &v, 4);
        }
    }
    zx.scr_dirty = 0;
}
