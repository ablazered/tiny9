#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "i2s_int.h"

static float covered(int i, float s0, float s1) { float a = s0 > (float)i ? s0 : (float)i, b = s1 < (float)(i + 1) ? s1 : (float)(i + 1); return b > a ? b - a : 0.0f; }

void i2s_render(I2sCanvas *cv, I2sRect dst, const uint8_t *gray, const uint8_t *alpha, int stride, I2sRect src) {
    float kx = (float)src.w / (float)dst.w, ky = (float)src.h / (float)dst.h;
    float *tg = malloc(sizeof(float) * (size_t)dst.w * (size_t)src.h * 2), *ta = tg + (size_t)dst.w * (size_t)src.h;
    if (!tg) return;
    for (int y = 0; y < src.h; y++) {
        const uint8_t *g = gray + (size_t)(src.y + y) * (size_t)stride + (size_t)src.x, *a = alpha ? alpha + (size_t)(src.y + y) * (size_t)stride + (size_t)src.x : NULL;
        for (int x = 0; x < dst.w; x++) {
            float s0 = (float)x * kx, s1 = s0 + kx, sg = 0, sa = 0;
            for (int i = (int)s0; i < src.w && (float)i < s1; i++) {
                float wgt = covered(i, s0, s1) / kx, av = a ? (float)a[i] : 255.0f;
                sg += wgt * (float)g[i] * av; sa += wgt * av;
            }
            tg[(size_t)y * (size_t)dst.w + (size_t)x] = sg; ta[(size_t)y * (size_t)dst.w + (size_t)x] = sa;
        }
    }
    for (int y = 0; y < dst.h; y++) {
        float s0 = (float)y * ky, s1 = s0 + ky;
        for (int x = 0; x < dst.w; x++) {
            float sg = 0, sa = 0;
            for (int j = (int)s0; j < src.h && (float)j < s1; j++) {
                float wgt = covered(j, s0, s1) / ky;
                sg += wgt * tg[(size_t)j * (size_t)dst.w + (size_t)x]; sa += wgt * ta[(size_t)j * (size_t)dst.w + (size_t)x];
            }
            float alpha_out = sa > 255.0f ? 255.0f : sa;
            float gray_out = sa > 0.5f ? sg / sa : 255.0f;
            float v = gray_out * (alpha_out / 255.0f) + 255.0f * (1.0f - alpha_out / 255.0f);
            size_t at = (size_t)(dst.y + y) * (size_t)cv->w + (size_t)(dst.x + x);
            cv->g[at] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v + 0.5f);
            cv->a[at] = (uint8_t)(alpha_out + 0.5f);
        }
    }
    free(tg);
}

static void autolevel(const I2sCanvas *cv, int cut10, uint8_t lut[256]) {
    long hist[256] = {0}, n = 0;
    for (size_t i = 0; i < (size_t)cv->w * (size_t)cv->h; i++) if (cv->a[i] >= 128) { hist[cv->g[i]]++; n++; }
    long skip = n * cut10 / 1000, acc = 0;
    int lo = 0, hi = 255;
    for (lo = 0; lo < 255; lo++) { acc += hist[lo]; if (acc > skip) break; }
    for (acc = 0, hi = 255; hi > 0; hi--) { acc += hist[hi]; if (acc > skip) break; }
    if (hi <= lo) return;
    for (int v = 0; v < 256; v++) { int t = (v - lo) * 255 / (hi - lo); lut[v] = (uint8_t)(t < 0 ? 0 : t > 255 ? 255 : t); }
}
void i2s_tone(I2sCanvas *cv, const I2sOpts *o) {
    uint8_t al[256], lut[256];
    for (int v = 0; v < 256; v++) al[v] = (uint8_t)v;
    if (o->autolevel > 0) autolevel(cv, o->autolevel, al);
    for (int v = 0; v < 256; v++) {
        float t = (float)(al[v] - 128) * (float)o->contrast / 100.0f + 128.0f + (float)o->bias;
        t = t < 0 ? 0 : t > 255 ? 255 : t;
        if (o->gamma != 100) t = 255.0f * powf(t / 255.0f, 100.0f / (float)o->gamma);
        int r = (int)(t + 0.5f);
        lut[v] = (uint8_t)(r < 0 ? 0 : r > 255 ? 255 : r);
    }
    for (size_t i = 0; i < (size_t)cv->w * (size_t)cv->h; i++) cv->g[i] = lut[cv->g[i]];
}
void i2s_sharpen(I2sCanvas *cv, I2sRect r, int pct) {
    if (pct <= 0) return;
    uint8_t *src = malloc((size_t)r.w * (size_t)r.h);
    if (!src) return;
    for (int y = 0; y < r.h; y++) memcpy(src + (size_t)y * (size_t)r.w, cv->g + (size_t)(r.y + y) * (size_t)cv->w + (size_t)r.x, (size_t)r.w);
    for (int y = 0; y < r.h; y++)
        for (int x = 0; x < r.w; x++) {
            int sum = 0;
            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++) {
                    int xx = x + dx < 0 ? 0 : x + dx >= r.w ? r.w - 1 : x + dx, yy = y + dy < 0 ? 0 : y + dy >= r.h ? r.h - 1 : y + dy;
                    sum += src[(size_t)yy * (size_t)r.w + (size_t)xx] * (4 >> ((dx != 0) + (dy != 0)));
                }
            int g = src[(size_t)y * (size_t)r.w + (size_t)x], d = g - sum / 16;
            if (d > 2 || d < -2) { g += d * pct / 100; g = g < 0 ? 0 : g > 255 ? 255 : g; }
            cv->g[(size_t)(r.y + y) * (size_t)cv->w + (size_t)(r.x + x)] = (uint8_t)g;
        }
    free(src);
}
