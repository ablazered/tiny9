/* Baseline JPEG, luma only. Progressive and arithmetic files are refused. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "imgio.h"

typedef struct { int mincode[17], maxcode[17], valptr[17]; uint8_t val[256]; int set; } Huff;
typedef struct { const uint8_t *d; size_t n, p; unsigned acc; int cnt; } Bits;
static const uint8_t ZZ[64] = {0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};

static int bit(Bits *b) {
    if (!b->cnt) {
        unsigned c = b->p < b->n ? b->d[b->p] : 0;
        if (c == 0xFF) { if (b->p + 1 < b->n && b->d[b->p + 1] == 0) b->p += 2; else c = 0; }
        else b->p++;
        b->acc = c; b->cnt = 8;
    }
    return (int)(b->acc >> --b->cnt) & 1;
}
static int receive(Bits *b, int s) { int v = 0; while (s--) v = v << 1 | bit(b); return v; }
static int extend(int v, int s) { return v < (1 << (s - 1)) ? v - (1 << s) + 1 : v; }
static int huff(Bits *b, const Huff *h) {
    int code = bit(b), l = 1;
    while (l <= 16 && (h->maxcode[l] < 0 || code > h->maxcode[l])) { code = code << 1 | bit(b); l++; }
    return l > 16 ? -1 : h->val[(h->valptr[l] + code - h->mincode[l]) & 255];
}
static void make_huff(Huff *h, const uint8_t counts[16], const uint8_t *vals, int n) {
    int code = 0, k = 0;
    memcpy(h->val, vals, (size_t)n);
    for (int l = 1; l <= 16; l++) {
        h->valptr[l] = k; h->mincode[l] = code; code += counts[l - 1]; k += counts[l - 1];
        h->maxcode[l] = counts[l - 1] ? code - 1 : -1; code <<= 1;
    }
    h->set = 1;
}
static void idct(const int *in, uint8_t *out, int stride) {
    static float cs[8][8]; static int ready;
    if (!ready) { for (int x = 0; x < 8; x++) for (int u = 0; u < 8; u++) cs[x][u] = (u ? 1.0f : 0.70710678f) * cosf((float)(2 * x + 1) * (float)u * 3.14159265f / 16.0f) / 2.0f; ready = 1; }
    float t[64];
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) { float s = 0; for (int u = 0; u < 8; u++) s += cs[x][u] * (float)in[y * 8 + u]; t[y * 8 + x] = s; }
    for (int x = 0; x < 8; x++) for (int y = 0; y < 8; y++) {
        float s = 128.0f; for (int v = 0; v < 8; v++) s += cs[y][v] * t[v * 8 + x];
        out[y * stride + x] = (uint8_t)(s < 0 ? 0 : s > 255 ? 255 : (int)(s + 0.5f));
    }
}
typedef struct { int id, h, v, tq, td, ta, pred; } Comp;

#define FAIL(...) do { snprintf(err, errn, __VA_ARGS__); goto fail; } while (0)
int jpeg_read_gray(const uint8_t *d, size_t n, Pic *pic, char *err, size_t errn) {
    Huff dc[4] = {0}, ac[4] = {0}; int q[4][64] = {{0}}, ri = 0, w = 0, h = 0, nc = 0, hmax = 1, vmax = 1;
    Comp c[4] = {0}; uint8_t *yp = NULL; size_t pos = 2;
    if (n < 4 || d[0] != 0xFF || d[1] != 0xD8) FAIL("not a JPEG file");
    while (pos + 4 <= n) {
        if (d[pos] != 0xFF) { pos++; continue; }
        int m = d[pos + 1]; size_t len = (size_t)d[pos + 2] << 8 | d[pos + 3];
        if (m == 0xFF || m == 0x01 || (m >= 0xD0 && m <= 0xD8)) { pos += (m == 0xFF) ? 1 : 2; continue; }
        if (pos + 2 + len > n) FAIL("the JPEG is cut off");
        const uint8_t *s = d + pos + 4; size_t sl = len - 2;
        if (m == 0xC2 || m == 0xC6 || m == 0xCA) FAIL("progressive JPEG: save it as a baseline JPEG or PNG (any image editor, or tools/img2sheet.py with Pillow)");
        if (m == 0xC3 || (m >= 0xC5 && m <= 0xCF && m != 0xC8 && m != 0xCC)) FAIL("this kind of JPEG is not supported: save it as PNG");
        if (m == 0xDB) {
            for (size_t i = 0; i + 65 <= sl && s[i] >> 4 == 0 && (s[i] & 15) < 4; i += 65) for (int k = 0; k < 64; k++) q[s[i] & 15][k] = s[i + 1 + (size_t)k];
        } else if (m == 0xDD && sl >= 2) ri = s[0] << 8 | s[1];
        else if (m == 0xC4) {
            for (size_t i = 0; i + 17 <= sl;) {
            int cnt = 0, tc = s[i] >> 4, th = s[i] & 15;
            for (int k = 0; k < 16; k++) cnt += s[i + 1 + (size_t)k];
            if (th > 3 || cnt > 256 || i + 17 + (size_t)cnt > sl) FAIL("the JPEG Huffman table is damaged");
            make_huff(tc ? &ac[th] : &dc[th], s + i + 1, s + i + 17, cnt); i += 17 + (size_t)cnt;
            }
        } else if (m == 0xC0 || m == 0xC1) {
            if (sl < 6 || s[0] != 8) FAIL("only 8-bit JPEG is supported");
            h = s[1] << 8 | s[2]; w = s[3] << 8 | s[4]; nc = s[5];
            if (w < 1 || h < 1 || (nc != 1 && nc != 3) || sl < 6 + 3 * (size_t)nc) FAIL("the JPEG header is not valid or has an unsupported channel layout");
            for (int i = 0; i < nc; i++) { c[i].id = s[6 + 3 * i]; c[i].h = s[7 + 3 * i] >> 4; c[i].v = s[7 + 3 * i] & 15; c[i].tq = s[8 + 3 * i] & 3; if (c[i].h < 1 || c[i].h > 4 || c[i].v < 1 || c[i].v > 4) FAIL("bad JPEG sampling"); }
        } else if (m == 0xDA) {
            if (!w || sl < 1 || s[0] != nc) FAIL("this JPEG has several scans: save it as PNG or a baseline JPEG");
            for (int i = 0; i < nc; i++) { c[i].td = s[2 + 2 * i] >> 4 & 3; c[i].ta = s[2 + 2 * i] & 3; }
            pos += 2 + len; break;
        }
        pos += 2 + len;
    }
    if (!w || pos >= n) FAIL("no picture in the JPEG");
    if (nc == 1) c[0].h = c[0].v = 1;
    for (int i = 0; i < nc; i++) { hmax = c[i].h > hmax ? c[i].h : hmax; vmax = c[i].v > vmax ? c[i].v : vmax; }
    int mx = (w + 8 * hmax - 1) / (8 * hmax), my = (h + 8 * vmax - 1) / (8 * vmax), yw = mx * c[0].h * 8, yh = my * c[0].v * 8;
    yp = malloc((size_t)yw * (size_t)yh);
    if (!yp) FAIL("out of memory");
    Bits b = {d, n, pos, 0, 0};
    for (int my_ = 0; my_ < my; my_++) for (int mx_ = 0; mx_ < mx; mx_++) {
        if (ri && (my_ * mx + mx_) && (my_ * mx + mx_) % ri == 0) {
            while (b.p + 1 < n && !(d[b.p] == 0xFF && d[b.p + 1] >= 0xD0 && d[b.p + 1] <= 0xD7)) b.p++;
            b.p += 2; b.cnt = 0; for (int i = 0; i < nc; i++) c[i].pred = 0;
        }
        for (int i = 0; i < nc; i++) for (int vy = 0; vy < c[i].v; vy++) for (int hx = 0; hx < c[i].h; hx++) {
            int blk[64] = {0}, t = huff(&b, &dc[c[i].td]), k = 1;
            if (t < 0 || t > 11) FAIL("the JPEG data is damaged");
            c[i].pred += t ? extend(receive(&b, t), t) : 0; blk[0] = c[i].pred * q[c[i].tq][0];
            while (k < 64) {
                int rs = huff(&b, &ac[c[i].ta]);
                if (rs < 0) FAIL("the JPEG data is damaged");
                int r = rs >> 4, sz = rs & 15;
                if (!sz) { if (r == 15) { k += 16; continue; } break; }
                k += r; if (k > 63) break;
                blk[ZZ[k]] = extend(receive(&b, sz), sz) * q[c[i].tq][k]; k++;
            }
            if (i == 0) idct(blk, yp + (size_t)(my_ * c[0].v + vy) * 8 * (size_t)yw + (size_t)(mx_ * c[0].h + hx) * 8, yw);
        }
    }
    pic->w = w; pic->h = h; pic->gray = malloc((size_t)w * (size_t)h); pic->alpha = malloc((size_t)w * (size_t)h);
    if (!pic->gray || !pic->alpha) FAIL("out of memory");
    memset(pic->alpha, 255, (size_t)w * (size_t)h);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) pic->gray[(size_t)y * (size_t)w + (size_t)x] = yp[(size_t)(y * c[0].v / vmax) * (size_t)yw + (size_t)(x * c[0].h / hmax)];
    free(yp);
    return 0;
fail:
    free(yp); pic_free(pic);
    return -1;
}
