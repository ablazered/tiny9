#include "tc.h"
#include "tc_state.h"
#include "blit.h"
#include "gfx_cost.h"

static int bit_at(const uint8_t *b, int w, int x, int y) {
    int stride = (w + 7) >> 3;
    return (b[y * stride + (x >> 3)] >> (7 - (x & 7))) & 1;
}

static int imax(int a, int b) { return a > b ? a : b; }
static int imin(int a, int b) { return a < b ? a : b; }

uint32_t tc_blit_mode_units(uint32_t rows, uint32_t bytes, int flip_x) {
    const uint32_t row = tc.plain ? 0 : TC_COST_BLIT_MODE_ROW + (tc.dither < 16 ? TC_COST_BLIT_DITHER_ROW : 0);
    return rows * row + bytes * (flip_x ? TC_COST_BLIT_FLIP_BYTE : tc.plain ? 0 : TC_COST_BLIT_MODE_BYTE);
}
uint32_t tc_blit_units(uint32_t rows, uint32_t bytes, int flip_x) { return rows * TC_COST_BLIT_ROW + bytes * TC_COST_BLIT_BYTE + tc_blit_mode_units(rows, bytes, flip_x); }

static void count_visited(int x0, int y0, int w, int h) {
    int cx0 = imax(x0, tc.clip_x0), cx1 = imin(x0 + w, tc.clip_x1);
    int cy0 = imax(y0, tc.clip_y0), cy1 = imin(y0 + h, tc.clip_y1);
    if (cx1 > cx0 && cy1 > cy0) tc_chip_acc.pixels += TC_BLIT_ROT_UNITS((uint32_t)(cx1 - cx0) * (uint32_t)(cy1 - cy0), !tc.plain);
}

static uint8_t reverse8(uint8_t b) {
    b = (uint8_t)((b & 0xF0) >> 4 | (b & 0x0F) << 4);
    b = (uint8_t)((b & 0xCC) >> 2 | (b & 0x33) << 2);
    return (uint8_t)((b & 0xAA) >> 1 | (b & 0x55) << 1);
}

/* ink_on, paper_on and clear_on are 0 or 0xFF. e0 and e1 are the edge masks of the first and last byte. pass is the dither mask (0xFF: none). */
static void blit_row_plain(uint8_t *drow, const uint8_t *brow, const uint8_t *mrow, int stride, int s0, int bx0, int bx1, unsigned e0, unsigned e1, unsigned pass, unsigned ink_on, unsigned paper_on,
                           unsigned clear_on, int color) {
    const int sh = s0 & 7, back = 8 - sh, safe = stride - 1;      /* Source bytes i and i + 1 form the 8 pixels. Both bytes are inside the row for 0 <= i < stride - 1. */
    int i = s0 >> 3;
    const int ink_only = !paper_on && !clear_on;
    for (int bx = bx0; bx <= bx1; bx++, i++) {
        if (ink_only && !sh) {
            while (i >= 0 && !((uintptr_t)(brow + i) & 3) && i + 4 <= stride && bx + 3 <= bx1 && !*(const uint32_t *)(const void *)(brow + i)) { i += 4; bx += 4; }
            if (bx > bx1) break;
        }
        unsigned valid = (bx == bx0 ? e0 : 0xFFu) & (bx == bx1 ? e1 : 0xFFu) & pass, b, m;
        if ((unsigned)i < (unsigned)safe) {
            b = ((unsigned)(brow[i] << 8 | brow[i + 1]) >> back) & 0xFFu;
            m = mrow ? ((unsigned)(mrow[i] << 8 | mrow[i + 1]) >> back) & 0xFFu : 0xFFu;
        } else {
            b = tc_fetch8(brow, stride, i * 8 + sh);
            m = mrow ? tc_fetch8(mrow, stride, i * 8 + sh) : 0xFFu;
        }
        unsigned ink = ink_on & b & m, paper = (paper_on & m & ~b) | (clear_on & ~m & 0xFFu);
        unsigned touch = (ink | paper) & valid, paint = (color ? ink : paper) & touch;
        drow[bx] = (uint8_t)((drow[bx] & ~touch) | paint);
    }
}

