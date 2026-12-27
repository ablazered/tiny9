/* Box movement against solid map cells (mapmove). Oneway cells block only downward movement. Without map_wrap, off-map cells are not solid. */
#include <string.h>
#include "sheet.h"
#include "tc.h"
#include "algo.h"
#include "gfx_cost.h"

typedef struct { const tc_sheet *s; int bit, oneway; uint32_t looked; } probe;

static int solid(void *ctx, int64_t cx, int64_t cy, int vertical, int dir) {
    probe *const p = ctx;
    p->looked++;
    const int n = tc_map_get((int)cx, (int)cy) & tc_map_mask(), f = n && n < p->s->ntiles ? p->s->flags[n] : 0;
    if (p->oneway >= 0 && (f >> p->oneway & 1)) return vertical && dir > 0;
    return f >> p->bit & 1;
}

void tc_map_move(const float in[6], int bit, int oneway, float out[4]) {
    probe p = {tc_sheet_current(), bit & 7, oneway > 7 ? -1 : oneway, 0};
    float v[6];
    tc_slide_grid g = {0, 0, 1, 1, tc_map_wrap(), 0};
    memcpy(v, in, sizeof v);
    int mw, mh;
    tc_map_dims(&mw, &mh);
    g.w = mw; g.h = mh;
    if (p.s) { g.cw = p.s->tw; g.ch = p.s->th; } else v[2] = 0;
    tc_move_box(&p, solid, &g, v, out);
    tc_chip_acc.pixels += TC_COST_MAPMOVE_CALL + TC_COST_MAPMOVE_CELL * p.looked;
}
