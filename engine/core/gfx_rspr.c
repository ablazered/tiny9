/* Nearest neighbor by inverse mapping. Q16 integer math after the sine and cosine gives the same result on every target. */
#include <math.h>
#include "tc.h"
#include "tc_state.h"
#include "blit.h"
#include "gfx_cost.h"

/* angle is in 1/65536 turn, counterclockwise on the screen. The returned cos and sin are in Q16. */
static void turn(int angle, int64_t *c, int64_t *s) {
    int a = angle & 0xFFFF;
    if (!(a & 0x3FFF)) {
        static const int64_t Q[4][2] = {{65536, 0}, {0, 65536}, {-65536, 0}, {0, -65536}};
        *c = Q[a >> 14][0]; *s = Q[a >> 14][1];
        return;
    }
    double t = (double)a * (6.283185307179586 / 65536.0);
    *c = (int64_t)lround(cos(t) * 65536.0);
    *s = (int64_t)lround(sin(t) * 65536.0);
}

static int64_t abs64(int64_t v) { return v < 0 ? -v : v; }

/* (cx, cy) is the picture center for an even size and the center of the middle pixel for an odd size. */
void tc_rspr(const tc_image *im, int cx, int cy, int angle, int sx, int sy, int skip, int color) {
    if (!sx || !sy || im->w < 1 || im->h < 1) return;
    tc_scale();
    TC_OUTLINE_RING(tc_rspr(im, cx, cy, angle, sx, sy, skip, color));
    int64_t C, S;
    turn(angle, &C, &S);
    int64_t isx = ((int64_t)256 << 16) / sx, isy = ((int64_t)256 << 16) / sy;
    int64_t hw = abs64((int64_t)sx) * im->w, hh = abs64((int64_t)sy) * im->h;
    int64_t ex = (abs64(C) * hw + abs64(S) * hh) * 128 >> 16, ey = (abs64(S) * hw + abs64(C) * hh) * 128 >> 16;
    int X0 = cx - tc.cam_x, Y0 = cy - tc.cam_y;
    int64_t bx0 = X0 + (-ex >> 16) - 1, bx1 = X0 + (ex >> 16) + 2, by0 = Y0 + (-ey >> 16) - 1, by1 = Y0 + (ey >> 16) + 2;
    int xa = bx0 < tc.clip_x0 ? tc.clip_x0 : (int)bx0, xb = bx1 > tc.clip_x1 ? tc.clip_x1 : (int)bx1;
    int ya = by0 < tc.clip_y0 ? tc.clip_y0 : (int)by0, yb = by1 > tc.clip_y1 ? tc.clip_y1 : (int)by1;
    tc_chip_acc.pixels += TC_COST_RSPR_CALL;
    if (xa >= xb || ya >= yb) return;
    tc_chip_acc.pixels += (uint32_t)(xb - xa) * (uint32_t)(yb - ya) * (1 + TC_COST_RSPR_PIXEL);
    int64_t du = (C * isx) >> 16, dv = (S * isy) >> 16;
    int64_t px = (im->w & 1) ? 0 : 32768, py = (im->h & 1) ? 0 : 32768;
    for (int Y = ya; Y < yb; Y++) {
        int64_t rx = (int64_t)(xa - X0) * 65536 + px, ry = (int64_t)(Y - Y0) * 65536 + py;
        int64_t u = (((rx * C - ry * S) >> 16) * isx >> 16) + ((int64_t)im->w << 15);
        int64_t v = (((rx * S + ry * C) >> 16) * isy >> 16) + ((int64_t)im->h << 15);
        for (int X = xa; X < xb; X++, u += du, v += dv) {
            int64_t iu = u >> 16, iv = v >> 16;
            if (iu < 0 || iu >= im->w || iv < 0 || iv >= im->h) continue;
            int bx = im->x + (int)iu, by = im->y + (int)iv;
            size_t k = (size_t)by * (size_t)im->stride + (size_t)(bx >> 3);
            int sh = 7 - (bx & 7), solid = !im->mask || ((im->mask[k] >> sh) & 1), on = solid && ((im->bits[k] >> sh) & 1);
            if (on ? skip & TC_BLIT_SKIP_INK : solid ? skip & TC_BLIT_SKIP_PAPER : skip & TC_BLIT_SKIP_CLEAR) continue;
            tc_put_screen(X, Y, on ? color : !color);
        }
    }
}