/* Returns the cost in units without tc_scale and charges nothing. blit_pal calls this function on both cores for disjoint rows and charges each part. */
static uint32_t blit_rows_units(const uint8_t *bits, const uint8_t *mask, int stride, int sx, int sy, int w, int h, int x, int y, int flags, int color) {
    int x0 = imax(x, tc.clip_x0), x1 = imin(x + w, tc.clip_x1), y0 = imax(y, tc.clip_y0), y1 = imin(y + h, tc.clip_y1);
    if (x1 <= x0 || y1 <= y0) return 0;
    const int flip_x = flags & TC_FLIP_X, plain = tc.plain, mode = tc.drawmode, bx0 = x0 >> 3, bx1 = (x1 - 1) >> 3, dstride = tc.stride;
    const uint32_t units = tc_blit_units((uint32_t)(y1 - y0), (uint32_t)(y1 - y0) * (uint32_t)(bx1 - bx0 + 1), flip_x);
    const unsigned ink_on = (flags & TC_BLIT_SKIP_INK) ? 0 : 0xFF, paper_on = (flags & TC_BLIT_SKIP_PAPER) ? 0 : 0xFF, clear_on = (flags & TC_BLIT_SKIP_CLEAR) ? 0 : 0xFF;
    uint8_t *const fbp = tc.fbp, *const maskp = tc.maskp;
    if (plain && !flip_x && !maskp) {
        const unsigned e0 = tc_edge_mask(x0, x1, bx0), e1 = tc_edge_mask(x0, x1, bx1);
        const int s0 = sx + bx0 * 8 - x;
        for (int dy = y0; dy < y1; dy++) {
            int sr = sy + ((flags & TC_FLIP_Y) ? h - 1 - (dy - y) : dy - y);
            blit_row_plain(&fbp[dy * dstride], bits + (size_t)sr * (size_t)stride, mask ? mask + (size_t)sr * (size_t)stride : NULL, stride, s0, bx0, bx1, e0, e1, 0xFF, ink_on, paper_on, clear_on, color);
        }
        return units;
    }
    for (int dy = y0; dy < y1; dy++) {
        int sr = sy + ((flags & TC_FLIP_Y) ? h - 1 - (dy - y) : dy - y);
        const uint8_t *brow = bits + (size_t)sr * (size_t)stride, *mrow = mask ? mask + (size_t)sr * (size_t)stride : NULL;
        uint8_t *drow = &fbp[dy * dstride], *dmask = maskp ? &maskp[dy * dstride] : NULL;
        unsigned pass = plain ? 0xFF : tc_dither_byte(dy);
        for (int bx = bx0; bx <= bx1; bx++) {
            unsigned valid = tc_edge_mask(x0, x1, bx) & pass;
            int X = bx * 8, s0 = flip_x ? sx + w - 1 - (X + 7 - x) : sx + (X - x);
            uint8_t b = tc_fetch8(brow, stride, s0), m = mrow ? tc_fetch8(mrow, stride, s0) : 0xFF;
            if (flip_x) { b = reverse8(b); m = reverse8(m); }
            unsigned ink = ink_on & b & m;
            unsigned paper = (paper_on & m & ~b) | (clear_on & ~m & 0xFF);
            unsigned touch = (ink | paper) & valid, paint = (color ? ink : paper) & touch;
            if (tc_on_gray()) { tc_gray_bits(X, dy, paint, touch & ~paint); continue; }
            if (plain) { drow[bx] = (uint8_t)((drow[bx] & ~touch) | paint); continue; }
            if (mode == TC_DRAW_XOR) drow[bx] ^= (uint8_t)paint;
            else if (mode == TC_DRAW_PAPER) drow[bx] &= (uint8_t)~touch;
            else drow[bx] = (uint8_t)((drow[bx] & ~touch) | paint);
            if (dmask) dmask[bx] |= (uint8_t)(mode == TC_DRAW_XOR ? paint : touch);
        }
    }
    return units;
}

void tc_blit_rows(const uint8_t *bits, const uint8_t *mask, int stride, int sx, int sy, int w, int h, int x, int y, int flags, int color) {
    tc_scale();
    tc_chip_acc.pixels += blit_rows_units(bits, mask, stride, sx, sy, w, h, x, y, flags, color);
}

void tc_blit_span(int y, int x0, int x1, int set) {
    tc_scale();
    x0 = imax(x0, tc.clip_x0); x1 = imin(x1, tc.clip_x1);
    if (x1 <= x0 || y < tc.clip_y0 || y >= tc.clip_y1) return;
    uint8_t *row = &tc.fbp[y * tc.stride], *mrow = tc.maskp ? &tc.maskp[y * tc.stride] : NULL;
    unsigned pass = tc.plain ? 0xFF : tc_dither_byte(y);
    for (int bx = x0 >> 3; bx <= (x1 - 1) >> 3; bx++) {
        uint8_t m = (uint8_t)(tc_edge_mask(x0, x1, bx) & pass);
        if (tc_on_gray()) { tc_gray_bits(bx * 8, y, set ? m : 0, set ? 0 : m); continue; }
        if (tc.drawmode == TC_DRAW_XOR) { if (set) row[bx] ^= m; else m = 0; }
        else row[bx] = set && tc.drawmode == TC_DRAW_INK ? (uint8_t)(row[bx] | m) : (uint8_t)(row[bx] & ~m);
        if (mrow) mrow[bx] |= m;
    }
}

/* Flip the source first, then rotate the flipped image clockwise by rot*90 degrees. */
void tc_blit(const tc_sprite *s, int x, int y, int flags) {
    TC_OUTLINE_RING(tc_blit(s, x, y, flags));
    int w = s->w, h = s->h, rot = (flags & TC_ROT_MASK) >> TC_ROT_SHIFT;
    int ow = (rot & 1) ? h : w, oh = (rot & 1) ? w : h;
    tc_scale();
    if (!rot) {
        int f = (flags & (TC_FLIP_X | TC_FLIP_Y)) | TC_BLIT_SKIP_CLEAR | (flags & TC_OPAQUE ? 0 : TC_BLIT_SKIP_PAPER);
        tc_blit_rows(s->bits, s->mask, (w + 7) >> 3, 0, 0, w, h, x - tc.cam_x, y - tc.cam_y, f, tc.color);
        return;
    }
    count_visited(x - tc.cam_x, y - tc.cam_y, ow, oh);
    for (int dy = 0; dy < oh; dy++) {
        for (int dx = 0; dx < ow; dx++) {
            int fx, fy;
            switch (rot) {
            case 1: fx = dy; fy = h - 1 - dx; break;
            case 2: fx = w - 1 - dx; fy = h - 1 - dy; break;
            default: fx = w - 1 - dy; fy = dx; break;
            }
            int sx = (flags & TC_FLIP_X) ? w - 1 - fx : fx;
            int sy = (flags & TC_FLIP_Y) ? h - 1 - fy : fy;
            if (s->mask && !bit_at(s->mask, w, sx, sy)) continue;
            int on = bit_at(s->bits, w, sx, sy);
            if (on) tc_put_screen(x + dx - tc.cam_x, y + dy - tc.cam_y, tc.color);
            else if (flags & TC_OPAQUE) tc_put_screen(x + dx - tc.cam_x, y + dy - tc.cam_y, !tc.color);
        }
    }
}

#include "gray.inc"
#include "pic.inc"
