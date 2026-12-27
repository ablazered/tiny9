#include "modem_test.h"
#include "modem_fec.h"
#include "modem_pkt.h"
#include "cart.h"
#include "modem_vectors.h"

void rs_test_encode(const uint8_t *msg, int m, int p, uint8_t *cw) {
    uint8_t g[TC_RS_PMAX + 1] = {1};
    for (int i = 0; i < p; i++) {
        for (int j = i + 1; j >= 1; j--) g[j] = (uint8_t)(g[j - 1] ^ (j <= i ? tc_gf_mul(g[j], tc_gf_exp[i]) : 0));
        g[0] = tc_gf_mul(g[0], tc_gf_exp[i]);
    }
    memcpy(cw, msg, (size_t)m);
    memset(cw + m, 0, (size_t)p);
    for (int k = 0; k < m; k++) {
        uint8_t f = cw[k];
        if (f) for (int j = 1; j <= p; j++) cw[k + j] ^= tc_gf_mul(f, g[p - j]);
    }
    memcpy(cw, msg, (size_t)m);
}

static void gf_vectors(void) {
    tc_gf_init();
    for (size_t i = 0; i < sizeof V_GF_EXP / sizeof *V_GF_EXP; i++) CHECK_EQ(tc_gf_exp[V_GF_EXP_IDX[i]], V_GF_EXP[i]);
    for (size_t i = 0; i < sizeof V_GF_LOG / sizeof *V_GF_LOG; i++) CHECK_EQ(tc_gf_log[V_GF_LOG[i][0]], V_GF_LOG[i][1]);
    for (size_t i = 0; i < sizeof V_GF_MUL / sizeof *V_GF_MUL; i++)
        CHECK_EQ(tc_gf_mul((uint8_t)V_GF_MUL[i][0], (uint8_t)V_GF_MUL[i][1]), V_GF_MUL[i][2]);
    for (size_t i = 0; i < sizeof V_GF_INV / sizeof *V_GF_INV; i++) CHECK_EQ(tc_gf_inv((uint8_t)V_GF_INV[i][0]), V_GF_INV[i][1]);
    for (int a = 1; a < 256; a++) CHECK_EQ(tc_gf_mul((uint8_t)a, tc_gf_inv((uint8_t)a)), 1);
}

static void crc_vectors(void) {
    CHECK_EQ(tc_crc8(V_CRC_IN1, V_CRC_IN1_LEN), V_CRC1[0]);
    CHECK_EQ(tc_crc16(V_CRC_IN1, V_CRC_IN1_LEN), V_CRC1[1]);
    CHECK_EQ(tc_crc32_update(0, V_CRC_IN1, V_CRC_IN1_LEN), V_CRC1[2]);
    CHECK_EQ(tc_crc8(V_CRC_IN2, V_CRC_IN2_LEN), V_CRC2[0]);
    CHECK_EQ(tc_crc16(V_CRC_IN2, V_CRC_IN2_LEN), V_CRC2[1]);
    CHECK_EQ(tc_crc32_update(0, V_CRC_IN2, V_CRC_IN2_LEN), V_CRC2[2]);
}

static void rs_vectors(void) {
    for (int c = 0; c < V_RS_CASES; c++) {
        int p = V_RS_P[c], m = V_RS_MSG_LEN, n = m + p;
        uint8_t cw[TC_RS_NMAX];
        rs_test_encode(V_RS_MSG, m, p, cw);
        CHECK(memcmp(cw + m, V_RS_PAR[c], (size_t)p) == 0);
        memcpy(cw, V_RS_MSG, (size_t)m); memcpy(cw + m, V_RS_PAR[c], (size_t)p);
        CHECK_EQ(tc_rs_decode(cw, n, p, NULL, 0), 0);
        for (int i = 0; i < p / 2; i++) cw[i * 3] ^= (uint8_t)(i + 1);
        CHECK_EQ(tc_rs_decode(cw, n, p, NULL, 0), p / 2);
        CHECK(memcmp(cw, V_RS_MSG, (size_t)m) == 0 && memcmp(cw + m, V_RS_PAR[c], (size_t)p) == 0);
    }
}

