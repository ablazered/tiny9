#ifndef CART_TEST_H
#define CART_TEST_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cart.h"

extern int cart_failures;
#define CHECK(c) do { if (!(c)) { cart_failures++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
#define CHECK_ERR(got, want) do { int g_ = (got), w_ = (want); if (g_ != w_) { cart_failures++; \
    printf("FAIL %s:%d: %s -> %s, want %s\n", __FILE__, __LINE__, #got, tc_cart_err_name(g_), \
           tc_cart_err_name(w_)); } } while (0)

void test_cart_fields(void);
void test_cart_opens(void);
void test_cart_file(void);
void test_inflate_all(void);
void test_inflate_dyn(void);
void test_dict(void);

static inline uint8_t *load_file(const char *name, uint32_t *len) {
    char path[256];
    snprintf(path, sizeof path, "build/cart/%s", name);
    FILE *f = fopen(path, "rb");
    if (!f) { printf("FAIL cannot open %s\n", path); cart_failures++; *len = 0; return calloc(1, 1); }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc(n ? (size_t)n : 1);
    if (fread(b, 1, (size_t)n, f) != (size_t)n) cart_failures++;
    fclose(f);
    *len = (uint32_t)n;
    return b;
}

#define GUARD 32
static inline uint8_t *g_new(uint32_t n) {
    uint8_t *b = malloc(n + 2 * GUARD);
    memset(b, 0xA5, n + 2 * GUARD);
    memcpy(b, &n, 4);
    return b + GUARD;
}
static inline void g_free(uint8_t *p) {
    uint32_t n;
    memcpy(&n, p - GUARD, 4);
    for (int i = 4; i < GUARD; i++) if (p[-GUARD + i] != 0xA5) { cart_failures++; printf("FAIL canary before buffer\n"); break; }
    for (uint32_t i = 0; i < GUARD; i++) if (p[n + i] != 0xA5) { cart_failures++; printf("FAIL canary after buffer\n"); break; }
    free(p - GUARD);
}

typedef struct {
    uint8_t type, flags, xflags;
    uint16_t min_engine;
    const char *name, *target, *id;
    const uint8_t *tlv; uint32_t tlv_len;
    const uint8_t *body; uint32_t body_len;
} spec_t;

static inline uint32_t mk_cart(uint8_t *o, const spec_t *s) {
    uint32_t nn = (uint32_t)strlen(s->name), tn = (uint32_t)strlen(s->target), in = (uint32_t)strlen(s->id);
    uint32_t hl = TC_CART_FIXED_LEN + 3 + nn + tn + in + s->tlv_len;
    memset(o, 0, hl);
    memcpy(o, "TCRT", 4);
    o[4] = TC_CART_FORMAT_VERSION; o[5] = s->type; o[6] = s->flags; o[7] = s->xflags;
    o[8] = (uint8_t)s->min_engine; o[9] = (uint8_t)(s->min_engine >> 8);
    o[10] = (uint8_t)hl; o[11] = (uint8_t)(hl >> 8);
    memcpy(o + 12, &s->body_len, 4);
    memcpy(o + 16, &s->body_len, 4);        /* Little-endian host assumed. */
    uint8_t *p = o + TC_CART_FIXED_LEN;
    *p++ = (uint8_t)nn; memcpy(p, s->name, nn); p += nn;
    *p++ = (uint8_t)tn; memcpy(p, s->target, tn); p += tn;
    *p++ = (uint8_t)in; memcpy(p, s->id, in); p += in;
    if (s->tlv_len) memcpy(p, s->tlv, s->tlv_len);
    uint32_t crc = tc_crc32_update(0, o, hl);
    crc = tc_crc32_update(crc, s->body, s->body_len);
    memcpy(o + 20, &crc, 4);
    if (s->body_len) memcpy(o + hl, s->body, s->body_len);
    return hl + s->body_len;
}
#endif
