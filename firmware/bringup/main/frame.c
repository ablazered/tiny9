#include <stdlib.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "bu.h"

int bu_frame_init(bu_frame *f, int w, int h) {
    f->w = w; f->h = h; f->stride = (w + 7) / 8;
    f->bits = heap_caps_aligned_alloc(4, (size_t)f->stride * (size_t)h, MALLOC_CAP_INTERNAL);
    if (f->bits) memset(f->bits, 0, (size_t)f->stride * (size_t)h);
    return f->bits ? 0 : -1;
}

static void px(bu_frame *f, int x, int y, int ink) {
    if (x < 0 || y < 0 || x >= f->w || y >= f->h) return;
    uint8_t *b = &f->bits[y * f->stride + (x >> 3)], m = (uint8_t)(0x80 >> (x & 7));
    if (ink) *b |= m; else *b &= (uint8_t)~m;
}

void bu_fill(bu_frame *f, int x, int y, int w, int h, int ink) {
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) px(f, x + i, y + j, ink);
}

void bu_pattern(bu_frame *f) {
    memset(f->bits, 0, (size_t)f->stride * (size_t)f->h);
    for (int x = 0; x < f->w; x++) { px(f, x, 0, 1); px(f, x, f->h - 1, 1); }
    for (int y = 0; y < f->h; y++) { px(f, 0, y, 1); px(f, f->w - 1, y, 1); }
    for (int x = 0; x < f->w; x++) px(f, x, x * (f->h - 1) / (f->w - 1), 1);
    for (int x = 0; x < f->w; x++) px(f, x, f->h - 1 - x * (f->h - 1) / (f->w - 1), 1);
    bu_fill(f, 2, 2, 2, 2, 1); bu_fill(f, f->w - 6, 2, 4, 4, 1);
    bu_fill(f, 2, f->h - 8, 6, 6, 1); bu_fill(f, f->w - 10, f->h - 10, 8, 8, 1);
    int cw = f->w / 8 < 16 ? f->w / 8 : 16, cx = (f->w - 4 * cw) / 2, cy = (f->h - 2 * cw) / 2;
    for (int j = 0; j < 2; j++) for (int i = 0; i < 4; i++) if ((i + j) & 1) bu_fill(f, cx + i * cw, cy + j * cw, cw, cw, 1);
}

void bu_buttons_draw(bu_frame *f, uint32_t mask) {
    enum { S = 6, GAP = 2 };
    int x0 = (f->w - T9_NBUTTONS * (S + GAP) + GAP) / 2, y0 = 8;
    for (int i = 0; i < T9_NBUTTONS; i++) {
        bu_fill(f, x0 + i * (S + GAP), y0, S, S, 1);
        bu_fill(f, x0 + i * (S + GAP) + 1, y0 + 1, S - 2, S - 2, (mask >> i) & 1);
    }
}
