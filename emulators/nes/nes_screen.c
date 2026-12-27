#include "nes_core.h"
#include "nes_screen.h"
#include "../common/plat.h"

enum { CROP = 8, ROWS = NC_H - 2 * CROP, X0 = (400 - NC_W) / 2, Y0 = (228 - ROWS) / 2 };
static const uint32_t RGB[64] = {      /* The NES palette from nesdev.org/pal.txt */
    0x757575, 0x271B8F, 0x0000AB, 0x47009F, 0x8F0077, 0xAB0013, 0xA70000, 0x7F0B00, 0x432F00, 0x004700, 0x005100, 0x003F17, 0x1B3F5F, 0x000000, 0x000000, 0x000000,
    0xBCBCBC, 0x0073EF, 0x233BEF, 0x8300F3, 0xBF00BF, 0xE7005B, 0xDB2B00, 0xCB4F0F, 0x8B7300, 0x009700, 0x00AB00, 0x00933B, 0x00838B, 0x000000, 0x000000, 0x000000,
    0xFFFFFF, 0x3FBFFF, 0x5F97FF, 0xA78BFD, 0xF77BFF, 0xFF77B7, 0xFF7763, 0xFF9B3B, 0xF3BF3F, 0x83D313, 0x4FDF4B, 0x58F898, 0x00EBDB, 0x000000, 0x000000, 0x000000,
    0xFFFFFF, 0xABE7FF, 0xC7D7FF, 0xD7CBFF, 0xFFC7FF, 0xFFC7DB, 0xFFBFB3, 0xFFDBAB, 0xFFE7A3, 0xE3FFA3, 0xABF3BF, 0xB3FFCF, 0x9FFFF3, 0x000000, 0x000000, 0x000000,
};
static uint8_t pal[1024];       /* 256 little-endian 0x00RRGGBB entries. Entry 0 is the backdrop and entry n + 1 is color n. */
static int backdrop = -1;

static void put(int e, uint32_t rgb) { pal[e * 4] = (uint8_t)rgb; pal[e * 4 + 1] = (uint8_t)(rgb >> 8); pal[e * 4 + 2] = (uint8_t)(rgb >> 16); pal[e * 4 + 3] = 0; }
void ns_open(void) {
    backdrop = -1;
    for (int c = 0; c < 64; c++) put(c + 1, RGB[c]);
}
const uint8_t *ns_palette(void) { return pal; }
void ns_draw(int threshold_default) {
    if (nc_backdrop() != backdrop) { backdrop = nc_backdrop(); put(0, RGB[backdrop]); }
    p_blit_pal8(nc_pixels() + CROP * NC_W, NC_W, ROWS, NC_W, X0, Y0, pal, threshold_default);
}
