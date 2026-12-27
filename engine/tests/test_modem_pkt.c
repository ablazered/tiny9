#include "modem_test.h"
#include "modem_pkt.h"
#include "modem_fec.h"
#include "tc.h"
#include "modem_vectors.h"

static void packet_vectors(void) {
    CHECK_EQ(tc_pkt_parity(V_PK_PC), 64);
    CHECK_EQ(tc_pkt_dl(V_PK_PC), V_PK_DL);
    int n = tc_pkt_len(V_PK_PC);
    CHECK_EQ(n, 255);
    CHECK_EQ(tc_pkt_len(0), 227);
    CHECK_EQ(tc_pkt_len(1), 243);
    CHECK_EQ(tc_pkt_len(2), 255);
    CHECK_EQ(tc_pkt_len(8), -1);
    CHECK_EQ(tc_pkt_dl(-1), -1);
    for (int i = 0; i < V_PK_COUNT; i++) {
        uint8_t cw[TC_PKT_MAX];
        tc_pkt p;
        memcpy(cw, V_PK[i], (size_t)n);
        CHECK_EQ(tc_pkt_parse(cw, V_PK_PC, &p), 0);
        CHECK_EQ(p.sid, V_PK_SID); CHECK_EQ(p.k, V_PK_K); CHECK_EQ(p.idx, V_PK_IDX[i]);
        CHECK_EQ(p.len, V_PK_LEN); CHECK_EQ(p.dl, V_PK_DL);
        CHECK(p.data == cw + TC_PKT_HDR);
        if (p.idx < V_PK_K)
            CHECK(memcmp(p.data, V_CART + (size_t)p.idx * V_PK_DL, p.idx == V_PK_K - 1 ? V_PK_LEN - 4 - (V_PK_K - 1) * V_PK_DL : V_PK_DL) == 0);
        for (int e = 0; e < 32; e++) cw[e * 7 + 1] ^= (uint8_t)(0x11 * (e + 1));
        CHECK_EQ(tc_pkt_decode(cw, V_PK_PC, NULL, &p), 0);
        CHECK(memcmp(cw, V_PK[i], (size_t)n) == 0 && p.idx == V_PK_IDX[i] && p.data == cw + TC_PKT_HDR);
        uint8_t rel[TC_PKT_MAX];
        memset(rel, 200, sizeof rel);
        for (int e = 0; e < 60; e++) { cw[e * 4] ^= 0xA5; rel[e * 4] = (uint8_t)(e % 7); }
        uint8_t damaged[TC_PKT_MAX];
        memcpy(damaged, cw, (size_t)n);
        CHECK_EQ(tc_pkt_decode(cw, V_PK_PC, NULL, &p), -1);
        CHECK(memcmp(cw, damaged, (size_t)n) == 0);
        CHECK_EQ(tc_pkt_decode(cw, V_PK_PC, rel, &p), 0);
        CHECK(memcmp(cw, V_PK[i], (size_t)n) == 0);
    }
    uint8_t cw[TC_PKT_MAX];
    tc_pkt p;
    memcpy(cw, V_PK[0], (size_t)n);
    cw[10] ^= 1;
    CHECK_EQ(tc_pkt_decode(cw, V_PK_PC, NULL, &p), 0);
    memcpy(cw, V_PK[0], (size_t)n);
    cw[2] ^= 1;
    CHECK_EQ(tc_pkt_parse(cw, V_PK_PC, &p), -1);
}

static void header_vectors(void) {
    for (int i = 0; i < V_HDR_CASES; i++) {
        tc_seg_hdr h;
        CHECK_EQ(tc_seg_hdr_parse(V_HDR[i].w, &h), 0);
        CHECK_EQ(h.profile, V_HDR[i].profile); CHECK_EQ(h.pc, V_HDR[i].pc);
        CHECK_EQ(h.np, V_HDR[i].np); CHECK_EQ(h.segno, V_HDR[i].segno);
        for (int bit = 0; bit < 24; bit++) {
            uint8_t w[3];
            memcpy(w, V_HDR[i].w, 3);
            w[bit / 8] ^= (uint8_t)(0x80 >> (bit % 8));
            CHECK_EQ(tc_seg_hdr_parse(w, &h), -1);
        }
    }
}

static void layout_vectors(void) {
    for (int c = 0; c < V_LAY_CASES; c++) {
        int gb = V_LAY[c].gbytes, bsym = gb / 6;
        CHECK_EQ(tc_seg_bsym(V_LAY[c].profile), bsym);
        uint8_t slots[306], sym[306], back[306];
        for (int j = 0; j < gb; j++) {
            int s = j * V_STRIDE % gb;
            if (j < 16) CHECK_EQ(s, V_LAY[c].slot16[j]);
            slots[s] = V_LAY[c].group[j];
        }
        for (int s = 0; s < gb; s++) sym[(s % 6) * bsym + s / 6] = slots[s];
        for (int q = 0; q < 16; q++) {
            CHECK_EQ(sym[q] >> 6, V_LAY[c].sym0_dibits16[q]);
            CHECK_EQ(sym[5 * bsym + bsym - 16 + q] & 3, V_LAY[c].sym5_dibits16[q]);
        }
        tc_grp_deinterleave(sym, back, bsym);
        CHECK(memcmp(back, V_LAY[c].group, (size_t)gb) == 0);
    }
    for (int i = 0; i < V_SEG_CASES; i++) {
        int profile = V_SEG[i][0], sym = profile ? 2560 : 280;
        int ng = tc_seg_groups(profile, V_SEG[i][1], V_SEG[i][2]);
        CHECK_EQ(4000 + sym * (2 + 7 * ng), V_SEG[i][3]);
    }
}

static void whiten_vectors(void) {
    uint8_t z[32] = {0};
    tc_grp_dewhiten(z, 32, 0);
    CHECK(memcmp(z, V_WHITEN32, 32) == 0);
    uint8_t d[156] = {0}, e[156 * 2] = {0};
    tc_grp_dewhiten(d, 156, 1);
    tc_grp_dewhiten(e, 156 * 2, 0);
    CHECK(memcmp(d, e + 156, 156) == 0);
    tc_grp_dewhiten(d, 156, 1);
    for (int i = 0; i < 156; i++) CHECK_EQ(d[i], 0);
    tc_srand_seq(0x7261, 56);
    for (int i = 0; i < 16; i++) CHECK_EQ(tc_rand(), V_TRAIN16[i]);
    tc_srand(42);
    for (int i = 0; i < 8; i++) CHECK_EQ(tc_rand(), V_PCG_OUT[i]);
}

void test_modem_pkt(void) {
    packet_vectors();
    header_vectors();
    layout_vectors();
    whiten_vectors();
}
