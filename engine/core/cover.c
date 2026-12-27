#include <string.h>
#include "cover.h"
#include "sheet.h"
#include "tc.h"

static int target_size(int sw, int sh, int *w, int *h) {
    if (*w < 0 || *h < 0 || *w > TC_COVER_W_MAX || *h > TC_COVER_H_MAX) return 0;
    if (!*w && !*h) { *w = sw; *h = sh; }
    else if (!*h) { *h = (int)(((long)sh * *w + sw / 2) / sw); if (*h < 1) *h = 1; }
    else if (!*w) { *w = (int)(((long)sw * *h + sh / 2) / sh); if (*w < 1) *w = 1; }
    return *w <= TC_COVER_W_MAX && *h <= TC_COVER_H_MAX;
}

static int row_ink(const uint8_t *row, int x0, int x1) {
    int n = 0;
    for (int x = x0; x < x1; x++) n += (row[x >> 3] >> (7 - (x & 7))) & 1;
    return n;
}

/* bits holds a 1-bit sw x sh picture in rows of (sw+7)/8 bytes. The background pixels are opaque. */
static int to_sheet(int slot, int sw, int sh, const uint8_t *bits, int w, int h) {
    if (slot < 0 || slot >= TC_SHEETS || !target_size(sw, sh, &w, &h) || tc_sheet_create(slot, w, h, 0, 0) != SHEET_OK) return 0;
    const tc_sheet *s = tc_sheet_current();
    int sstride = (sw + 7) / 8;
    for (int y = 0; y < h; y++) {
        uint8_t *b = s->bits + (size_t)y * (size_t)s->stride, *m = s->mask + (size_t)y * (size_t)s->stride;
        int y0 = (int)((long)y * sh / h), y1 = (int)((long)(y + 1) * sh / h);
        if (y1 <= y0) y1 = y0 + 1;
        for (int x = 0; x < w; x++) {
            int x0 = (int)((long)x * sw / w), x1 = (int)((long)(x + 1) * sw / w);
            if (x1 <= x0) x1 = x0 + 1;
            int ink = 0;
            for (int yy = y0; yy < y1; yy++) ink += row_ink(bits + (size_t)yy * (size_t)sstride, x0, x1);
            if (2 * ink >= (x1 - x0) * (y1 - y0)) b[x >> 3] |= (uint8_t)(0x80 >> (x & 7));
            m[x >> 3] |= (uint8_t)(0x80 >> (x & 7));
        }
    }
    return w << 16 | h;
}

static struct { const char *key; int slot, w, h, result; } want;

static void cover_item(const char *key, int builtin, const uint8_t *header, uint32_t header_len, uint32_t file_len) {
    tc_cart_info ci;
    (void)builtin; (void)file_len;
    if (strcmp(key, want.key) || tc_cart_parse_header(header, header_len, &ci) || !ci.cover.bits) return;
    want.result = to_sheet(want.slot, ci.cover.w, ci.cover.h, ci.cover.bits, want.w, want.h);
}

int tc_cover_load(const tc_store_entry *e, int slot, int w, int h) {
    if (!e || (e->key[0] == 'h' && e->key[1] == '/')) return 0;
    want.key = e->key; want.slot = slot; want.w = w; want.h = h; want.result = 0;
    tc_host_store_list(cover_item);
    return want.result;
}
