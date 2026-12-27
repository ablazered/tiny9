/* Run from engine/ after tests/gen_fixtures.py. */
#include "cart_test.h"

int cart_failures;

#define EXAMPLE_RU "\xd0\x9f\xd1\x80\xd0\xb8\xd0\xbc\xd0\xb5\xd1\x80"

static void roundtrip(const char *cart, const char *raw, int type, const char *id, const char *target,
                      const char *name, int compressed) {
    uint32_t cl, rl;
    uint8_t *c = load_file(cart, &cl), *r = load_file(raw, &rl);
    tc_cart_info ci;
    CHECK_ERR(tc_cart_parse(c, cl, &ci), TC_CART_OK);
    CHECK_ERR(ci.type, type);
    CHECK(strcmp(ci.id, id) == 0 && strcmp(ci.target, target) == 0 && strcmp(ci.name, name) == 0);
    CHECK_ERR(ci.raw_len, rl);
    CHECK_ERR(ci.total_len, cl);
    CHECK_ERR((ci.flags & TC_CART_FLAG_DEFLATE) != 0, compressed);
    CHECK(!compressed || ci.body_len < ci.raw_len);
    uint8_t *d = g_new(rl);
    CHECK_ERR(tc_cart_body(&ci, d, rl), TC_CART_OK);
    CHECK(memcmp(d, r, rl) == 0);
    g_free(d);
    if (rl > 0) { d = g_new(rl - 1); CHECK_ERR(tc_cart_body(&ci, d, rl - 1), TC_CART_NO_ROOM); g_free(d); }
    free(c); free(r);
}

static void test_roundtrip(void) {
    roundtrip("lua.t9", "hello.lua", TC_CART_LUA, "example", "", EXAMPLE_RU, 1);
    roundtrip("lua_raw.t9", "hello.lua", TC_CART_LUA, "example", "", EXAMPLE_RU, 0);
    roundtrip("wasm.t9", "prog.wasm", TC_CART_WASM, "sample", "", "Sample", 1);
    roundtrip("data.t9", "rom.bin", TC_CART_DATA, "", "chip8", "Pong ROM", 1);
    roundtrip("noise.t9", "noise.bin", TC_CART_WASM, "noise", "", "Noise", 0);
    roundtrip("empty.t9", "empty.bin", TC_CART_DATA, "", "chip8", "Empty", 0);
}

static const uint8_t GOLD_STORED[] = {
    0x54,0x43,0x52,0x54, 0x01, 0x02, 0x00, 0x00, 0x01,0x00, 0x1f,0x00, 0x0c,0,0,0, 0x0c,0,0,0,
    0xa0,0x7b,0x4d,0x9f, 0x02,'H','i', 0x00, 0x02,'h','i', 'p','r','i','n','t','(','"','h','i','"',')','\n'};
static const uint8_t GOLD_DEFLATE[] = {
    0x54,0x43,0x52,0x54, 0x01, 0x02, 0x01, 0x00, 0x01,0x00, 0x1f,0x00, 0x11,0,0,0, 0x60,0,0,0,
    0x5c,0x04,0x23,0x4c, 0x02,'H','i', 0x00, 0x02,'h','i',
    0x2b,0x28,0xca,0xcc,0x2b,0xd1,0x50,0xca,0xc8,0x54,0xd2,0xe4,0x2a,0xa0,0x01,0x1b,0x00};

static void golden(const uint8_t *g, uint32_t n, uint32_t raw_len, uint32_t body_len, int deflate) {
    tc_cart_info ci;
    CHECK_ERR(tc_cart_parse(g, n, &ci), TC_CART_OK);
    CHECK_ERR(ci.type, TC_CART_LUA);
    CHECK_ERR(ci.header_len, 31);
    CHECK_ERR(ci.body_len, body_len);
    CHECK_ERR(ci.raw_len, raw_len);
    CHECK_ERR(ci.total_len, n);
    CHECK_ERR(ci.min_engine, 1);
    CHECK_ERR(ci.flags & TC_CART_FLAG_DEFLATE, deflate);
    CHECK(strcmp(ci.name, "Hi") == 0 && strcmp(ci.id, "hi") == 0 && ci.target[0] == 0);
    uint8_t *d = g_new(raw_len);
    CHECK_ERR(tc_cart_body(&ci, d, raw_len), TC_CART_OK);
    CHECK(memcmp(d, "print(\"hi\")\n", 12) == 0);
    if (raw_len == 96) for (int i = 0; i < 8; i++) CHECK(memcmp(d + 12 * i, "print(\"hi\")\n", 12) == 0);
    g_free(d);
}

