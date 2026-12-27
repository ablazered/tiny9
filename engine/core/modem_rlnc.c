/* Gauss-Jordan elimination over GF(256), rows kept reduced and indexed by pivot column. */
#include "modem_rlnc.h"
#include "modem_fec.h"
#include "cart.h"
#include "tc.h"

uint32_t tc_rlnc_bytes(uint32_t k, uint32_t d) { return k * (k + d); }

int tc_rlnc_init(tc_rlnc *r, const tc_pkt *first, uint8_t *buf, uint32_t cap) {
    if (first->k == 0 || first->k > TC_RLNC_KMAX || first->dl == 0 || first->len < 4 ||
        first->len > (uint32_t)first->k * first->dl || cap < tc_rlnc_bytes(first->k, first->dl)) return -1;
    tc_gf_init();
    memset(r, 0, sizeof *r);
    r->rows = buf;
    r->len = first->len;
    r->sid = first->sid;
    r->k = first->k;
    r->d = first->dl;
    return 0;
}

int tc_rlnc_matches(const tc_rlnc *r, const tc_pkt *p) {
    return p->sid == r->sid && p->k == r->k && p->len == r->len && p->dl == r->d;
}

#define BIT(a, i) ((a)[(i) >> 3] & (1u << ((i) & 7)))

static void axpy(uint8_t *dst, const uint8_t *src, uint8_t c, uint32_t from, uint32_t n) {
    unsigned lc = tc_gf_log[c];
    for (uint32_t i = from; i < n; i++)
        if (src[i]) dst[i] ^= tc_gf_exp[lc + tc_gf_log[src[i]]];
}

int tc_rlnc_add(tc_rlnc *r, uint16_t idx, const uint8_t *data) {
    uint32_t k = r->k, w = k + r->d;
    if (r->rank == k || r->packed) return r->rank;
    if (idx < TC_RLNC_SEEN) {
        if (BIT(r->seen, idx)) return r->rank;
        r->seen[idx >> 3] |= (uint8_t)(1u << (idx & 7));
    }
    uint32_t free_col = 0;
    while (BIT(r->have, free_col)) free_col++;
    uint8_t *row = r->rows + free_col * w;
    memset(row, 0, k);
    if (idx < k) {
        row[idx] = 1;
    } else {
        tc_pcg pg;
        tc_pcg_seed(&pg, (uint64_t)r->sid << 16 | idx, 54u);     /* The packet format fixes this random sequence, including the generator and its seeding. */
        for (uint32_t j = 0; j < k; j++) row[j] = (uint8_t)tc_pcg_next(&pg);
    }
    memcpy(row + k, data, r->d);
    for (uint32_t c = 0; c < k; c++)
        if (row[c] && BIT(r->have, c)) axpy(row, r->rows + c * w, row[c], c, w);
    uint32_t p = 0;
    while (p < k && row[p] == 0) p++;
    if (p == k) return r->rank;
    uint8_t iv = tc_gf_inv(row[p]);
    row[p] = 1;
    for (uint32_t i = p + 1; i < w; i++) row[i] = tc_gf_mul(row[i], iv);
    for (uint32_t c = 0; c < k; c++) {
        uint8_t *o = r->rows + c * w;
        if (BIT(r->have, c) && o[p]) axpy(o, row, o[p], p, w);
    }
    memmove(r->rows + p * w, row, w);
    r->have[p >> 3] |= (uint8_t)(1u << (p & 7));
    return ++r->rank;
}

int tc_rlnc_finish(tc_rlnc *r, const uint8_t **cart, uint32_t *cart_len) {
    if (r->rank < r->k) return 1;
    uint32_t k = r->k, d = r->d, w = k + d;
    if (!r->packed) {
        for (uint32_t c = 0; c < k; c++) memmove(r->rows + c * d, r->rows + c * w + k, d);
        r->packed = 1;
    }
    uint32_t n = r->len - 4;
    const uint8_t *t = r->rows + n;
    if (tc_crc32_update(0, r->rows, n) != ((uint32_t)t[0] | (uint32_t)t[1] << 8 | (uint32_t)t[2] << 16 | (uint32_t)t[3] << 24)) return -1;
    *cart = r->rows;
    *cart_len = n;
    return 0;
}
