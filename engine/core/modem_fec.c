#include "modem_fec.h"

uint8_t tc_gf_exp[512], tc_gf_log[256];
static uint8_t gf_ready;

void tc_gf_init(void) {
    if (gf_ready) return;
    unsigned x = 1;
    for (int i = 0; i < 255; i++) {
        tc_gf_exp[i] = tc_gf_exp[i + 255] = (uint8_t)x;
        tc_gf_log[x] = (uint8_t)i;
        x <<= 1;
        if (x & 0x100u) x ^= 0x11Du;
    }
    gf_ready = 1;
}

static uint8_t mul(uint8_t a, uint8_t b) { return (a && b) ? tc_gf_exp[tc_gf_log[a] + tc_gf_log[b]] : 0; }
static uint8_t inv(uint8_t a) { return tc_gf_exp[255 - tc_gf_log[a]]; }

uint8_t tc_gf_mul(uint8_t a, uint8_t b) { tc_gf_init(); return mul(a, b); }
uint8_t tc_gf_inv(uint8_t a) { tc_gf_init(); return inv(a); }

static int syndromes(const uint8_t *cw, int n, int p, uint8_t *s) {
    int any = 0;
    for (int i = 0; i < p; i++) {
        uint8_t acc = 0;
        for (int k = 0; k < n; k++) acc = (uint8_t)(mul(acc, tc_gf_exp[i]) ^ cw[k]);
        s[i] = acc;
        any |= acc;
    }
    return any;
}

static uint8_t poly_eval(const uint8_t *c, int len, uint8_t x) {
    uint8_t v = 0;
    for (int j = len - 1; j >= 0; j--) v = (uint8_t)(mul(v, x) ^ c[j]);
    return v;
}

/* Berlekamp-Massey, started from the erasure locator (Blahut). Returns the degree bound L, or -1 if L exceeds p. c needs room for p + 1 coefficients. */
static int locator(const uint8_t *s, int n, int p, const uint8_t *erase, int ne, uint8_t *c) {
    uint8_t b[TC_RS_PMAX + 1], t[TC_RS_PMAX + 1];
    for (int j = 0; j <= p; j++) c[j] = 0;
    c[0] = 1;
    for (int e = 0; e < ne; e++) {
        uint8_t x = tc_gf_exp[n - 1 - erase[e]];
        for (int j = e + 1; j >= 1; j--) c[j] ^= mul(c[j - 1], x);
    }
    for (int j = 0; j <= p; j++) b[j] = c[j];
    int l = ne, m = 1;
    uint8_t bd = 1;
    for (int r = ne; r < p; r++) {
        uint8_t d = s[r];
        for (int j = 1; j <= l && j <= r; j++) d ^= mul(c[j], s[r - j]);
        if (d == 0) { m++; continue; }
        int grow = 2 * l <= r + ne;
        if (grow) for (int j = 0; j <= p; j++) t[j] = c[j];
        uint8_t k = mul(d, inv(bd));
        for (int j = 0; j + m <= p; j++) c[j + m] ^= mul(k, b[j]);
        if (!grow) { m++; continue; }
        l = r + 1 + ne - l;
        if (l > p) return -1;
        for (int j = 0; j <= p; j++) b[j] = t[j];
        bd = d;
        m = 1;
    }
    return l;
}

int tc_rs_decode(uint8_t *cw, int n, int p, const uint8_t *erase, int ne) {
    if (n <= p || n > TC_RS_NMAX || p < 1 || p > TC_RS_PMAX || ne < 0 || ne > p) return -1;
    tc_gf_init();
    for (int e = 0; e < ne; e++) if (erase[e] >= n) return -1;
    uint8_t s[TC_RS_PMAX], c[TC_RS_PMAX + 1], om[TC_RS_PMAX], pos[TC_RS_PMAX], val[TC_RS_PMAX];
    if (!syndromes(cw, n, p, s)) return 0;
    int l = locator(s, n, p, erase, ne, c);
    if (l < 0) return -1;
    for (int i = 0; i < l; i++) {
        uint8_t v = 0;
        for (int j = 0; j <= i; j++) v ^= mul(c[j], s[i - j]);
        om[i] = v;
    }
    int found = 0;
    for (int k = 0; k < n; k++) {
        int back = n - 1 - k;
        uint8_t xi = tc_gf_exp[(255 - back) % 255];
        if (poly_eval(c, l + 1, xi)) continue;
        if (found == l) return -1;
        uint8_t dv = 0, x2 = mul(xi, xi), pw = 1;
        for (int j = 1; j <= l; j += 2) { dv ^= mul(c[j], pw); pw = mul(pw, x2); }
        if (dv == 0) return -1;
        pos[found] = (uint8_t)k;
        val[found++] = mul(tc_gf_exp[back], mul(poly_eval(om, l, xi), inv(dv)));  /* Forney, fcr = 0 */
    }
    if (found != l) return -1;
    int changed = 0;
    for (int i = 0; i < found; i++) { cw[pos[i]] ^= val[i]; changed += val[i] != 0; }
    if (syndromes(cw, n, p, s)) {
        for (int i = 0; i < found; i++) cw[pos[i]] ^= val[i];
        return -1;
    }
    return changed;
}

uint8_t tc_crc8(const uint8_t *d, uint32_t n) {
    unsigned c = 0;
    while (n--) {
        c ^= *d++;
        for (int k = 0; k < 8; k++) c = (c & 0x80u) ? ((c << 1) ^ 0x07u) & 0xFFu : (c << 1) & 0xFFu;
    }
    return (uint8_t)c;
}

uint16_t tc_crc16(const uint8_t *d, uint32_t n) {
    unsigned c = 0xFFFFu;
    while (n--) {
        c ^= (unsigned)*d++ << 8;
        for (int k = 0; k < 8; k++) c = (c & 0x8000u) ? ((c << 1) ^ 0x1021u) & 0xFFFFu : (c << 1) & 0xFFFFu;
    }
    return (uint16_t)c;
}
