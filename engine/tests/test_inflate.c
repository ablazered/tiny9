#include "inflate_bits.h"

static void test_crc32(void) {
    const uint8_t *s = (const uint8_t *)"123456789";
    CHECK(tc_crc32_update(0, s, 9) == 0xcbf43926u);
    CHECK(tc_crc32_update(tc_crc32_update(0, s, 4), s + 4, 5) == 0xcbf43926u);
    CHECK(tc_crc32_update(0, s, 0) == 0);
}

static void test_zlib_streams(void) {
    static const char *kinds[] = {"rand", "text", "zeros"};
    static const int sizes[] = {0, 1, 1024, 65536};
    static const int levels[] = {0, 1, 9};
    for (int k = 0; k < 3; k++)
        for (int s = 0; s < 4; s++) {
            char name[64];
            uint32_t rl, dl;
            snprintf(name, sizeof name, "%s_%d.raw", kinds[k], sizes[s]);
            uint8_t *raw = load_file(name, &rl);
            CHECK_ERR(rl, sizes[s]);
            for (int l = 0; l < 3; l++) {
                snprintf(name, sizeof name, "%s_%d_l%d.def", kinds[k], sizes[s], levels[l]);
                uint8_t *def = load_file(name, &dl);
                uint8_t *padded = malloc(dl + 4);
                memcpy(padded, def, dl);
                memset(padded + dl, 0xFF, 4);
                run(name, padded, dl + 4, rl, 0, (const char *)raw, rl, dl);
                if (rl > 0) run(name, def, dl, rl - 1, TC_CART_NO_ROOM, 0, 0, 0);
                if (dl > 1) run(name, def, dl - 1, rl, TC_CART_INFLATE, 0, 0, 0);
                free(padded); free(def);
            }
            free(raw);
        }
}

static void test_fixed_errors(void) {
    bw_t w;
    memset(&w, 0, sizeof w);
    w.n = 0; block(&w, 1, 1); fixed_sym(&w, 'a'); fixed_sym(&w, 256);
    run_bw("fixed a", &w, 1, 0, "a");
    run_bw("fixed a, literal beyond dst", &w, 0, TC_CART_NO_ROOM, 0);
    w.n = 0; block(&w, 1, 1); fixed_sym(&w, 'a'); fixed_sym(&w, 257); huff(&w, 0, 5); fixed_sym(&w, 256);
    run_bw("match dist 1", &w, 4, 0, "aaaa");
    run_bw("match beyond dst", &w, 3, TC_CART_NO_ROOM, 0);
    w.n = 0; block(&w, 1, 1); fixed_sym(&w, 'a'); fixed_sym(&w, 257); huff(&w, 1, 5); fixed_sym(&w, 256);
    run_bw("dist 2 with 1 byte of history", &w, 8, TC_CART_INFLATE, 0);
    w.n = 0; block(&w, 1, 1); fixed_sym(&w, 257); huff(&w, 0, 5); fixed_sym(&w, 256);
    run_bw("match with empty history", &w, 8, TC_CART_INFLATE, 0);
    w.n = 0; block(&w, 1, 3);
    run_bw("block type 3", &w, 8, TC_CART_INFLATE, 0);
    /* A valid tail follows each invalid symbol, so the stream would decode if the symbol check were missing. */
    for (int sym = 286; sym <= 287; sym++) {
        w.n = 0; block(&w, 1, 1); fixed_sym(&w, 'a'); fixed_sym(&w, sym); huff(&w, 0, 5); fixed_sym(&w, 256);
        bits(&w, 0, 32);
        run_bw("length symbol 286/287", &w, 300, TC_CART_INFLATE, 0);
    }
    w.n = 0; block(&w, 1, 1); fixed_sym(&w, 'a'); fixed_sym(&w, 285); huff(&w, 0, 5); fixed_sym(&w, 256);
    {
        char a259[260];
        memset(a259, 'a', 259); a259[259] = 0;
        run_bw("length symbol 285 = 258", &w, 259, 0, a259);
    }
    for (int dsym = 30; dsym <= 31; dsym++) {
        w.n = 0; block(&w, 1, 1); fixed_sym(&w, 'a'); fixed_sym(&w, 257); huff(&w, (uint32_t)dsym, 5);
        fixed_sym(&w, 256); bits(&w, 0, 32);
        run_bw("distance code 30/31", &w, 300, TC_CART_INFLATE, 0);
    }
    w.n = 0; block(&w, 0, 1); fixed_sym(&w, 'a'); fixed_sym(&w, 256);
    run_bw("missing final block", &w, 8, TC_CART_INFLATE, 0);
    w.n = 0; block(&w, 0, 1); fixed_sym(&w, 'a'); fixed_sym(&w, 256);
    block(&w, 1, 1); fixed_sym(&w, 'b'); fixed_sym(&w, 256);
    run_bw("two blocks", &w, 2, 0, "ab");
}

static void test_stored(void) {
    static const uint8_t ok[] = {0x01, 1, 0, 0xfe, 0xff, 'x', 0xAA};
    static const uint8_t bad_nlen[] = {0x01, 1, 0, 0, 0, 'x'};
    static const uint8_t short_body[] = {0x01, 5, 0, 0xfa, 0xff, 'a'};
    static const uint8_t no_len[] = {0x01, 1, 0};
    run("stored", ok, sizeof ok, 1, 0, "x", 1, 6);
    run("stored, dst too small", ok, sizeof ok, 0, TC_CART_NO_ROOM, 0, 0, 0);
    run("LEN/NLEN mismatch", bad_nlen, sizeof bad_nlen, 8, TC_CART_INFLATE, 0, 0, 0);
    run("stored data cut", short_body, sizeof short_body, 8, TC_CART_INFLATE, 0, 0, 0);
    run("stored header cut", no_len, sizeof no_len, 8, TC_CART_INFLATE, 0, 0, 0);
}

static void test_garbage(void) {
    uint8_t in[200];
    uint32_t seed = 12345;
    for (int t = 0; t < 20000; t++) {
        for (int i = 0; i < (int)sizeof in; i++) { seed = seed * 1664525u + 1013904223u; in[i] = (uint8_t)(seed >> 24); }
        uint32_t n = 1 + (uint32_t)t % sizeof in, cap = (uint32_t)(seed >> 8) % 600;
        uint8_t *d = g_new(cap);
        tc_inflate_res r = {0, 0};
        int e = tc_inflate(in, n, d, cap, &r);
        CHECK(e == 0 || e == TC_CART_INFLATE || e == TC_CART_NO_ROOM);
        CHECK(r.out_len <= cap && r.in_used <= n);
        g_free(d);
    }
}

void test_inflate_all(void) {
    test_crc32();
    test_zlib_streams();
    test_fixed_errors();
    test_stored();
    test_inflate_dyn();
    test_garbage();
}
