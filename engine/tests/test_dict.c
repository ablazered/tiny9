#include "cart_test.h"

static void test_zdict_streams(void) {
    static const uint32_t sizes[] = {1, 100, 32768};
    for (unsigned k = 0; k < 3; k++) {
        char nm[32];
        uint32_t zl, rl, dl;
        snprintf(nm, sizeof nm, "zd%u.dict", sizes[k]); uint8_t *zd = load_file(nm, &zl);
        snprintf(nm, sizeof nm, "zd%u.raw", sizes[k]); uint8_t *raw = load_file(nm, &rl);
        snprintf(nm, sizeof nm, "zd%u.def", sizes[k]); uint8_t *def = load_file(nm, &dl);
        uint8_t *d = g_new(rl);
        tc_inflate_res r;
        CHECK_ERR(tc_inflate_dict(def, dl, d, rl, zd, zl, &r), 0);
        CHECK(r.out_len == rl && r.in_used == dl && memcmp(d, raw, rl) == 0);
        if (zl >= 100) {
            CHECK_ERR(tc_inflate(def, dl, d, rl, &r), TC_CART_INFLATE);
            zd[zl - 1] ^= 0xff;
            int e = tc_inflate_dict(def, dl, d, rl, zd, zl, &r);
            CHECK(e != 0 || memcmp(d, raw, rl) != 0);
            zd[zl - 1] ^= 0xff;
        }
        g_free(d);
        d = g_new(rl - 1);
        CHECK_ERR(tc_inflate_dict(def, dl, d, rl - 1, zd, zl, &r), TC_CART_NO_ROOM);
        g_free(d);
        free(zd); free(raw); free(def);
    }
}

static void test_dict_identity(void) {
    uint32_t n;
    FILE *f = fopen("third_party/lua-dict/lua-dict-v1.bin", "rb");
    CHECK(f != NULL);
    if (!f) return;
    uint8_t *file = malloc(40000);
    n = (uint32_t)fread(file, 1, 40000, f);
    fclose(f);
    CHECK(n == tc_dict_v1_len && n > 0 && n <= 32768);
    CHECK(memcmp(file, tc_dict_v1, n) == 0);
    CHECK(tc_crc32_update(0, tc_dict_v1, tc_dict_v1_len) == tc_dict_v1_crc32);
    free(file);
}

static void test_dict_cart(void) {
    uint32_t n, rl, offn;
    uint8_t *c = load_file("dict.t9", &n), *raw = load_file("dict.lua", &rl), *off = load_file("dict_off.t9", &offn);
    tc_cart_info ci, co;
    CHECK_ERR(tc_cart_parse(c, n, &ci), TC_CART_OK);
    CHECK_ERR(tc_cart_parse(off, offn, &co), TC_CART_OK);
    CHECK((ci.flags & (TC_CART_FLAG_DEFLATE | TC_CART_FLAG_DICT1)) == (TC_CART_FLAG_DEFLATE | TC_CART_FLAG_DICT1));
    CHECK((co.flags & TC_CART_FLAG_DICT1) == 0 && (co.flags & TC_CART_FLAG_DEFLATE) != 0);
    CHECK(ci.body_len < co.body_len);
    uint8_t *d = g_new(rl);
    CHECK_ERR(tc_cart_body(&ci, d, rl), TC_CART_OK);
    CHECK(memcmp(d, raw, rl) == 0);
    g_free(d);
    d = g_new(rl);
    CHECK_ERR(tc_cart_body(&co, d, rl), TC_CART_OK);
    CHECK(memcmp(d, raw, rl) == 0);
    uint8_t *m = malloc(n + offn);
    memcpy(m, c, n);
    m[6] &= (uint8_t)~TC_CART_FLAG_DICT1;
    CHECK_ERR(tc_cart_parse(m, n, &ci), TC_CART_OK);
    int e = tc_cart_body(&ci, d, rl);
    CHECK(e == TC_CART_INFLATE || e == TC_CART_CRC);
    memcpy(m, off, offn);
    m[6] = TC_CART_FLAG_DICT1;
    CHECK_ERR(tc_cart_parse(m, offn, &ci), TC_CART_BAD_FIELD);
    uint32_t wl;
    uint8_t *w = load_file("wasm.t9", &wl);
    w[6] |= TC_CART_FLAG_DICT1;
    CHECK_ERR(tc_cart_parse(w, wl, &ci), TC_CART_BAD_FIELD);
    uint8_t *dt = load_file("data.t9", &wl);
    dt[6] |= TC_CART_FLAG_DICT1;
    CHECK_ERR(tc_cart_parse(dt, wl, &ci), TC_CART_BAD_FIELD);
    memcpy(m, c, n);
    m[6] |= 8;                                    /* 8 is the flag bit of the next dictionary version. */
    CHECK_ERR(tc_cart_parse(m, n, &ci), TC_CART_TOO_NEW);
    free(w); free(dt);
    g_free(d);
    free(m); free(c); free(raw); free(off);
}

static void test_dict_corruption(void) {
    uint32_t n;
    uint8_t *c = load_file("dict.t9", &n);
    tc_cart_info ci;
    CHECK_ERR(tc_cart_parse(c, n, &ci), TC_CART_OK);
    uint32_t rl = ci.raw_len;
    uint8_t *ref = malloc(rl), *d = g_new(rl);
    CHECK_ERR(tc_cart_body(&ci, ref, rl), TC_CART_OK);
    for (uint32_t i = ci.header_len; i < n; i++) {
        for (int bit = 0; bit < 8; bit += 7) {
            c[i] ^= (uint8_t)(1u << bit);
            int e = tc_cart_parse(c, n, &ci) ? -1 : tc_cart_body(&ci, d, rl);
            CHECK(e == TC_CART_CRC || e == TC_CART_INFLATE || (e == TC_CART_OK && memcmp(d, ref, rl) == 0));
            c[i] ^= (uint8_t)(1u << bit);
        }
    }
    CHECK_ERR(tc_cart_parse(c, n, &ci), TC_CART_OK);
    ci.body_len /= 2;
    CHECK_ERR(tc_cart_body(&ci, d, rl), TC_CART_INFLATE);
    g_free(d); free(ref); free(c);
}

void test_dict(void) {
    test_zdict_streams();
    test_dict_identity();
    test_dict_cart();
    test_dict_corruption();
}
