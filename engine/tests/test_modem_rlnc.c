#include "modem_test.h"
#include "modem_rlnc.h"
#include "modem_fec.h"
#include "cart.h"
#include "tc.h"
#include "modem_vectors.h"

#define KB 160
#define DB 200
static uint8_t obj[KB * DB], rows[KB * (KB + DB)], sym[DB];
static uint32_t objlen;

static void encode(const uint8_t *o, int k, int d, uint16_t sid, uint16_t idx, uint8_t *out) {
    if (idx < k) { memcpy(out, o + (size_t)idx * (size_t)d, (size_t)d); return; }
    memset(out, 0, (size_t)d);
    tc_srand((uint64_t)sid << 16 | idx);
    for (int j = 0; j < k; j++) {
        uint8_t c = (uint8_t)tc_rand();
        for (int i = 0; i < d; i++) out[i] ^= tc_gf_mul(c, o[(size_t)j * (size_t)d + (size_t)i]);
    }
}

static void make_object(int cart_len, uint8_t *cart_out) {
    memset(obj, 0, sizeof obj);
    for (int i = 0; i < cart_len; i++) obj[i] = (uint8_t)trnd();
    memcpy(cart_out, obj, (size_t)cart_len);
    uint32_t c = tc_crc32_update(0, obj, (uint32_t)cart_len);
    for (int i = 0; i < 4; i++) obj[cart_len + i] = (uint8_t)(c >> (8 * i));
    objlen = (uint32_t)cart_len + 4;
}

static tc_pkt first_pkt(uint16_t sid) {
    tc_pkt p = {sid, KB, 0, objlen, DB, NULL};
    return p;
}

static void coeff_vectors(void) {
    for (int c = 0; c < V_COEFF_CASES; c++) {
        tc_srand((uint64_t)V_COEFF[c].sid << 16 | V_COEFF[c].idx);
        for (int j = 0; j < V_COEFF_K; j++) CHECK_EQ((uint8_t)tc_rand(), V_COEFF[c].c[j]);
    }
}

static void python_packets(void) {
    int n = tc_pkt_len(V_PK_PC);
    static uint8_t cw[V_PK_COUNT][TC_PKT_MAX], buf[6 * (6 + 180)];
    tc_rlnc r;
    tc_pkt p;
    CHECK_EQ(V_PK_COUNT, V_PK_K);
    for (int i = 0; i < V_PK_COUNT; i++) {
        memcpy(cw[i], V_PK[i], (size_t)n);
        CHECK_EQ(tc_pkt_parse(cw[i], V_PK_PC, &p), 0);
        if (i == 0) CHECK_EQ(tc_rlnc_init(&r, &p, buf, sizeof buf - 1), -1);
        if (i == 0) CHECK_EQ(tc_rlnc_init(&r, &p, buf, sizeof buf), 0);
        CHECK(tc_rlnc_matches(&r, &p));
        int rank = tc_rlnc_add(&r, p.idx, p.data);
        if (i < V_PK_COUNT - 1) CHECK_EQ(rank, i + 1);
        CHECK_EQ(rank, r.rank);
        CHECK_EQ(tc_rlnc_add(&r, p.idx, p.data), rank);
    }
    const uint8_t *cart;
    uint32_t len;
    CHECK_EQ(r.rank, V_PK_K);
    CHECK_EQ(tc_rlnc_finish(&r, &cart, &len), 0);
    CHECK_EQ(len, V_CART_LEN);
    CHECK(memcmp(cart, V_CART, V_CART_LEN) == 0);
    CHECK_EQ(tc_crc32_update(0, cart, len), V_PK_CRC);
}

static void shuffle(uint16_t *a, int n) {
    for (int i = n - 1; i > 0; i--) { int j = (int)trnd_n((uint32_t)i + 1); uint16_t t = a[i]; a[i] = a[j]; a[j] = t; }
}

