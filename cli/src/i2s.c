#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "i2s_int.h"

void i2s_defaults(I2sOpts *o) {
    memset(o, 0, sizeof *o);
    o->fit = I2S_FIT_CONTAIN; o->method = I2S_FS; o->bayer = 4; o->contrast = 100; o->gamma = 100; o->autolevel = 10;
    o->sharpen = -1; o->solid = -1; o->threshold = 128; o->transparent = I2S_T_AUTO;
}
void i2s_free(I2sOut *out) { free(out->data); free(out->pix); memset(out, 0, sizeof *out); }

#define FAIL(...) do { snprintf(err, errn, __VA_ARGS__); return -1; } while (0)
static int rnd(float v) { return (int)(v + 0.5f); }

static void place(int fit, int cw, int ch, I2sRect *src, I2sRect *dst) {
    *dst = (I2sRect){0, 0, cw, ch};
    if (fit == I2S_FIT_STRETCH) return;
    float sc = (float)cw / (float)src->w, sy = (float)ch / (float)src->h;
    if (fit == I2S_FIT_CONTAIN) {
        float s = sc < sy ? sc : sy;
        dst->w = rnd((float)src->w * s) < 1 ? 1 : rnd((float)src->w * s); dst->h = rnd((float)src->h * s) < 1 ? 1 : rnd((float)src->h * s);
        if (dst->w > cw) dst->w = cw;
        if (dst->h > ch) dst->h = ch;
        dst->x = (cw - dst->w) / 2; dst->y = (ch - dst->h) / 2;
    } else {
        float s = sc > sy ? sc : sy;
        int nw = rnd((float)cw / s), nh = rnd((float)ch / s);
        nw = nw < 1 ? 1 : nw > src->w ? src->w : nw; nh = nh < 1 ? 1 : nh > src->h ? src->h : nh;
        src->x += (src->w - nw) / 2; src->y += (src->h - nh) / 2; src->w = nw; src->h = nh;
    }
}
static int canvas_size(const I2sOpts *o, int sw, int sh, int *w, int *h) {
    int ow = o->out_w, oh = o->out_h;
    if (!ow && !oh) { float s = 400.0f / (float)sw < 240.0f / (float)sh ? 400.0f / (float)sw : 240.0f / (float)sh; ow = rnd((float)sw * s); oh = rnd((float)sh * s); }
    else if (!oh) oh = rnd((float)sh * (float)ow / (float)sw);
    else if (!ow) ow = rnd((float)sw * (float)oh / (float)sh);
    *w = ow < 1 ? 1 : ow; *h = oh < 1 ? 1 : oh;
    return 0;
}

static void pack_planes(const uint8_t *ink, const uint8_t *mask, int w, int h, int planes, uint8_t *out) {
    size_t stride = (size_t)(w + 7) / 8, plane = stride * (size_t)h;
    memset(out, 0, plane * (size_t)planes);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            size_t at = (size_t)y * (size_t)w + (size_t)x, bit = (size_t)y * stride + (size_t)(x >> 3);
            if (ink[at]) out[bit] |= (uint8_t)(0x80 >> (x & 7));
            if (planes == 2 && mask[at]) out[plane + bit] |= (uint8_t)(0x80 >> (x & 7));
        }
}

