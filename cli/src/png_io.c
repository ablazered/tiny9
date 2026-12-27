/* PNG I/O for `tiny9 image`: a gray and alpha reader (non-interlaced files only) and an 8-bit gray preview writer. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tinyk.h"
#include "cart.h"
#include "imgio.h"

#define FAIL(...) do { snprintf(err, errn, __VA_ARGS__); goto fail; } while (0)
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static int paeth(int a, int b, int c) { int p = a + b - c, pa = abs(p - a), pb = abs(p - b), pc = abs(p - c); return pa <= pb && pa <= pc ? a : pb <= pc ? b : c; }

int png_read_gray(const uint8_t *d, size_t n, Pic *pic, char *err, size_t errn) {
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
    uint8_t *idat = NULL, *raw = NULL, plte[768] = {0}, trns[256]; size_t idat_n = 0, pos = 8; int w = 0, h = 0, depth = 0, ctype = 0, ntrns = 0, have_ihdr = 0;
    memset(trns, 255, sizeof trns);
    if (n < 8 || memcmp(d, sig, 8)) FAIL("not a PNG file");
    while (pos + 12 <= n) {
        uint32_t len = be32(d + pos); const uint8_t *tag = d + pos + 4, *body = d + pos + 8;
        if (pos + 12 + (size_t)len > n) FAIL("the PNG is cut off");
        if (!memcmp(tag, "IHDR", 4) && len >= 13) {
            w = (int)be32(body); h = (int)be32(body + 4); depth = body[8]; ctype = body[9]; have_ihdr = 1;
            if (body[12]) FAIL("interlaced PNG: save it again without interlacing (any image editor, or tools/img2sheet.py with Pillow)");
        } else if (!memcmp(tag, "PLTE", 4) && len <= 768) memcpy(plte, body, len);
        else if (!memcmp(tag, "tRNS", 4) && ctype == 3) { ntrns = (int)(len < 256 ? len : 256); memcpy(trns, body, (size_t)ntrns); }
        else if (!memcmp(tag, "IDAT", 4)) { uint8_t *t = realloc(idat, idat_n + len + 1); if (!t) FAIL("out of memory"); idat = t; memcpy(idat + idat_n, body, len); idat_n += len; }
        else if (!memcmp(tag, "IEND", 4)) break;
        pos += 12 + (size_t)len;
    }
    if (!have_ihdr || w < 1 || h < 1 || (long)w * h > 64L << 20) FAIL("the PNG header is not valid or the picture is over 64 megapixels");
    int chans = ctype == 0 ? 1 : ctype == 2 ? 3 : ctype == 3 ? 1 : ctype == 4 ? 2 : ctype == 6 ? 4 : 0;
    if (!chans || (depth != 1 && depth != 2 && depth != 4 && depth != 8 && depth != 16)) FAIL("unsupported PNG color type %d or bit depth %d", ctype, depth);
    size_t bits = (size_t)w * (size_t)chans * (size_t)depth, rs = (bits + 7) / 8, bpp = ((size_t)chans * (size_t)depth + 7) / 8, rawn = (rs + 1) * (size_t)h;
    raw = malloc(rawn);
    if (!raw || idat_n < 3) FAIL("no picture data in the PNG");
    tc_inflate_res res;
    if (tc_inflate(idat + 2, (uint32_t)idat_n - 2, raw, (uint32_t)rawn, &res) || res.out_len != rawn) FAIL("the PNG picture data is damaged");
    for (int y = 0; y < h; y++) {
        uint8_t *row = raw + (size_t)y * (rs + 1) + 1, *up = y ? row - (rs + 1) : NULL, f = row[-1];
        if (f > 4) FAIL("the PNG has an unknown row filter");
        for (size_t i = 0; i < rs; i++) {
            int a = i >= bpp ? row[i - bpp] : 0, b = up ? up[i] : 0, c = up && i >= bpp ? up[i - bpp] : 0;
            row[i] = (uint8_t)(row[i] + (f == 1 ? a : f == 2 ? b : f == 3 ? (a + b) / 2 : f == 4 ? paeth(a, b, c) : 0));
        }
    }
    pic->w = w; pic->h = h; pic->gray = malloc((size_t)w * (size_t)h); pic->alpha = malloc((size_t)w * (size_t)h);
    if (!pic->gray || !pic->alpha) FAIL("out of memory");
    for (int y = 0; y < h; y++) {
        const uint8_t *row = raw + (size_t)y * (rs + 1) + 1;
        for (int x = 0; x < w; x++) {
            int v[4] = {0, 0, 0, 255};
            for (int c = 0; c < chans; c++) {
                size_t k = (size_t)x * (size_t)chans + (size_t)c;
                v[c] = depth == 16 ? row[k * 2] : depth == 8 ? row[k] : ((row[k * (size_t)depth / 8] >> (8 - (int)depth - (int)((k * (size_t)depth) % 8))) & ((1 << depth) - 1)) * (ctype == 3 ? 1 : 255 / ((1 << depth) - 1));
            }
            int r, g, b, a = 255;
            if (ctype == 3) { r = plte[v[0] * 3]; g = plte[v[0] * 3 + 1]; b = plte[v[0] * 3 + 2]; a = v[0] < ntrns ? trns[v[0]] : 255; }
            else if (ctype == 0 || ctype == 4) { r = g = b = v[0]; a = ctype == 4 ? v[1] : 255; }
            else { r = v[0]; g = v[1]; b = v[2]; a = ctype == 6 ? v[3] : 255; }
            pic->gray[(size_t)y * (size_t)w + (size_t)x] = (uint8_t)((299 * r + 587 * g + 114 * b + 500) / 1000);
            pic->alpha[(size_t)y * (size_t)w + (size_t)x] = (uint8_t)a;
        }
    }
    free(idat); free(raw);
    return 0;
fail:
    free(idat); free(raw); pic_free(pic);
    return -1;
}

static void chunk(Buf *o, const char *tag, const uint8_t *d, size_t n) {
    uint8_t t[4] = {(uint8_t)(n >> 24), (uint8_t)(n >> 16), (uint8_t)(n >> 8), (uint8_t)n};
    buf_put(o, t, 4); buf_put(o, tag, 4); if (n) buf_put(o, d, n);
    uint32_t c = tc_crc32_update(0, (const uint8_t *)tag, 4);
    if (n) c = tc_crc32_update(c, d, (uint32_t)n);
    t[0] = (uint8_t)(c >> 24); t[1] = (uint8_t)(c >> 16); t[2] = (uint8_t)(c >> 8); t[3] = (uint8_t)c;
    buf_put(o, t, 4);
}
void png_encode_gray(Buf *o, const uint8_t *g, int w, int h) {
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
    uint8_t *raw = calloc((size_t)(w + 1) * (size_t)h, 1), ih[13] = {(uint8_t)(w >> 24), (uint8_t)(w >> 16), (uint8_t)(w >> 8), (uint8_t)w, (uint8_t)(h >> 24), (uint8_t)(h >> 16), (uint8_t)(h >> 8), (uint8_t)h, 8, 0, 0, 0, 0};
    for (int y = 0; y < h; y++) memcpy(raw + (size_t)y * (size_t)(w + 1) + 1, g + (size_t)y * (size_t)w, (size_t)w);
    Buf z = {0};
    buf_put(o, sig, 8); chunk(o, "IHDR", ih, 13);
    deflate_zlib(raw, (size_t)(w + 1) * (size_t)h, &z);
    chunk(o, "IDAT", z.p, z.n); chunk(o, "IEND", NULL, 0);
    free(raw); buf_free(&z);
}