static int decode(uint16_t sid_enc, uint16_t sid_dec, const uint16_t *idx, int n, const uint8_t *cart, int cart_len, int expect) {
    tc_rlnc r;
    tc_pkt f = first_pkt(sid_dec);
    CHECK_EQ(tc_rlnc_init(&r, &f, rows, sizeof rows), 0);
    int used = 0;
    for (int i = 0; i < n && r.rank < KB; i++) {
        encode(obj, KB, DB, sid_enc, idx[i], sym);
        int before = r.rank;
        int rank = tc_rlnc_add(&r, idx[i], sym);
        CHECK(rank == before || rank == before + 1);
        used++;
    }
    const uint8_t *out;
    uint32_t len;
    int rc = tc_rlnc_finish(&r, &out, &len);
    CHECK_EQ(rc, expect);
    if (expect == 0) { CHECK_EQ(len, cart_len); CHECK(memcmp(out, cart, (size_t)cart_len) == 0); }
    return used;
}

static void big_decodes(void) {
    static uint8_t cart[KB * DB];
    static uint16_t idx[4 * KB];
    make_object(KB * DB - 10, cart);
    CHECK_EQ(objlen, 31994);
    int n = 0;
    for (int i = 0; i < KB; i++) idx[n++] = (uint16_t)i;
    shuffle(idx, n);
    CHECK_EQ(decode(0x1234, 0x1234, idx, n, cart, KB * DB - 10, 0), KB);
    n = 0;
    for (int i = 0; i < KB + 40; i++) idx[n++] = (uint16_t)(KB + i);
    int used = decode(0x1234, 0x1234, idx, n, cart, KB * DB - 10, 0);
    CHECK(used >= KB && used <= KB + 4);
    n = 0;
    for (int i = 0; i < 3 * KB / 2; i++) if (trnd_n(10) >= 3) idx[n++] = (uint16_t)i;
    shuffle(idx, n);
    decode(0xBEEF, 0xBEEF, idx, n, cart, KB * DB - 10, 0);
    n = 0;
    for (int i = 0; i < 2 * 200; i++) idx[n++] = (uint16_t)(2100 + (i % 200) * 5);
    decode(7, 7, idx, n, cart, KB * DB - 10, 0);
    n = 0;
    for (int i = 0; i < KB + 10; i++) idx[n++] = (uint16_t)(KB + i);
    decode(0x1234, 0x1235, idx, n, cart, 0, -1);
    n = 0;
    for (int i = 0; i < KB - 1; i++) idx[n++] = (uint16_t)i;
    decode(1, 1, idx, n, cart, 0, 1);
}

static void rules(void) {
    static uint8_t cart[KB * DB], one[8];
    tc_rlnc r;
    make_object(1000, cart);
    tc_pkt p = {5, 6, 0, objlen, 200, NULL};
    CHECK_EQ(tc_rlnc_init(&r, &p, rows, sizeof rows), 0);
    CHECK(tc_rlnc_matches(&r, &p));
    tc_pkt q = p; q.sid ^= 1; CHECK(!tc_rlnc_matches(&r, &q));
    q = p; q.k = 7; CHECK(!tc_rlnc_matches(&r, &q));
    q = p; q.len++; CHECK(!tc_rlnc_matches(&r, &q));
    q = p; q.dl = 180; CHECK(!tc_rlnc_matches(&r, &q));
    q = p; q.k = TC_RLNC_KMAX + 1; q.len = 4; CHECK_EQ(tc_rlnc_init(&r, &q, rows, sizeof rows), -1);
    q = p; q.k = 0; CHECK_EQ(tc_rlnc_init(&r, &q, rows, sizeof rows), -1);
    q = p; q.len = 6 * 200 + 1; CHECK_EQ(tc_rlnc_init(&r, &q, rows, sizeof rows), -1);
    q = p; CHECK_EQ(tc_rlnc_init(&r, &q, one, sizeof one), -1);
    CHECK_EQ(tc_rlnc_bytes(160, 200), 57600);
}

void test_modem_rlnc(void) {
    coeff_vectors();
    python_packets();
    rules();
    big_decodes();
}
