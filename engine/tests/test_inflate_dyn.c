#include "inflate_bits.h"

typedef struct { int sym, extra; } op_t;
#define LIT(s) {(s), 0}
#define ZEROS(n) {18, (n) - 11}

static const uint8_t CL_FULL[19] = {[0] = 2, [1] = 2, [16] = 2, [17] = 3, [18] = 3};
static const uint8_t CL_HALF[19] = {[1] = 2, [18] = 2};
static const uint8_t CL_012[19] = {[0] = 2, [1] = 2, [2] = 2, [18] = 2};

static void put_code(bw_t *w, const uint8_t *len, int n, int sym) {
    uint32_t next[16] = {0}, cnt[16] = {0}, code = 0;
    for (int i = 0; i < n; i++) cnt[len[i]]++;
    cnt[0] = 0;
    for (int b = 1; b < 16; b++) { code = (code + cnt[b - 1]) << 1; next[b] = code; }
    for (int i = 0; i < sym; i++) if (len[i] == len[sym]) next[len[i]]++;
    huff(w, next[len[sym]], len[sym]);
}

static void put_ops(bw_t *w, const uint8_t *cl, const op_t *o, int n) {
    static const int extra_bits[19] = {[16] = 2, [17] = 3, [18] = 7};
    for (int i = 0; i < n; i++) {
        put_code(w, cl, 19, o[i].sym);
        bits(w, (uint32_t)o[i].extra, extra_bits[o[i].sym]);
    }
}

static void dyn_head(bw_t *w, int hlit, int hdist, const uint8_t *cl) {
    static const uint8_t order[18] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1};
    w->n = 0;
    block(w, 1, 2); bits(w, (uint32_t)hlit, 5); bits(w, (uint32_t)hdist, 5); bits(w, 14, 4);
    for (int i = 0; i < 18; i++) bits(w, cl[order[i]], 3);
}

#define OPS(w, cl, ...) do { const op_t o_[] = {__VA_ARGS__}; put_ops((w), (cl), o_, (int)(sizeof o_ / sizeof *o_)); } while (0)

static void dyn_stream(bw_t *w, int hlit, int hdist, const uint8_t *cl, int eob_len, const op_t *tail, int n) {
    dyn_head(w, hlit, hdist, cl);
    OPS(w, cl, ZEROS(97), LIT(1), ZEROS(138), ZEROS(20), LIT(eob_len));
    put_ops(w, cl, tail, n);
    huff(w, 0, 1);
    if (eob_len == 1) huff(w, 1, 1); else huff(w, 2, 2);
}
#define STREAM(w, hlit, hdist, cl, eob, ...) do { const op_t t_[] = {__VA_ARGS__}; \
    dyn_stream((w), (hlit), (hdist), (cl), (eob), t_, (int)(sizeof t_ / sizeof *t_)); } while (0)

static void test_lengths_count(bw_t *w) {
    STREAM(w, 0, 0, CL_FULL, 1, LIT(1));
    run_bw("dynamic: 257 literal codes, 1 distance code", w, 1, 0, "a");
    STREAM(w, 29, 29, CL_FULL, 1, ZEROS(29), LIT(1), ZEROS(29));
    run_bw("dynamic: 286 literal codes, 30 distance codes", w, 1, 0, "a");
    STREAM(w, 30, 0, CL_FULL, 1, ZEROS(30), LIT(1));
    run_bw("dynamic: HLIT 30 (287 codes)", w, 1, TC_CART_INFLATE, 0);
    STREAM(w, 31, 0, CL_FULL, 1, ZEROS(31), LIT(1));
    run_bw("dynamic: HLIT 31 (288 codes)", w, 1, TC_CART_INFLATE, 0);
    STREAM(w, 0, 30, CL_FULL, 1, LIT(1), ZEROS(30));
    run_bw("dynamic: HDIST 30 (31 codes)", w, 1, TC_CART_INFLATE, 0);
    STREAM(w, 0, 31, CL_FULL, 1, LIT(1), ZEROS(31));
    run_bw("dynamic: HDIST 31 (32 codes)", w, 1, TC_CART_INFLATE, 0);
    STREAM(w, 31, 31, CL_FULL, 1, ZEROS(31), LIT(1), ZEROS(31));
    run_bw("dynamic: HLIT 31 + HDIST 31", w, 1, TC_CART_INFLATE, 0);
}

