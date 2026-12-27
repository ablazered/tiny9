#include "gb_core.h"

static const uint8_t PALETTE[16] = { 255, 255, 255, 0, 170, 170, 170, 0, 85, 85, 85, 0, 0, 0, 0, 0 };
static uint8_t pic[GB_H * GB_PIC_ROW];

const uint8_t *gb_screen(void) { return pic; }
const uint8_t *gb_palette(void) { return PALETTE; }
void gb_line(int y, const uint8_t *shade) {
    for (int i = 0; i < GB_PIC_ROW; i++) {
        const uint8_t *s = shade + 4 * i;
        pic[y * GB_PIC_ROW + i] = (uint8_t)((s[0] & 3) << 6 | (s[1] & 3) << 4 | (s[2] & 3) << 2 | (s[3] & 3));
    }
}
