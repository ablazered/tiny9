#ifndef TC_TERRAIN_RUN_H
#define TC_TERRAIN_RUN_H
#include "cols_inl.h"
#include "col_px.h"
#include "gfx_cost.h"
#include "terrain_view.h"

static uint8_t bay[16][4];                         /* Bayer mask of the 4 pattern columns per haze level 0..15 and row phase. Column c is bit 3 - c. */
static __attribute__((noinline)) void bay_prepare(void) {
    static int done;
    if (done) return;
    done = 1;
    for (int h = 0; h < 16; h++) for (int j = 0; j < 4; j++) { unsigned m = 0; for (int cx = 0; cx < 4; cx++) m |= (unsigned)(tc_bayer4[j][cx] < h) << (3 - cx); bay[h][j] = (uint8_t)m; }
}

/* code = pat | haze << 16. Haze 16 means no haze, 0 means all paper. aligned selects the byte path. */
static void write_run(const view *v, int X, int cw, int aligned, int y0, int y1, uint32_t code) {
    if (y1 <= y0) return;
    const uint16_t pat = (uint16_t)code;
    const int haze = (int)(code >> 16);
    const uint32_t rows = (uint32_t)(y1 - y0 + TC_COST_COL_RUN_ROWS) * TC_COST_COL_ROW;
    const uint32_t rows_aligned = rows + (uint32_t)(y1 - y0) * (uint32_t)cw * TC_COST_COL_ROW_COLUMN;
    if (aligned) {
        const uint8_t mask = (uint8_t)(((1u << cw) - 1u) << (8 - cw - (X & 7)));
        uint8_t px[4];
        for (int j = 0; j < 4; j++) { unsigned nib = (~(unsigned)pat >> (12 - 4 * j)) & 15u; if (haze < 16) nib &= bay[haze][j]; px[j] = (uint8_t)((nib * 0x11u) & mask); }
        tc_col_block_raw(X, y0, y1, mask, px);
        *v->units += rows_aligned;
        return;
    }
    for (int i = 0; i < cw && X + i < v->x1; i++) { tc_col_run_raw(X + i, y0, y1, tc_col_ink(pat, X + i, haze)); *v->units += rows; }
}
#endif