static void test_golden(void) {
    golden(GOLD_STORED, sizeof GOLD_STORED, 12, 12, 0);
    golden(GOLD_DEFLATE, sizeof GOLD_DEFLATE, 96, 17, 1);
}

static void test_stream_shorter_than_body(void) {
    uint8_t m[sizeof GOLD_DEFLATE + 1], raw[96], *d = g_new(96);
    memcpy(m, GOLD_DEFLATE, sizeof GOLD_DEFLATE);
    m[sizeof GOLD_DEFLATE] = 0;
    m[12] = 18;
    for (int i = 0; i < 8; i++) memcpy(raw + 12 * i, "print(\"hi\")\n", 12);
    memset(m + 20, 0, 4);
    uint32_t crc = tc_crc32_update(tc_crc32_update(0, m, 31), raw, 96);
    memcpy(m + 20, &crc, 4);
    tc_cart_info ci;
    CHECK_ERR(tc_cart_parse(m, sizeof m, &ci), TC_CART_OK);
    CHECK_ERR(tc_cart_body(&ci, d, 96), TC_CART_INFLATE);
    m[12] = 17;
    CHECK_ERR(tc_cart_parse(m, sizeof m, &ci), TC_CART_OK);
    CHECK_ERR(tc_cart_body(&ci, d, 96), TC_CART_CRC);
    g_free(d);
}

static void test_prefixes(const uint8_t *c, uint32_t n) {
    tc_cart_info ci;
    tc_cart_info full;
    CHECK_ERR(tc_cart_parse(c, n, &full), TC_CART_OK);
    for (uint32_t k = 0; k < n; k++) {
        CHECK_ERR(tc_cart_parse(c, k, &ci), k < 4 ? TC_CART_BAD_MAGIC : TC_CART_TRUNCATED);
        if (k < full.header_len) CHECK_ERR(tc_cart_parse_header(c, k, &ci), k < 4 ? TC_CART_BAD_MAGIC : TC_CART_TRUNCATED);
        else {
            CHECK_ERR(tc_cart_parse_header(c, k, &ci), TC_CART_OK);
            CHECK(ci.body == NULL && ci.total_len == full.total_len);
            uint8_t d[1];
            CHECK_ERR(tc_cart_body(&ci, d, 1), TC_CART_TRUNCATED);
        }
    }
}

