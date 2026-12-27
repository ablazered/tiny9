/* raw deflate: LZ77 and the fixed Huffman code only */
#include <stdlib.h>
#include <string.h>
#include "tinyk.h"

typedef struct { Buf *o; uint32_t acc; int nb; } Bits;
static void put_bits(Bits *w, uint32_t v, int n) {
    w->acc |= v << w->nb; w->nb += n;
    while (w->nb >= 8) { uint8_t c = (uint8_t)w->acc; buf_put(w->o, &c, 1); w->acc >>= 8; w->nb -= 8; }
}
static void put_code(Bits *w, uint32_t code, int n) {   /* Huffman codes are written MSB first. */
    uint32_t r = 0;
    for (int i = 0; i < n; i++) r |= ((code >> i) & 1u) << (n - 1 - i);
    put_bits(w, r, n);
}
static void put_lit(Bits *w, int s) {
    if (s < 144) put_code(w, 0x30u + (uint32_t)s, 8);
    else if (s < 256) put_code(w, 0x190u + (uint32_t)(s - 144), 9);
    else if (s < 280) put_code(w, (uint32_t)(s - 256), 7);
    else put_code(w, 0xC0u + (uint32_t)(s - 280), 8);
}
static const uint16_t LBASE[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
static const uint8_t LEXT[29] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
static const uint16_t DBASE[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
static const uint8_t DEXT[30] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};

static void put_match(Bits *w, int len, int dist) {
    int l = 28; while (LBASE[l] > len) l--;
    put_lit(w, 257 + l); put_bits(w, (uint32_t)(len - LBASE[l]), LEXT[l]);
    int d = 29; while (DBASE[d] > dist) d--;
    put_code(w, (uint32_t)d, 5); put_bits(w, (uint32_t)(dist - DBASE[d]), DEXT[d]);
}
enum { HBITS = 15, WIN = 32768, CHAIN = 96 };
static uint32_t hash3(const uint8_t *p) { return ((uint32_t)p[0] * 506832829u ^ (uint32_t)p[1] * 2654435761u ^ (uint32_t)p[2] * 40503u) >> (32 - HBITS) & ((1u << HBITS) - 1); }

void deflate_raw(const uint8_t *in, size_t n, Buf *out) {
    Bits w = {out, 0, 0};
    int32_t *head = malloc(sizeof(int32_t) << HBITS), *prev = malloc(sizeof(int32_t) * (n + 1));
    for (size_t i = 0; i < (1u << HBITS); i++) head[i] = -1;
    put_bits(&w, 1, 1); put_bits(&w, 1, 2);
    size_t i = 0;
    while (i < n) {
        int best = 0, bd = 0;
        if (i + 3 <= n) {
            uint32_t h = hash3(in + i);
            int32_t c = head[h]; int tries = CHAIN;
            while (c >= 0 && i - (size_t)c <= WIN && tries--) {
                int l = 0, max = n - i > 258 ? 258 : (int)(n - i);
                while (l < max && in[c + l] == in[i + (size_t)l]) l++;
                if (l > best) { best = l; bd = (int)(i - (size_t)c); if (l == max) break; }
                c = prev[c];
            }
        }
        size_t step = 1;
        if (best >= 3) { put_match(&w, best, bd); step = (size_t)best; }
        else put_lit(&w, in[i]);
        for (size_t k = 0; k < step; k++, i++) if (i + 3 <= n) { uint32_t h = hash3(in + i); prev[i] = head[h]; head[h] = (int32_t)i; }
    }
    put_lit(&w, 256);
    if (w.nb) put_bits(&w, 0, 8 - w.nb);
    free(head); free(prev);
}
void deflate_zlib(const uint8_t *in, size_t n, Buf *out) {
    static const uint8_t hdr[2] = {0x78, 0x01};
    buf_put(out, hdr, 2);
    deflate_raw(in, n, out);
    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < n; i++) { a = (a + in[i]) % 65521u; b = (b + a) % 65521u; }
    uint32_t ad = (b << 16) | a;
    uint8_t t[4] = {(uint8_t)(ad >> 24), (uint8_t)(ad >> 16), (uint8_t)(ad >> 8), (uint8_t)ad};
    buf_put(out, t, 4);
}
