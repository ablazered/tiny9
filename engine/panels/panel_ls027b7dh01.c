/* LS027B7DH01 memory LCD encoder for changed rows. SPI is MSB first, so the LSB-first panel fields are sent bit-reversed. Data bit 7 is pixel 0. */
#include "panels.h"

/* uint16_t/uint32_t pointers into uint8_t storage break strict aliasing: build with -fno-strict-aliasing. The S3 has no unaligned loads. */

enum { CMD_WRITE = 0x80, CMD_VCOM = 0x40 };

int t9_ls027b7dh01_init(t9_ls027b7dh01 *s, uint8_t *shown, int w, int h) {
    if (w < 1 || h < 1 || h > 255 || ((uintptr_t)shown & 3)) return -1;
    s->shown = shown; s->w = w; s->h = h; s->stride = (w + 7) / 8; s->valid = 0; s->rows = 0;
    return 0;
}
void t9_ls027b7dh01_reset(t9_ls027b7dh01 *s) { s->valid = 0; }

static uint8_t reverse8(unsigned b) {
    b = (b & 0xF0) >> 4 | (b & 0x0F) << 4; b = (b & 0xCC) >> 2 | (b & 0x33) << 2; return (uint8_t)((b & 0xAA) >> 1 | (b & 0x55) << 1);
}

/* `old` must have the same alignment as `src`, so that after at most 3 leading bytes both can be read as words. */
static int row_differs(const uint8_t *src, const uint8_t *old, int n, uint8_t flip) {
    const uint32_t fw = flip * 0x01010101u;
    int i = 0;
    for (; i < n && ((uintptr_t)(src + i) & 3); i++) if ((uint8_t)(src[i] ^ flip) != old[i]) return 1;
    for (; i + 4 <= n; i += 4) if ((*(const uint32_t *)(const void *)(src + i) ^ fw) != *(const uint32_t *)(const void *)(old + i)) return 1;
    for (; i < n; i++) if ((uint8_t)(src[i] ^ flip) != old[i]) return 1;
    return 0;
}

static void row_copy(uint8_t *dst, uint8_t *old, const uint8_t *src, int n, uint8_t flip) {
    for (int i = 0; i < n; i++) { uint8_t v = (uint8_t)(src[i] ^ flip); old[i] = v; dst[i] = v; }
}

long t9_ls027b7dh01_build(t9_ls027b7dh01 *s, const uint8_t *phys, uint8_t *out, size_t cap, int vcom) {
    s->rows = 0;
    const int n = s->stride, sstride = (n + 6) & ~3;
    if (cap < T9_LS027B7DH01_MAX(s->w, s->h) || ((uintptr_t)phys & 3) || ((uintptr_t)out & 3)) return -1;
    const uint8_t flip = 0xFF;                                    /* ink 1 is a 0 on the panel */
    uint8_t *o = out + 1;
    int rows = 0;
    for (int y = 0; y < s->h; y++) {
        const uint8_t *src = phys + (size_t)y * (size_t)n;
        uint8_t *old = s->shown + (size_t)y * (size_t)sstride + (((size_t)y * (size_t)n) & 3);
        if (s->valid && !row_differs(src, old, n, flip)) continue;
        *o++ = reverse8((unsigned)y + 1);
        row_copy(o, old, src, n, flip);
        o += n;
        *o++ = 0;
        rows++;
    }
    s->valid = 1;
    s->rows = rows;
    if (!rows) return 0;
    out[0] = (uint8_t)(CMD_WRITE | (vcom ? CMD_VCOM : 0));
    *o++ = 0;
    return (long)(o - out);
}
