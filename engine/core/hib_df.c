/* Compressor. Stack use: 4 KB hash table and 6 KB of matches. */
#include <string.h>
#include "hib_df.h"
#include "hib_lz.h"

enum { HASH_BITS = 11, MIN_MATCH = 4, MAX_MATCH = 258, NONE = 0xFFFF, LSYMS = 286, DSYMS = 30, CSYMS = 19, MAX_MATCHES = TC_HIB_LZ_CHUNK / MIN_MATCH };
typedef struct { uint16_t pos, len, off; } match;
typedef struct { uint8_t *op, *end; uint32_t buf; int cnt, over; } bits;
typedef struct { uint8_t len[LSYMS]; uint16_t code[LSYMS]; } code;      /* The code bits are stored reversed for the LSB-first writer. */

static const uint16_t LBASE[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
static const uint8_t LEXT[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
static const uint16_t DBASE[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
static const uint8_t DEXT[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
static const uint8_t CORDER[CSYMS] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};

static uint32_t read32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint32_t hash4(const uint8_t *p) { return (read32(p) * 2654435761u) >> (32 - HASH_BITS); }

static void put(bits *b, uint32_t v, int n) {
    b->buf |= v << b->cnt;
    b->cnt += n;
    while (b->cnt >= 8) {
        if (b->op >= b->end) { b->over = 1; b->buf = 0; b->cnt = 0; return; }
        *b->op++ = (uint8_t)b->buf;
        b->buf >>= 8;
        b->cnt -= 8;
    }
}

static int sym_of(const uint16_t *base, int n, uint32_t v) { int s = n - 1; while (base[s] > v) s--; return s; }

static void lengths(const uint32_t *freq, int n, int maxbits, uint8_t *len) {
    uint16_t order[LSYMS];
    uint32_t w[2 * LSYMS];
    uint16_t parent[2 * LSYMS], depth[2 * LSYMS];
    int used = 0;
    memset(len, 0, (size_t)n);
    for (int s = 0; s < n; s++) {
        if (!freq[s]) continue;
        int k = used++;
        while (k > 0 && freq[order[k - 1]] > freq[s]) { order[k] = order[k - 1]; k--; }
        order[k] = (uint16_t)s;
    }
    if (!used) return;
    if (used == 1) { len[order[0]] = 1; return; }
    for (int i = 0; i < used; i++) w[i] = freq[order[i]];
    for (;;) {
        int lp = 0, ip = used, nodes = used;
        for (int made = 0; made < used - 1; made++) {
            int pick[2];
            for (int t = 0; t < 2; t++) pick[t] = lp < used && (ip >= nodes || w[lp] <= w[ip]) ? lp++ : ip++;
            w[nodes] = w[pick[0]] + w[pick[1]];
            parent[pick[0]] = parent[pick[1]] = (uint16_t)nodes++;
        }
        int deep = 0;
        depth[nodes - 1] = 0;
        for (int i = nodes - 2; i >= 0; i--) depth[i] = (uint16_t)(depth[parent[i]] + 1);
        for (int i = 0; i < used; i++) if (depth[i] > deep) deep = depth[i];
        if (deep <= maxbits) break;
        for (int i = 0; i < used; i++) w[i] = (w[i] + 1) >> 1;
    }
    for (int i = 0; i < used; i++) len[order[i]] = (uint8_t)depth[i];
}

static void assign(code *c, int n) {
    uint16_t count[16] = {0}, next[16];
    for (int s = 0; s < n; s++) count[c->len[s]]++;
    count[0] = 0;
    uint32_t v = 0;
    for (int l = 1; l < 16; l++) { v = (v + count[l - 1]) << 1; next[l] = (uint16_t)v; }
    for (int s = 0; s < n; s++) {
        const int l = c->len[s];
        uint32_t k = l ? next[l]++ : 0, r = 0;
        for (int i = 0; i < l; i++, k >>= 1) r = (r << 1) | (k & 1);
        c->code[s] = (uint16_t)r;
    }
}

static void put_sym(bits *b, const code *c, int s) { put(b, c->code[s], c->len[s]); }

uint32_t tc_hib_df_pack(uint8_t *dst, const uint8_t *src, uint32_t n) {
    uint16_t head[1 << HASH_BITS];
    match m[MAX_MATCHES];
    uint32_t lf[LSYMS] = {0}, df[DSYMS] = {0}, cf[CSYMS] = {0};
    int nm = 0;
    memset(head, 0xFF, sizeof head);
    for (uint32_t i = 0; i + MIN_MATCH <= n;) {
        const uint32_t h = hash4(src + i), cand = head[h];
        head[h] = (uint16_t)i;
        if (cand == NONE || read32(src + cand) != read32(src + i)) { i++; continue; }
        uint32_t len = MIN_MATCH;
        while (i + len < n && len < MAX_MATCH && src[cand + len] == src[i + len]) len++;
        m[nm++] = (match){ (uint16_t)i, (uint16_t)len, (uint16_t)(i - cand) };
        i += len;
    }
    for (uint32_t i = 0, k = 0; i < n; i++) {
        if (k < (uint32_t)nm && m[k].pos == i) { i += m[k].len - 1; k++; continue; }
        lf[src[i]]++;
    }
    for (int k = 0; k < nm; k++) { lf[257 + sym_of(LBASE, 29, m[k].len)]++; df[sym_of(DBASE, 30, m[k].off)]++; }
    lf[256] = 1;
    code lc, dc, cc;
    lengths(lf, LSYMS, 15, lc.len);
    lengths(df, DSYMS, 15, dc.len);
    int hlit = LSYMS, hdist = DSYMS;
    while (lc.len[hlit - 1] == 0) hlit--;
    while (hdist > 1 && dc.len[hdist - 1] == 0) hdist--;
    if (!dc.len[0] && hdist == 1) dc.len[0] = 1;                 /* Without any match, send one distance code. Decoders accept a single distance code. */
    uint8_t seq[LSYMS + DSYMS], rle[LSYMS + DSYMS][2];
    int nr = 0;
    memcpy(seq, lc.len, (size_t)hlit);
    memcpy(seq + hlit, dc.len, (size_t)hdist);
    const int ns = hlit + hdist;
    for (int i = 0; i < ns;) {
        int run = 1;
        while (i + run < ns && seq[i + run] == seq[i]) run++;
        if (seq[i] == 0 && run >= 3) {
            const int r = run > 138 ? 138 : run;
            rle[nr][0] = r >= 11 ? 18 : 17; rle[nr++][1] = (uint8_t)(r >= 11 ? r - 11 : r - 3);
            i += r;
        } else if (seq[i] && run >= 4) {
            rle[nr][0] = seq[i]; rle[nr++][1] = 0;
            const int r = run - 1 > 6 ? 6 : run - 1;
            rle[nr][0] = 16; rle[nr++][1] = (uint8_t)(r - 3);
            i += 1 + r;
        } else { rle[nr][0] = seq[i]; rle[nr++][1] = 0; i++; }
    }
    for (int i = 0; i < nr; i++) cf[rle[i][0]]++;
    {   /* The code-length code must be complete, so at least two symbols are needed. */
        int used = 0;
        for (int s = 0; s < CSYMS; s++) used += cf[s] != 0;
        for (int s = 0; used < 2 && s < CSYMS; s++) if (!cf[s]) { cf[s] = 1; used++; }
    }
    lengths(cf, CSYMS, 7, cc.len);
    assign(&lc, LSYMS); assign(&dc, DSYMS); assign(&cc, CSYMS);
    int hclen = CSYMS;
    while (hclen > 4 && cc.len[CORDER[hclen - 1]] == 0) hclen--;
    bits b = { dst, dst + n, 0, 0, 0 };
    put(&b, 1, 1); put(&b, 2, 2);
    put(&b, (uint32_t)(hlit - 257), 5); put(&b, (uint32_t)(hdist - 1), 5); put(&b, (uint32_t)(hclen - 4), 4);
    for (int i = 0; i < hclen; i++) put(&b, cc.len[CORDER[i]], 3);
    for (int i = 0; i < nr; i++) {
        const int s = rle[i][0];
        put_sym(&b, &cc, s);
        if (s == 16) put(&b, rle[i][1], 2); else if (s == 17) put(&b, rle[i][1], 3); else if (s == 18) put(&b, rle[i][1], 7);
    }
    uint32_t i = 0;
    for (int k = 0; k <= nm && !b.over; k++) {
        for (const uint32_t stop = k < nm ? m[k].pos : n; i < stop; i++) put_sym(&b, &lc, src[i]);
        if (k == nm) break;
        const int ls = sym_of(LBASE, 29, m[k].len), ds = sym_of(DBASE, 30, m[k].off);
        put_sym(&b, &lc, 257 + ls); put(&b, m[k].len - LBASE[ls], LEXT[ls]);
        put_sym(&b, &dc, ds); put(&b, m[k].off - DBASE[ds], DEXT[ds]);
        i += m[k].len;
    }
    put_sym(&b, &lc, 256);
    if (b.cnt) put(&b, 0, 8 - b.cnt);
    return b.over || (uint32_t)(b.op - dst) >= n ? 0 : (uint32_t)(b.op - dst);
}
