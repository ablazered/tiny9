/* Greedy matching, one candidate per 4-byte hash, 4 KB table on the stack. */
#include <string.h>
#include "hib_lz.h"

enum { HASH_BITS = 11, MIN_MATCH = 4, NONE = 0xFFFF };

static uint32_t read32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint32_t hash4(const uint8_t *p) { return (read32(p) * 2654435761u) >> (32 - HASH_BITS); }

static uint8_t *put_len(uint8_t *op, uint32_t len) {
    for (; len >= 255; len -= 255) *op++ = 255;
    *op++ = (uint8_t)len;
    return op;
}

static uint8_t *put_seq(uint8_t *op, const uint8_t *lit, uint32_t nlit, uint32_t offset, uint32_t match) {
    uint8_t *token = op++;
    *token = (uint8_t)((nlit < 15 ? nlit : 15) << 4);
    if (nlit >= 15) op = put_len(op, nlit - 15);
    memcpy(op, lit, nlit);
    op += nlit;
    if (!offset) return op;
    *op++ = (uint8_t)offset; *op++ = (uint8_t)(offset >> 8);
    match -= MIN_MATCH;
    *token |= (uint8_t)(match < 15 ? match : 15);
    return match >= 15 ? put_len(op, match - 15) : op;
}

uint32_t tc_hib_lz_pack(uint8_t *dst, const uint8_t *src, uint32_t n) {
    uint16_t head[1 << HASH_BITS];
    memset(head, 0xFF, sizeof head);
    uint8_t *op = dst;
    uint32_t anchor = 0, i = 0;
    while (i + MIN_MATCH <= n) {
        const uint32_t h = hash4(src + i), cand = head[h];
        head[h] = (uint16_t)i;
        if (cand == NONE || read32(src + cand) != read32(src + i)) { i++; continue; }
        uint32_t m = MIN_MATCH;
        while (i + m < n && src[cand + m] == src[i + m]) m++;
        op = put_seq(op, src + anchor, i - anchor, i - cand, m);
        i += m;
        anchor = i;
    }
    op = put_seq(op, src + anchor, n - anchor, 0, 0);
    const uint32_t len = (uint32_t)(op - dst);
    return len < n ? len : 0;
}

int tc_hib_lz_unpack(uint8_t *dst, uint32_t n, const uint8_t *src, uint32_t clen) {
    const uint8_t *ip = src, *end = src + clen;
    uint32_t o = 0;
    while (ip < end) {
        const uint32_t token = *ip++;
        uint32_t nlit = token >> 4;
        if (nlit == 15) { uint32_t b; do { if (ip >= end) return -1; b = *ip++; nlit += b; } while (b == 255); }
        if (nlit > (uint32_t)(end - ip) || nlit > n - o) return -1;
        memcpy(dst + o, ip, nlit);
        ip += nlit; o += nlit;
        if (ip == end) break;
        if (end - ip < 2) return -1;
        const uint32_t off = (uint32_t)ip[0] | (uint32_t)ip[1] << 8;
        ip += 2;
        uint32_t m = (token & 15) + MIN_MATCH;
        if ((token & 15) == 15) { uint32_t b; do { if (ip >= end) return -1; b = *ip++; m += b; } while (b == 255); }
        if (!off || off > o || m > n - o) return -1;
        for (uint32_t k = 0; k < m; k++, o++) dst[o] = dst[o - off];   /* Byte-by-byte copy, because a match may overlap its own output. */
    }
    return o == n ? 0 : -1;
}
