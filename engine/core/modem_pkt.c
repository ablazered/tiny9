#include "modem_pkt.h"
#include "modem_fec.h"
#include "tc.h"

int tc_pkt_parity(int pc) { return (pc < 0 || pc > 7) ? -1 : 16 * (pc + 1); }
int tc_pkt_dl(int pc) { int p = tc_pkt_parity(pc); return p < 0 ? -1 : (244 - p < 200 ? 244 - p : 200); }
int tc_pkt_len(int pc) { int p = tc_pkt_parity(pc); return p < 0 ? -1 : TC_PKT_HDR + tc_pkt_dl(pc) + 2 + p; }

static uint32_t le(const uint8_t *p, int n) {
    uint32_t v = 0;
    while (n--) v = (v << 8) | p[n];
    return v;
}

int tc_pkt_parse(const uint8_t *cw, int pc, tc_pkt *out) {
    int dl = tc_pkt_dl(pc);
    if (dl < 0) return -1;
    if (tc_crc16(cw, (uint32_t)(TC_PKT_HDR + dl)) != le(cw + TC_PKT_HDR + dl, 2)) return -1;
    uint32_t len = le(cw + 6, 3);
    if (len < 4 || (len + (uint32_t)dl - 1) / (uint32_t)dl != le(cw + 2, 2)) return -1;
    out->sid = (uint16_t)le(cw, 2);
    out->k = (uint16_t)le(cw + 2, 2);
    out->idx = (uint16_t)le(cw + 4, 2);
    out->len = len;
    out->dl = (uint16_t)dl;
    out->data = cw + TC_PKT_HDR;
    return 0;
}

int tc_pkt_decode(uint8_t *cw, int pc, const uint8_t *rel, tc_pkt *out) {
    int n = tc_pkt_len(pc), p = tc_pkt_parity(pc);
    if (n < 0) return -1;
    uint8_t work[TC_PKT_MAX], er[TC_RS_PMAX], used[TC_PKT_MAX];
    for (int attempt = 0; attempt < 3; attempt++) {
        int ne = attempt == 0 ? 0 : attempt == 1 ? p / 2 : p - 4;
        if (ne > 0 && !rel) break;
        memcpy(work, cw, (size_t)n);
        memset(used, 0, (size_t)n);
        for (int e = 0; e < ne; e++) {
            int best = -1;
            for (int i = 0; i < n; i++) if (!used[i] && (best < 0 || rel[i] < rel[best])) best = i;
            used[best] = 1;
            er[e] = (uint8_t)best;
        }
        if (tc_rs_decode(work, n, p, er, ne) < 0 || tc_pkt_parse(work, pc, out) < 0) continue;
        memcpy(cw, work, (size_t)n);
        out->data = cw + TC_PKT_HDR;
        return 0;
    }
    return -1;
}

int tc_seg_hdr_parse(const uint8_t w[3], tc_seg_hdr *h) {
    if ((w[0] & 1) || tc_crc8(w, 2) != w[2]) return -1;
    h->profile = w[0] >> 7;
    h->pc = (w[0] >> 4) & 7;
    h->np = (uint8_t)(((w[0] >> 1) & 7) + 1);
    h->segno = w[1];
    return 0;
}

int tc_seg_bsym(int profile) { return profile == 0 ? 26 : profile == 1 ? 51 : -1; }

int tc_seg_groups(int profile, int pc, int np) {
    int gb = TC_SEG_SYMS * tc_seg_bsym(profile), pl = tc_pkt_len(pc);
    if (gb < 0 || pl < 0 || np < 1) return -1;
    return (np * pl + gb - 1) / gb;
}

void tc_grp_deinterleave(const uint8_t *sym, uint8_t *out, int bsym) {
    uint32_t gb = (uint32_t)(TC_SEG_SYMS * bsym);
    for (uint32_t j = 0; j < gb; j++) {
        uint32_t s = (j * 37u) % gb;
        out[j] = sym[(s % TC_SEG_SYMS) * (uint32_t)bsym + s / TC_SEG_SYMS];
    }
}

void tc_grp_dewhiten(uint8_t *grp, int gbytes, int group) {
    uint32_t from = (uint32_t)group * (uint32_t)gbytes, to = from + (uint32_t)gbytes, w = 0;
    tc_pcg pg;
    tc_pcg_seed(&pg, 0x5CA, 55);
    for (uint32_t i = 0; i < to; i += 4) {
        w = tc_pcg_next(&pg);
        for (uint32_t b = 0; b < 4; b++)
            if (i + b >= from && i + b < to) grp[i + b - from] ^= (uint8_t)(w >> (8 * b));
    }
}