static void make_packet(int pc, uint8_t *cw) {
    int dl = tc_pkt_dl(pc), p = tc_pkt_parity(pc);
    uint8_t msg[TC_PKT_MAX];
    for (int i = 0; i < TC_PKT_HDR + dl; i++) msg[i] = (uint8_t)trnd();
    uint32_t len = (uint32_t)dl * 3 - (uint32_t)trnd_n(dl);
    msg[2] = 3; msg[3] = 0; msg[6] = (uint8_t)len; msg[7] = (uint8_t)(len >> 8); msg[8] = 0;
    uint16_t c = tc_crc16(msg, (uint32_t)(TC_PKT_HDR + dl));
    msg[TC_PKT_HDR + dl] = (uint8_t)c; msg[TC_PKT_HDR + dl + 1] = (uint8_t)(c >> 8);
    rs_test_encode(msg, TC_PKT_HDR + dl + 2, p, cw);
}

static void corrupt(uint8_t *cw, int len, int n, uint8_t *pos) {
    uint8_t used[TC_RS_NMAX] = {0};
    for (int i = 0; i < n; i++) {
        int q;
        do q = (int)trnd_n((uint32_t)len); while (used[q]);
        used[q] = 1; pos[i] = (uint8_t)q;
        cw[q] ^= (uint8_t)(1 + trnd_n(255));
    }
}

static void rs_random(void) {
    int ok = 0, rejected = 0, miscorrected = 0, erased_ok = 0;
    for (int trial = 0; trial < 10000; trial++) {
        int pc = (int)trnd_n(8), p = tc_pkt_parity(pc), n = tc_pkt_len(pc);
        uint8_t orig[TC_PKT_MAX], cw[TC_PKT_MAX], er[TC_RS_PMAX];
        make_packet(pc, orig);
        memcpy(cw, orig, (size_t)n);
        int beyond = trial % 5 == 4;
        int ne = (int)trnd_n((uint32_t)p + 1);
        int ee = beyond ? (p - ne) / 2 + 1 + (int)trnd_n(4) : (int)trnd_n((uint32_t)(p - ne) / 2 + 1);
        if (ne + ee > n) ee = n - ne;
        uint8_t all[2 * TC_RS_PMAX];
        corrupt(cw, n, ne + ee, all);
        memcpy(er, all, (size_t)ne);
        for (int i = 0; i < ne; i++) if (trnd_n(4) == 0) cw[er[i]] = orig[er[i]];
        uint8_t before[TC_PKT_MAX];
        memcpy(before, cw, (size_t)n);
        int r = tc_rs_decode(cw, n, p, er, ne);
        if (!beyond) {
            CHECK(r >= 0 && memcmp(cw, orig, (size_t)n) == 0);
            CHECK(r <= ne + ee);
            ok++; erased_ok += ne > 0;
        } else if (r < 0) {
            CHECK(memcmp(cw, before, (size_t)n) == 0);
            rejected++;
        } else {
            tc_pkt pk;
            uint8_t again[TC_PKT_MAX];
            memcpy(again, cw, (size_t)n);
            CHECK_EQ(tc_rs_decode(again, n, p, NULL, 0), 0);
            if (memcmp(cw, orig, (size_t)n) != 0) { miscorrected++; CHECK(tc_pkt_parse(cw, pc, &pk) < 0); }
        }
    }
    CHECK(ok == 8000 && erased_ok > 5000 && rejected > 1500);
    printf("modem rs: %d decoded within limits, beyond limit %d rejected, %d miscorrected (caught by CRC16)\n",
           ok, rejected, miscorrected);
}

void test_modem_fec(void) {
    gf_vectors();
    crc_vectors();
    rs_vectors();
    rs_random();
}
