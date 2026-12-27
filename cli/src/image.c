#include <stdlib.h>
#include <string.h>
#include "tinyk.h"
#include "cart.h"

static void be32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static void chunk(Buf *o, const char *tag, const uint8_t *d, size_t n) {
    uint8_t t[4]; be32(t, (uint32_t)n); buf_put(o, t, 4);
    buf_put(o, tag, 4); if (n) buf_put(o, d, n);
    uint32_t c = tc_crc32_update(0, (const uint8_t *)tag, 4);
    if (n) c = tc_crc32_update(c, d, (uint32_t)n);
    be32(t, c); buf_put(o, t, 4);
}
static int px(const Frame *f, int x, int y) { return (f->bits[y * f->stride + (x >> 3)] >> (7 - (x & 7))) & 1; }

static void encode_pix(Buf *o, const uint8_t *pix, int w, int h) {
    int rs = (w + 7) / 8;
    uint8_t *raw = calloc((size_t)(rs + 1) * (size_t)h, 1);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            if (!pix[y * w + x]) raw[(size_t)y * (size_t)(rs + 1) + 1 + (size_t)(x >> 3)] |= (uint8_t)(0x80 >> (x & 7));   /* palette 0 = ink black, 1 = paper white */
    Buf z = {0};
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
    buf_put(o, sig, 8);
    uint8_t ih[13] = {0}; be32(ih, (uint32_t)w); be32(ih + 4, (uint32_t)h); ih[8] = 1; ih[9] = 3;
    chunk(o, "IHDR", ih, 13);
    static const uint8_t pal[6] = {0, 0, 0, 255, 255, 255};
    chunk(o, "PLTE", pal, 6);
    deflate_zlib(raw, (size_t)(rs + 1) * (size_t)h, &z);
    chunk(o, "IDAT", z.p, z.n);
    chunk(o, "IEND", NULL, 0);
    free(raw); buf_free(&z);
}
static int write_pix(const char *path, const uint8_t *pix, int w, int h) {
    Buf o = {0};
    encode_pix(&o, pix, w, h);
    int rc = file_write(path, o.p, o.n);
    buf_free(&o);
    return rc;
}
static void blit(uint8_t *pix, int pw, const Frame *f, int ox, int oy, int s) {
    for (int y = 0; y < f->h * s; y++)
        for (int x = 0; x < f->w * s; x++) pix[(oy + y) * pw + ox + x] = (uint8_t)px(f, x / s, y / s);
}
void png_encode(Buf *o, const Frame *f, int scale) {
    int w = f->w * scale, h = f->h * scale;
    uint8_t *pix = calloc((size_t)w * (size_t)h, 1);
    blit(pix, w, f, 0, 0, scale);
    encode_pix(o, pix, w, h);
    free(pix);
}
int png_write(const char *path, const Frame *f, int scale) {
    int w = f->w * scale, h = f->h * scale;
    uint8_t *pix = calloc((size_t)w * (size_t)h, 1);
    blit(pix, w, f, 0, 0, scale);
    int rc = write_pix(path, pix, w, h);
    free(pix);
    return rc;
}
int png_contact(const char *path, const Frame *fs, int n, int scale) {
    int cols = n < 2 ? 1 : 2, rows = (n + cols - 1) / cols, gap = 4;
    int cw = fs[0].w * scale, ch = fs[0].h * scale;
    int w = cols * cw + (cols - 1) * gap, h = rows * ch + (rows - 1) * gap;
    uint8_t *pix = calloc((size_t)w * (size_t)h, 1);
    for (int i = 0; i < n; i++) {
        int ox = (i % cols) * (cw + gap), oy = (i / cols) * (ch + gap);
        blit(pix, w, &fs[i], ox, oy, scale);
        for (int x = 0; x < cw; x++) { pix[oy * w + ox + x] = 1; pix[(oy + ch - 1) * w + ox + x] = 1; }   /* frame border so paper-colored screens stay visible */
        for (int y = 0; y < ch; y++) { pix[(oy + y) * w + ox] = 1; pix[(oy + y) * w + ox + cw - 1] = 1; }
    }
    int rc = write_pix(path, pix, w, h);
    free(pix);
    return rc;
}
