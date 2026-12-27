/* Gray to 1 bit uses threshold, ordered (Bayer), Floyd-Steinberg, or outline (FS with dark pixels kept solid). */
#include <stdlib.h>
#include <string.h>
#include "i2s_int.h"

static int bayer(int x, int y, int n) {
    static const int t[2][2] = {{0, 2}, {3, 1}};
    if (n == 1) return 0;
    int h = n / 2;
    return 4 * bayer(x % h, y % h, h) + t[y >= h][x >= h];
}
static void floyd(const I2sCanvas *cv, I2sRect r, uint8_t *ink) {
    int *err = calloc((size_t)(r.w + 2) * 2, sizeof(int)), *cur = err, *nxt = err + r.w + 2;
    if (!err) return;
    for (int y = 0; y < r.h; y++) {
        memset(nxt, 0, sizeof(int) * (size_t)(r.w + 2));
        for (int x = 0; x < r.w; x++) {
            size_t at = (size_t)(r.y + y) * (size_t)cv->w + (size_t)(r.x + x);
            if (cv->a[at] < 128) { ink[at] = 0; continue; }
            int v = cv->g[at] + cur[x + 1] / 16, q = v < 128 ? 0 : 255, e = v - q;
            ink[at] = (uint8_t)(q == 0);
            cur[x + 2] += e * 7; nxt[x] += e * 3; nxt[x + 1] += e * 5; nxt[x + 2] += e;
        }
        int *t = cur; cur = nxt; nxt = t;
    }
    free(err);
}
void i2s_dither(const I2sCanvas *cv, I2sRect r, const I2sOpts *o, int solid, uint8_t *ink) {
    int m = o->method;
    if (m == I2S_FS || m == I2S_OUTLINE) floyd(cv, r, ink);
    for (int y = 0; y < r.h; y++)
        for (int x = 0; x < r.w; x++) {
            size_t at = (size_t)(r.y + y) * (size_t)cv->w + (size_t)(r.x + x);
            int g = cv->g[at];
            if (m == I2S_THRESH) ink[at] = (uint8_t)(g < o->threshold);
            else if (m == I2S_BAYER) ink[at] = (uint8_t)(g * o->bayer * o->bayer * 2 < (2 * bayer(x % o->bayer, y % o->bayer, o->bayer) + 1) * 256);
            if (cv->a[at] >= 128 && g < solid) ink[at] = 1;
            if (cv->a[at] < 128) ink[at] = 0;
        }
}
void i2s_flood_white(const I2sCanvas *cv, uint8_t *mask) {
    size_t n = (size_t)cv->w * (size_t)cv->h;
    int *stack = malloc(sizeof(int) * n), top = 0;
    memset(mask, 1, n);
    if (!stack) return;
#define TRY(at) do { int a_ = (at); if (mask[a_] && (cv->g[a_] >= 225 || cv->a[a_] < 128)) { mask[a_] = 0; stack[top++] = a_; } } while (0)   /* Each pixel is pushed at most once, so a stack of n entries is enough. */
    for (int x = 0; x < cv->w; x++) { TRY(x); TRY((cv->h - 1) * cv->w + x); }
    for (int y = 0; y < cv->h; y++) { TRY(y * cv->w); TRY(y * cv->w + cv->w - 1); }
    while (top) {
        int at = stack[--top], x = at % cv->w, y = at / cv->w;
        if (x > 0) TRY(at - 1);
        if (x + 1 < cv->w) TRY(at + 1);
        if (y > 0) TRY(at - cv->w);
        if (y + 1 < cv->h) TRY(at + cv->w);
    }
#undef TRY
    free(stack);
}
