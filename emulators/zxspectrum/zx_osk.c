#include "zx_keys.h"
#include "plat.h"

enum { CELL_W = 36, CELL_H = 14, OSK_X = 20, OSK_Y = 164 };

void osk_draw(void) {
    p_rectfill(OSK_X - 4, OSK_Y - 4, 10 * CELL_W + 8, 4 * CELL_H + 8, 0);
    for (int y = 0; y < 4; y++)
        for (int x = 0; x < 10; x++) {
            int code = zk_osk_code(x, y), cx = OSK_X + x * CELL_W, cy = OSK_Y + y * CELL_H, sel = x == zk_osk_x() && y == zk_osk_y();
            const char *s = zk_label(code);
            p_rectfill(cx, cy, CELL_W - 2, CELL_H - 2, sel);
            if (!sel) { p_rectfill(cx, cy, CELL_W - 2, 1, 1); p_rectfill(cx, cy + CELL_H - 3, CELL_W - 2, 1, 1); p_rectfill(cx, cy, 1, CELL_H - 2, 1); p_rectfill(cx + CELL_W - 3, cy, 1, CELL_H - 2, 1); }
            if (zk_osk_latched(code)) p_rectfill(cx + 2, cy + 2, CELL_W - 6, CELL_H - 6, 1), p_rectfill(cx + 3, cy + 3, CELL_W - 8, CELL_H - 8, 0);
            p_text(s, cx + (CELL_W - 2 - p_text_w(s)) / 2, cy + 2, !sel);
        }
}
