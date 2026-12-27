/* End-to-end test: output of the Python encoder is decoded back to the cart while packets are damaged and dropped. */
#include "modem_test.h"
#include "modem_rlnc.h"
#include "modem_fec.h"
#include "cart.h"

static uint8_t *load(const char *name, long *n) {
    char path[128];
    snprintf(path, sizeof path, "build/modem/%s", name);
    FILE *f = fopen(path, "rb");
    if (!f) { printf("FAIL cannot open %s\n", path); modem_failures++; *n = 0; return calloc(1, 1); }
    fseek(f, 0, SEEK_END);
    *n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)*n + 1);
    if (fread(b, 1, (size_t)*n, f) != (size_t)*n) modem_failures++;
    fclose(f);
    return b;
}

typedef struct { int sent, dropped, bad_sid, rs_fail, erased, other_seg; } stats;

static int damage(uint8_t *cw, uint8_t *rel, int n, int p, stats *st) {
    uint32_t mode = trnd_n(8);
    memset(rel, 255, (size_t)n);
    if (mode == 0) { st->dropped++; return 0; }
    if (mode <= 2) {
        for (int e = (int)trnd_n((uint32_t)p / 2 + 1); e > 0; e--) cw[trnd_n((uint32_t)n)] ^= (uint8_t)(1 + trnd_n(255));
    } else if (mode == 3) {
        for (int e = 0; e < p - 8; e++) { int q = (int)trnd_n((uint32_t)n); cw[q] ^= (uint8_t)(1 + trnd_n(255)); rel[q] = (uint8_t)trnd_n(8); }
        cw[trnd_n((uint32_t)n)] ^= 0x5A; cw[trnd_n((uint32_t)n)] ^= 0xA5;
        st->erased++;
    }
    return 1;
}

static void run_profile(const char *file, const uint8_t *cart, long cart_len) {
    long n;
    uint8_t *d = load(file, &n);
    int pc = d[0], pl = tc_pkt_len(pc), p = tc_pkt_parity(pc);
    long at = 1;
    tc_rlnc r;
    uint8_t *rows = NULL;
    int have = 0, segs = 0;
    stats st = {0};
    uint8_t stream[8 * TC_PKT_MAX + 306], gb[306], rel[TC_PKT_MAX];
    while (at + 3 <= n) {
        tc_seg_hdr h;
        CHECK_EQ(tc_seg_hdr_parse(d + at, &h), 0);
        int bsym = tc_seg_bsym(h.profile), gbytes = 6 * bsym, ng = tc_seg_groups(h.profile, h.pc, h.np);
        CHECK_EQ(h.pc, pc); CHECK_EQ(h.segno, segs & 255);
        at += 3;
        for (int g = 0; g < ng; g++, at += gbytes) {
            tc_grp_deinterleave(d + at, gb, bsym);
            tc_grp_dewhiten(gb, gbytes, g);
            memcpy(stream + g * gbytes, gb, (size_t)gbytes);
        }
        segs++;
        for (int i = 0; i < h.np; i++) {
            uint8_t *cw = stream + i * pl;
            tc_pkt pk;
            st.sent++;
            if (!damage(cw, rel, pl, p, &st)) continue;
            if (tc_pkt_decode(cw, pc, rel, &pk) < 0) { st.rs_fail++; continue; }
            if (!have) {
                rows = malloc(tc_rlnc_bytes(pk.k, pk.dl));
                CHECK_EQ(tc_rlnc_init(&r, &pk, rows, tc_rlnc_bytes(pk.k, pk.dl)), 0);
                have = 1;
            }
            if (!tc_rlnc_matches(&r, &pk)) { st.bad_sid++; continue; }
            tc_rlnc_add(&r, pk.idx, pk.data);
        }
    }
    const uint8_t *out;
    uint32_t len;
    CHECK(have);
    CHECK_EQ(tc_rlnc_finish(&r, &out, &len), 0);
    CHECK_EQ(len, cart_len);
    CHECK(memcmp(out, cart, (size_t)cart_len) == 0);
    tc_cart_info ci;
    CHECK_EQ(tc_cart_parse(out, len, &ci), TC_CART_OK);
    CHECK(st.dropped > 0 && st.erased > 0 && st.rs_fail == 0 && st.bad_sid == 0);
    printf("modem e2e %s: %d segments, %d packets (%d lost, %d with flagged bytes), K = %d, cart %u bytes recovered\n",
           file, segs, st.sent, st.dropped, st.erased, r.k, len);
    free(rows);
    free(d);
}

void test_modem_e2e(void) {
    long cart_len;
    uint8_t *cart = load("e2e_cart.bin", &cart_len);
    run_profile("e2e_F.bin", cart, cart_len);
    run_profile("e2e_A.bin", cart, cart_len);
    free(cart);
}
