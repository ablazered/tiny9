#ifndef REF_BLIT_H
#define REF_BLIT_H
#include "tc.h"
#include "tc_state.h"
#include "gfx_cost.h"

static int bit_at(const uint8_t *b, int w, int x, int y) { return (b[y * ((w + 7) >> 3) + (x >> 3)] >> (7 - (x & 7))) & 1; }

static void ref_blit(const tc_sprite *s, int x, int y, int flags) {
    int w = s->w, h = s->h, rot = (flags & TC_ROT_MASK) >> TC_ROT_SHIFT, ow = (rot & 1) ? h : w, oh = (rot & 1) ? w : h;
    int cx0 = x - tc.cam_x > tc.clip_x0 ? x - tc.cam_x : tc.clip_x0, cx1 = x - tc.cam_x + ow < tc.clip_x1 ? x - tc.cam_x + ow : tc.clip_x1;
    int cy0 = y - tc.cam_y > tc.clip_y0 ? y - tc.cam_y : tc.clip_y0, cy1 = y - tc.cam_y + oh < tc.clip_y1 ? y - tc.cam_y + oh : tc.clip_y1;
    const int modes = tc.dither < 16 || tc.drawmode != TC_DRAW_INK || tc.maskp;
    for (int cy = cy0; cy < cy1 && cx1 > cx0; cy++) {
        if (rot) continue;
        tc_chip_acc.pixels += TC_COST_BLIT_ROW + (modes ? TC_COST_BLIT_MODE_ROW : 0) + (tc.dither < 16 ? TC_COST_BLIT_DITHER_ROW : 0);
        for (int cx = cx0; cx < cx1; cx++) if (cx == cx0 || cx % 8 == 0) tc_chip_acc.pixels += TC_COST_BLIT_BYTE + (flags & TC_FLIP_X ? TC_COST_BLIT_FLIP_BYTE : modes ? TC_COST_BLIT_MODE_BYTE : 0);
    }
    if (rot && cx1 > cx0 && cy1 > cy0) tc_chip_acc.pixels += TC_BLIT_ROT_UNITS((uint32_t)(cx1 - cx0) * (uint32_t)(cy1 - cy0), modes);
    for (int dy = 0; dy < oh; dy++)
        for (int dx = 0; dx < ow; dx++) {
            int fx, fy;
            switch (rot) {
            case 0: fx = dx; fy = dy; break;
            case 1: fx = dy; fy = h - 1 - dx; break;
            case 2: fx = w - 1 - dx; fy = h - 1 - dy; break;
            default: fx = w - 1 - dy; fy = dx; break;
            }
            int sx = (flags & TC_FLIP_X) ? w - 1 - fx : fx, sy = (flags & TC_FLIP_Y) ? h - 1 - fy : fy;
            if (s->mask && !bit_at(s->mask, w, sx, sy)) continue;
            if (bit_at(s->bits, w, sx, sy)) tc_put_screen(x + dx - tc.cam_x, y + dy - tc.cam_y, tc.color);
            else if (flags & TC_OPAQUE) tc_put_screen(x + dx - tc.cam_x, y + dy - tc.cam_y, !tc.color);
        }
}
#endif