static void test_repeats(bw_t *w) {
    STREAM(w, 0, 2, CL_FULL, 1, {17, 0});
    run_bw("repeat 17 fills the table exactly", w, 1, 0, "a");
    STREAM(w, 0, 10, CL_FULL, 1, {18, 0});
    run_bw("repeat 18 fills the table exactly", w, 1, 0, "a");
    STREAM(w, 0, 3, CL_FULL, 1, LIT(0), {16, 0});
    run_bw("repeat 16 fills the table exactly", w, 1, 0, "a");
    STREAM(w, 0, 0, CL_FULL, 1, {18, 0});
    run_bw("repeat 18 overflows the table", w, 1, TC_CART_INFLATE, 0);
    STREAM(w, 0, 0, CL_FULL, 1, {17, 0});
    run_bw("repeat 17 overflows the table", w, 1, TC_CART_INFLATE, 0);
    STREAM(w, 0, 1, CL_FULL, 1, {17, 0});
    run_bw("repeat 17 overflows the table by one", w, 1, TC_CART_INFLATE, 0);
    STREAM(w, 0, 0, CL_FULL, 1, {16, 0});
    run_bw("repeat 16 overflows the table", w, 1, TC_CART_INFLATE, 0);
    dyn_head(w, 0, 0, CL_FULL);
    OPS(w, CL_FULL, {16, 0}, ZEROS(94), LIT(1), ZEROS(138), ZEROS(20), LIT(1), LIT(1));
    huff(w, 0, 1); huff(w, 1, 1);
    run_bw("repeat 16 before any length", w, 1, TC_CART_INFLATE, 0);
}

static void test_trees(bw_t *w) {
    STREAM(w, 0, 0, CL_HALF, 1, LIT(1));
    run_bw("incomplete code-length tree", w, 1, TC_CART_INFLATE, 0);
    STREAM(w, 0, 0, CL_012, 2, LIT(0));
    run_bw("incomplete literal tree (2 symbols)", w, 1, TC_CART_INFLATE, 0);
    STREAM(w, 0, 1, CL_012, 1, LIT(1), LIT(2));
    run_bw("incomplete distance tree (2 symbols)", w, 1, TC_CART_INFLATE, 0);
    STREAM(w, 0, 1, CL_012, 1, LIT(1), LIT(1));
    run_bw("complete distance tree (2 symbols)", w, 1, 0, "a");
    dyn_head(w, 0, 0, CL_FULL);
    OPS(w, CL_FULL, ZEROS(138), ZEROS(118), LIT(1), LIT(0));
    huff(w, 0, 1);
    run_bw("single-symbol literal tree", w, 0, 0, "");
    dyn_head(w, 0, 0, CL_FULL);
    OPS(w, CL_FULL, ZEROS(97), LIT(1), ZEROS(138), ZEROS(21), LIT(1));
    huff(w, 0, 1);
    run_bw("dynamic block without end-of-block code", w, 1, TC_CART_INFLATE, 0);
    w->n = 0; dyn_head(w, 0, 0, CL_FULL);
    for (int i = 0; i < 258; i++) OPS(w, CL_FULL, LIT(1));
    huff(w, 0, 1);
    run_bw("over-subscribed literal tree", w, 1, TC_CART_INFLATE, 0);
    w->n = 0; block(w, 1, 2); bits(w, 0, 5); bits(w, 0, 5); bits(w, 15, 4);
    for (int i = 0; i < 19; i++) bits(w, 3, 3);
    run_bw("over-subscribed code-length tree", w, 1, TC_CART_INFLATE, 0);
}

void test_inflate_dyn(void) {
    bw_t w;
    memset(&w, 0, sizeof w);
    test_lengths_count(&w);
    test_repeats(&w);
    test_trees(&w);
}
