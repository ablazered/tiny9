#ifndef INFLATE_BITS_H
#define INFLATE_BITS_H
#include "cart_test.h"

typedef struct { uint8_t b[600]; uint32_t n; } bw_t;
static inline void bits(bw_t *w, uint32_t v, int n) {            /* LSB first: header fields, extra bits */
    for (int i = 0; i < n; i++, w->n++) {
        if (!(w->n & 7)) w->b[w->n >> 3] = 0;
        w->b[w->n >> 3] |= (uint8_t)(((v >> i) & 1u) << (w->n & 7));
    }
}
static inline void huff(bw_t *w, uint32_t code, int n) {         /* MSB first: Huffman codes */
    for (int i = n - 1; i >= 0; i--) bits(w, (code >> i) & 1u, 1);
}
static inline void fixed_sym(bw_t *w, int s) {
    if (s < 144) huff(w, 0x30u + (uint32_t)s, 8);
    else if (s < 256) huff(w, 0x190u + (uint32_t)s - 144, 9);
    else if (s < 280) huff(w, (uint32_t)s - 256, 7);
    else huff(w, 0xc0u + (uint32_t)s - 280, 8);
}
static inline void block(bw_t *w, int last, int type) { bits(w, (uint32_t)last, 1); bits(w, (uint32_t)type, 2); }
static inline uint32_t nbytes(const bw_t *w) { return (w->n + 7) >> 3; }

static inline void run(const char *what, const uint8_t *in, uint32_t n, uint32_t cap, int want,
                const char *out, uint32_t out_n, uint32_t used) {
    uint8_t *d = g_new(cap);
    tc_inflate_res r = {99, 99};
    int e = tc_inflate(in, n, d, cap, &r);
    if (e != want) { cart_failures++; printf("FAIL %s: got %s, want %s\n", what, tc_cart_err_name(e), tc_cart_err_name(want)); }
    if (want == 0) {
        if (r.out_len != out_n || (out_n && memcmp(d, out, out_n)) || r.in_used != used) {
            cart_failures++; printf("FAIL %s: out %u/%u used %u/%u\n", what, r.out_len, out_n, r.in_used, used);
        }
    } else CHECK(r.out_len <= cap && r.in_used <= n);
    g_free(d);
}
static inline void run_bw(const char *what, const bw_t *w, uint32_t cap, int want, const char *out) {
    run(what, w->b, nbytes(w), cap, want, out, out ? (uint32_t)strlen(out) : 0, nbytes(w));
}
#endif