int i2s_convert(const uint8_t *gray, const uint8_t *alpha, int w, int h, const I2sOpts *o, I2sOut *out, char *err, size_t errn) {
    memset(out, 0, sizeof *out);
    if (w < 1 || h < 1 || !gray) FAIL("empty picture");
    if (o->bayer != 2 && o->bayer != 4 && o->bayer != 8) FAIL("bayer matrix side must be 2, 4 or 8");
    if (o->contrast < 1 || o->gamma < 1) FAIL("contrast and gamma must be positive percents");
    I2sRect crop = {o->crop[0], o->crop[1], o->crop[2] ? o->crop[2] : w - o->crop[0], o->crop[3] ? o->crop[3] : h - o->crop[1]};
    if (crop.x < 0 || crop.y < 0 || crop.w < 1 || crop.h < 1 || crop.x + crop.w > w || crop.y + crop.h > h) FAIL("crop %d,%d,%d,%d is outside the %dx%d picture", crop.x, crop.y, crop.w, crop.h, w, h);
    int gc = o->grid_c > 1 ? o->grid_c : 1, gr = o->grid_r > 1 ? o->grid_r : 1, tw = o->tile_w, th = o->tile_h, cw, ch, W, H;
    if (gc * gr > 1) {
        if (gc > crop.w || gr > crop.h) FAIL("grid %dx%d has more cells than the picture has pixels", gc, gr);
        cw = tw ? tw : o->out_w / gc; ch = th ? th : o->out_h / gr;
        if (cw < 1 || ch < 1) FAIL("a grid needs a tile size or a sheet size");
        tw = cw; th = ch; W = gc * cw; H = gr * ch;
    } else {
        canvas_size(o, crop.w, crop.h, &W, &H);
        if (tw && W % tw) W += tw - W % tw;
        if (th && H % th) H += th - H % th;
        cw = W; ch = H; if (!tw) tw = 8; if (!th) th = 8;
    }
    if (W > I2S_MAX_SIDE || H > I2S_MAX_SIDE || (long)W * H > I2S_MAX_PIXELS) FAIL("%dx%d is more than a sheet can hold (4096 per side, 1048576 pixels)", W, H);
    int mode = o->transparent;
    if (mode == I2S_T_AUTO) {
        mode = I2S_T_NONE;
        for (int y = 0; alpha && y < crop.h && mode == I2S_T_NONE; y++) for (int x = 0; x < crop.w; x++) if (alpha[(size_t)(crop.y + y) * (size_t)w + (size_t)(crop.x + x)] < 255) { mode = I2S_T_ALPHA; break; }
    }
    size_t n = (size_t)W * (size_t)H;
    I2sCanvas cv = {W, H, malloc(n), malloc(n)};
    uint8_t *ink = calloc(n, 1), *mask = malloc(n);
    if (!cv.g || !cv.a || !ink || !mask) { free(cv.g); free(cv.a); free(ink); free(mask); FAIL("out of memory"); }
    memset(cv.g, 255, n); memset(cv.a, 0, n);
    I2sRect rects[64 * 64]; int nr = gc * gr;
    if (nr > 64 * 64) { free(cv.g); free(cv.a); free(ink); free(mask); FAIL("a grid has at most 4096 cells"); }
    for (int j = 0; j < gr; j++)
        for (int i = 0; i < gc; i++) {
            I2sRect src = {crop.x + i * crop.w / gc, crop.y + j * crop.h / gr, 0, 0}, dst;
            src.w = crop.x + (i + 1) * crop.w / gc - src.x; src.h = crop.y + (j + 1) * crop.h / gr - src.y;
            place(o->fit, cw, ch, &src, &dst);
            dst.x += i * cw; dst.y += j * ch;
            i2s_render(&cv, dst, gray, alpha, w, src);
            rects[j * gc + i] = (I2sRect){i * cw, j * ch, cw, ch};
        }
    i2s_tone(&cv, o);
    if (mode == I2S_T_NONE || mode == I2S_T_PAPER) memset(cv.a, 255, n);
    if (mode == I2S_T_WHITE) i2s_flood_white(&cv, mask);
    if (o->invert) for (size_t i = 0; i < n; i++) cv.g[i] = (uint8_t)(255 - cv.g[i]);
    int sharpen = o->sharpen >= 0 ? o->sharpen : o->method == I2S_OUTLINE ? 120 : 0, solid = o->solid >= 0 ? o->solid : o->method == I2S_OUTLINE ? 70 : 0;
    for (int k = 0; k < nr; k++) { i2s_sharpen(&cv, rects[k], sharpen); i2s_dither(&cv, rects[k], o, solid, ink); }
    int planes = mode == I2S_T_PAPER ? 1 : 2;
    for (size_t i = 0; i < n; i++) {
        mask[i] = (uint8_t)(mode == I2S_T_NONE ? 1 : mode == I2S_T_ALPHA ? cv.a[i] >= 128 : mode == I2S_T_PAPER ? ink[i] : mask[i]);
        ink[i] &= mask[i];
    }
    size_t plane = (size_t)((W + 7) / 8) * (size_t)H;
    out->data = malloc(plane * (size_t)planes); out->pix = malloc(n);
    if (!out->data || !out->pix) { i2s_free(out); free(cv.g); free(cv.a); free(ink); free(mask); FAIL("out of memory"); }
    pack_planes(ink, mask, W, H, planes, out->data);
    for (size_t i = 0; i < n; i++) { out->pix[i] = (uint8_t)(ink[i] ? 2 : mask[i] ? 1 : 0); out->ink += ink[i]; out->clear += !mask[i]; }
    out->w = W; out->h = H; out->tw = tw; out->th = th; out->planes = planes; out->len = plane * (size_t)planes; out->tiles = (W / tw) * (H / th);
    free(cv.g); free(cv.a); free(ink); free(mask);
    return 0;
}