static void test_corruption(void) {
    uint32_t n;
    uint8_t *c = load_file("lua.t9", &n);
    tc_cart_info ci;
    uint8_t *d = g_new(4096);
    test_prefixes(c, n);
    uint8_t *m = malloc(n + 8);
    memcpy(m, c, n);
#define MUT(off, val, want) do { uint8_t o_ = m[off]; m[off] = (val); CHECK_ERR(tc_cart_parse(m, n, &ci), want); m[off] = o_; } while (0)
    MUT(0, 'X', TC_CART_BAD_MAGIC);
    MUT(4, 0, TC_CART_BAD_FIELD);
    MUT(4, 2, TC_CART_TOO_NEW);
    MUT(5, 0, TC_CART_BAD_FIELD);
    MUT(5, 4, TC_CART_TOO_NEW);
    MUT(5, 255, TC_CART_TOO_NEW);
    MUT(6, 8, TC_CART_TOO_NEW);
    MUT(6, 0x80 | 1, TC_CART_TOO_NEW);
    MUT(7, 0xff, TC_CART_OK);
    MUT(8, 2, TC_CART_TOO_NEW);
    MUT(9, 1, TC_CART_TOO_NEW);
    MUT(10, 26, TC_CART_BAD_FIELD);
    MUT(10, m[10] + 1, TC_CART_BAD_FIELD);
    MUT(24, 65, TC_CART_BAD_FIELD);
    MUT(24, 0xff, TC_CART_BAD_FIELD);
    MUT(25, 0x07, TC_CART_BAD_FIELD);
    MUT(25, 0xc0, TC_CART_BAD_FIELD);
    uint32_t flips[] = {7, 8, 25 + 1, 20, 21, 23};
    for (unsigned i = 0; i < sizeof flips / sizeof *flips; i++) {
        uint8_t o = m[flips[i]];
        m[flips[i]] ^= 0x01;
        CHECK_ERR(tc_cart_parse(m, n, &ci), TC_CART_OK);
        CHECK_ERR(tc_cart_body(&ci, d, 4096), TC_CART_CRC);
        m[flips[i]] = o;
    }
    for (int delta = -1; delta <= 1; delta += 2) {
        m[16] += delta;
        CHECK_ERR(tc_cart_parse(m, n, &ci), TC_CART_OK);
        CHECK_ERR(tc_cart_body(&ci, d, 4096), TC_CART_INFLATE);
        m[16] -= delta;
    }
    memset(m + n, 0xEE, 8);
    CHECK_ERR(tc_cart_parse(m, n + 8, &ci), TC_CART_OK);
    CHECK_ERR(ci.total_len, n);
    CHECK_ERR(tc_cart_body(&ci, d, 4096), TC_CART_OK);
    CHECK_ERR(tc_cart_parse(m, n, &ci), TC_CART_OK);
    uint32_t ref_n = ci.raw_len;
    uint8_t *ref = malloc(ref_n);
    CHECK_ERR(tc_cart_body(&ci, ref, ref_n), TC_CART_OK);
    for (uint32_t i = ci.header_len; i < n; i++) {
        for (int bit = 0; bit < 8; bit += 7) {
            m[i] ^= (uint8_t)(1u << bit);
            int e = tc_cart_parse(m, n, &ci) ? -1 : tc_cart_body(&ci, d, 4096);
            /* Deflate has redundant encodings, so OK is allowed only when the original body is reproduced. */
            CHECK(e == TC_CART_CRC || e == TC_CART_INFLATE || (e == TC_CART_OK && memcmp(d, ref, ref_n) == 0));
            m[i] ^= (uint8_t)(1u << bit);
        }
    }
    CHECK_ERR(tc_cart_parse(m, n, &ci), TC_CART_OK);
    ci.body_len /= 2;
    CHECK_ERR(tc_cart_body(&ci, d, 4096), TC_CART_INFLATE);
    g_free(d); free(ref); free(m); free(c);
    c = load_file("lua_raw.t9", &n);
    CHECK_ERR(tc_cart_parse(c, n, &ci), TC_CART_OK);
    d = g_new(ci.raw_len);
    for (uint32_t i = ci.header_len; i < n; i += 97) {
        c[i] ^= 0x10;
        CHECK_ERR(tc_cart_body(&ci, d, ci.raw_len), TC_CART_CRC);
        c[i] ^= 0x10;
    }
    g_free(d); free(c);
}

static void test_min_engine(void) {
    uint32_t n;
    tc_cart_info ci;
    uint8_t *c = load_file("min2.t9", &n);
    CHECK_ERR(tc_cart_parse(c, n, &ci), TC_CART_TOO_NEW);
    CHECK_ERR(tc_cart_parse_header(c, n, &ci), TC_CART_TOO_NEW);
    free(c);
    CHECK(strcmp(tc_cart_err_name(TC_CART_CRC), "TC_CART_CRC") == 0);
    CHECK(strcmp(tc_cart_err_name(99), "TC_CART_UNKNOWN") == 0);
}

int main(void) {
    test_roundtrip();
    test_golden();
    test_stream_shorter_than_body();
    test_corruption();
    test_min_engine();
    test_cart_fields();
    test_cart_opens();
    test_cart_file();
    test_inflate_all();
    test_dict();
    if (cart_failures) { printf("test_cart: %d failure(s)\n", cart_failures); return 1; }
    printf("test_cart: all tests passed\n");
    return 0;
}
