/* Cart directory: "T9CARTS1", u32 count, u32 CRC32, entries {key[40], off, len, crc, zero}, carts from 16 KB. Entry CRCs are checked at launch. */
#include <string.h>
#include "cartdir.h"

typedef struct { char key[40]; uint32_t off, len, crc, zero; } entry;
_Static_assert(sizeof(entry) == 56, "directory entry size");

int t9_cartdir_open(t9_cartdir *d, const t9_flash *fl) {
    uint32_t n, dcrc;
    memset(d, 0, sizeof *d);
    if (fl->size < T9_CARTDIR_BYTES || fl->read(fl->ctx, 0, d->raw, T9_CARTDIR_BYTES) || memcmp(d->raw, "T9CARTS1", 8)) return -1;
    memcpy(&n, d->raw + 8, 4); memcpy(&dcrc, d->raw + 12, 4);
    if (n > (T9_CARTDIR_BYTES - 16) / sizeof(entry) || t9_crc32(0, d->raw + 16, n * sizeof(entry)) != dcrc) return -1;
    d->fl = *fl; d->count = n;
    return 0;
}

static entry get(const t9_cartdir *d, uint32_t i) { entry e; memcpy(&e, d->raw + 16 + i * sizeof e, sizeof e); return e; }

int t9_cartdir_find(const t9_cartdir *d, const char *key, uint32_t *off, uint32_t *len) {
    for (uint32_t i = 0; i < d->count; i++) {
        entry e = get(d, i);
        if (!memchr(e.key, 0, sizeof e.key) || strcmp(e.key, key)) continue;
        if (e.off < T9_CARTDIR_BYTES || e.off > d->fl.size || e.len < T9_CART_MIN || e.len > d->fl.size - e.off) continue;
        if (off) *off = e.off;
        if (len) *len = e.len;
        return 0;
    }
    return -1;
}

void t9_cartdir_each(const t9_cartdir *d, uint8_t *hdr, uint32_t hdr_cap, t9_cartdir_fn fn, void *ctx) {
    for (uint32_t i = 0; i < d->count; i++) {
        entry e = get(d, i);
        uint32_t off, len;
        if (!memchr(e.key, 0, sizeof e.key) || t9_cartdir_find(d, e.key, &off, &len) || off != e.off) continue;     /* Skip duplicate keys. A lookup by key returns the first matching entry. */
        if (d->fl.read(d->fl.ctx, off, hdr, T9_CART_MIN) || memcmp(hdr, "TCRT", 4)) continue;
        uint32_t hl = hdr[10] | (uint32_t)hdr[11] << 8;
        if (hl >= T9_CART_MIN && hl <= len && hl <= hdr_cap && !d->fl.read(d->fl.ctx, off, hdr, hl)) fn(ctx, e.key, hdr, len, hl);
    }
}
