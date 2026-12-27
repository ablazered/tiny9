/* Animated GIF89a writer with 2 colors. Each frame stores only the changed rectangle. Identical frames extend the previous delay. */
#include <stdlib.h>
#include <string.h>
#include "tinyk.h"

struct Gif {
    FILE *f; int w, h, sw, sh, scale, fps;
    uint8_t *prev, *cur;
    int have_pending, px, py, pw, ph; uint8_t *pend;
    int idx, start; int first;
};

static void le16(FILE *f, int v) { fputc(v & 255, f); fputc((v >> 8) & 255, f); }

static void lzw(FILE *f, const uint8_t *d, size_t n) {
    Buf out = {0};
    static int16_t dict[4096][4];
    int next = 6, bits = 3; uint32_t acc = 0; int nb = 0;
#define EMIT(code) do { acc |= (uint32_t)(code) << nb; nb += bits; while (nb >= 8) { uint8_t c_ = (uint8_t)acc; buf_put(&out, &c_, 1); acc >>= 8; nb -= 8; } } while (0)
    memset(dict, -1, sizeof dict);
    EMIT(4);
    int cur = d[0];
    for (size_t i = 1; i < n; i++) {
        int s = d[i];
        if (dict[cur][s] >= 0) { cur = dict[cur][s]; continue; }
        EMIT(cur);
        if (next < 4096) { dict[cur][s] = (int16_t)next++; if (next - 1 == (1 << bits) && bits < 12) bits++; }
        else { EMIT(4); memset(dict, -1, sizeof dict); next = 6; bits = 3; }
        cur = s;
    }
    EMIT(cur);
    EMIT(5);
    if (nb) { uint8_t c = (uint8_t)acc; buf_put(&out, &c, 1); }
    fputc(2, f);
    for (size_t i = 0; i < out.n; i += 255) { size_t k = out.n - i > 255 ? 255 : out.n - i; fputc((int)k, f); fwrite(out.p + i, 1, k, f); }
    fputc(0, f);
    buf_free(&out);
#undef EMIT
}
static void flush_pending(Gif *g, int delay) {
    if (!g->have_pending) return;
    fputc(0x21, g->f); fputc(0xF9, g->f); fputc(4, g->f); fputc(0x04, g->f);   /* disposal 1: leave in place */
    le16(g->f, delay); fputc(0, g->f); fputc(0, g->f);
    fputc(0x2C, g->f); le16(g->f, g->px); le16(g->f, g->py); le16(g->f, g->pw); le16(g->f, g->ph); fputc(0, g->f);
    lzw(g->f, g->pend, (size_t)g->pw * (size_t)g->ph);
    g->have_pending = 0;
}
Gif *gif_open(const char *path, int w, int h, int scale, int fps) {
    FILE *f = fopen(path, "wb");
    if (!f) return NULL;
    Gif *g = calloc(1, sizeof *g);
    g->f = f; g->w = w; g->h = h; g->scale = scale; g->fps = fps; g->sw = w * scale; g->sh = h * scale; g->first = 1;
    g->prev = calloc((size_t)g->sw * (size_t)g->sh, 1); g->cur = calloc((size_t)g->sw * (size_t)g->sh, 1);
    g->pend = malloc((size_t)g->sw * (size_t)g->sh);
    fwrite("GIF89a", 1, 6, f); le16(f, g->sw); le16(f, g->sh);
    fputc(0x80, f); fputc(0, f); fputc(0, f);           /* global table of 2 colors: 0 paper white, 1 ink black */
    fputc(255, f); fputc(255, f); fputc(255, f); fputc(0, f); fputc(0, f); fputc(0, f);
    fputc(0x21, f); fputc(0xFF, f); fputc(11, f); fwrite("NETSCAPE2.0", 1, 11, f); fputc(3, f); fputc(1, f); le16(f, 0); fputc(0, f);
    return g;
}
static int cs_at(const Gif *g, int k) { return (int)((long)k * 100 / g->fps + (((long)k * 100 % g->fps) * 2 >= g->fps)); }   /* GIF delays are in units of 1/100 s. Each time is rounded from the start of the timeline, so rounding errors do not add up. */
void gif_frame(Gif *g, const Frame *fr) {
    int sw = g->sw, sh = g->sh, s = g->scale;
    for (int y = 0; y < sh; y++)
        for (int x = 0; x < sw; x++) g->cur[y * sw + x] = (uint8_t)((fr->bits[(y / s) * fr->stride + ((x / s) >> 3)] >> (7 - ((x / s) & 7))) & 1);
    int x0 = sw, y0 = sh, x1 = -1, y1 = -1;
    for (int y = 0; y < sh; y++)
        for (int x = 0; x < sw; x++)
            if (g->first || g->cur[y * sw + x] != g->prev[y * sw + x]) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
    int k = g->idx++;
    if (x1 < 0) return;
    int d = cs_at(g, k) - cs_at(g, g->start);
    flush_pending(g, d < 1 ? 1 : d);
    g->start = k; g->first = 0;
    g->px = x0; g->py = y0; g->pw = x1 - x0 + 1; g->ph = y1 - y0 + 1;
    for (int y = 0; y < g->ph; y++) memcpy(g->pend + (size_t)y * (size_t)g->pw, g->cur + (y0 + y) * sw + x0, (size_t)g->pw);
    g->have_pending = 1;
    memcpy(g->prev, g->cur, (size_t)sw * (size_t)sh);
}
int gif_close(Gif *g) {
    int d = cs_at(g, g->idx) - cs_at(g, g->start);
    flush_pending(g, d < 2 ? 2 : d);
    fputc(0x3B, g->f);
    int rc = fclose(g->f);
    free(g->prev); free(g->cur); free(g->pend); free(g);
    return rc;
}
