#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include "run_host.h"
#include "store.h"

#define L "build/launch/"

static uint8_t *file(const char *name, uint32_t *n) {
    char path[128];
    snprintf(path, sizeof path, L "%s", name);
    return slurp(path, n);
}

static int read_table(const char *name, tc_blob_table *t, uint8_t **raw_out) {
    uint32_t n;
    uint8_t *f = file(name, &n);
    tc_cart_info ci;
    int e = tc_cart_parse(f, n, &ci);
    if (e) return 100 + e;
    uint8_t *raw = malloc(ci.raw_len);
    e = tc_cart_body(&ci, raw, ci.raw_len);
    if (e) { free(raw); return 200 + e; }
    e = tc_cart_blobs(raw, ci.raw_len, t);
    if (raw_out) *raw_out = raw; else free(raw);
    return e;
}

static void test_format(void) {
    tc_blob_table t;
    uint8_t *raw;
    CHECK_EQ(read_table("blob_v2.t9", &t, &raw), 0);
    CHECK_EQ(t.count, 4);
    const char *names[] = {"seq", "ints", "za", "zb"};
    for (int i = 0; i < 4; i++) CHECK(t.blob[i].name_len == strlen(names[i]) && !memcmp(t.blob[i].name, names[i], t.blob[i].name_len));
    uint32_t n;
    uint8_t *seq = file("blob_seq.bin", &n);
    CHECK_EQ(t.blob[0].len, n);
    CHECK(!memcmp(raw + t.blob[0].off, seq, n));
    uint8_t *code = slurp("tests/blob_checks.lua", &n);
    CHECK(t.code_len > n && !memcmp(raw + t.code_off, code, n));
    CHECK_EQ(t.blob[3].off, t.blob[2].off + t.blob[2].len);
    free(raw);
    free(seq);
    free(code);

    CHECK_EQ(read_table("blob_many.t9", &t, NULL), 0);
    CHECK_EQ(t.count, 255);
    CHECK_EQ(t.blob[254].name_len, 255);
    {
        uint32_t mn;
        uint8_t *mf = file("blob_many.t9", &mn);
        tc_cart_info mi;
        CHECK_EQ(tc_cart_parse(mf, mn, &mi), 0);
        CHECK_EQ(mi.min_engine, 1);
        free(mf);
    }
    CHECK_EQ(read_table("blob_ok_two.t9", &t, NULL), 0);
    static const char *const broken[] = {"overlap", "range", "in_code", "same_name", "count0", "count", "name", "empty", "code", "version", "entry_cut"};
    for (size_t i = 0; i < sizeof broken / sizeof broken[0]; i++) {
        char name[64];
        snprintf(name, sizeof name, "blob_bad_%s.t9", broken[i]);
        CHECK_EQ(read_table(name, &t, NULL), TC_CART_BAD_FIELD);
        if (read_table(name, &t, NULL) != TC_CART_BAD_FIELD) printf("  %s\n", name);
    }
    CHECK_EQ(read_table("blob_flag_wasm.t9", &t, NULL), 100 + TC_CART_BAD_FIELD);

    uint8_t *f = file("blob_v2.t9", &n);
    tc_cart_info ci;
    f[n - 2] ^= 1;
    CHECK_EQ(tc_cart_parse(f, n, &ci), 0);
    raw = malloc(ci.raw_len);
    int e = tc_cart_body(&ci, raw, ci.raw_len);
    CHECK(e == TC_CART_CRC || e == TC_CART_INFLATE);
    free(raw);
    free(f);
}

static int ink00(void) { return tc_pget(0, 0); }

static int boot(const char *name) {
    uint32_t n;
    uint8_t *f = file(name, &n);
    tc_set_scale(1);
    int r = tc_cart_launch(f, n);
    for (uint32_t now = 0; now < 70; now += 17) tc_advance(now);
    free(f);
    return r;
}

/* Hibernation restores the pool as a diff after relaunching the cart, so a launch must leave the same bytes at the same addresses. */
static void test_pool_launch(void) {
    uint32_t used[2], sum[2];
    for (int i = 0; i < 2; i++) {
        CHECK_EQ(boot("parts.t9"), 0);
        CHECK(tc_run_error() == NULL);
        used[i] = tc_lua_pool_used();
        sum[i] = fnv(tc_arena_blocks()->pool, tc_board_now()->pool);
    }
    CHECK(used[0] > 0);
    CHECK_EQ(used[1], used[0]);
    CHECK_EQ(sum[1], sum[0]);
    for (uint32_t now = 100; now < 3000; now += 17) tc_advance(now);
    CHECK_EQ(tc_lua_pool_used(), used[1]);
}

static void test_pool_fallback(void) {
    static tc_board small;
    const tc_board *orig = tc_board_now();
    uint32_t n;
    tc_cart_info ci;
    uint8_t *f = file("parts.t9", &n);
    CHECK_EQ(tc_cart_parse(f, n, &ci), 0);
    free(f);
    small = *orig;
    small.pool = (ci.raw_len + 15u) & ~7u;
    CHECK_EQ(tc_board_set(&small), 0);
    CHECK_EQ(boot("parts.t9"), 0);
    CHECK(tc_run_error() == NULL);
    CHECK_EQ(ink00(), 1);
    CHECK(tc_lua_code_in_heap() > 0);
    CHECK(tc_lua_pool_used() <= small.pool);
    CHECK_EQ(tc_board_set(orig), 0);
}

static void test_reads(void) {
    CHECK_EQ(boot("blob_v2.t9"), 0);
    CHECK(tc_run_error() == NULL);
    if (tc_run_error()) printf("  blobs: %s\n", tc_run_error());
    CHECK_EQ(ink00(), 1);
    CHECK_EQ(boot("blob_big.t9"), 0);
    CHECK(tc_run_error() == NULL);
    if (tc_run_error()) printf("  big: %s\n", tc_run_error());
    CHECK_EQ(ink00(), 1);

    CHECK_EQ(boot("parts.t9"), 0);
    CHECK(tc_run_error() == NULL);
    CHECK_EQ(ink00(), 1);

    CHECK_EQ(boot("stream.t9"), 0);
    CHECK(tc_run_error() == NULL);
    CHECK_EQ(ink00(), 1);

    CHECK(!lua_fails("function _init() assert(data('seq') == nil and #data() == 0 and data(1) == nil, 'a cart without blobs has none') end"
                     " function _update() end function _draw() end"));
    CHECK(!lua_fails("function _init() assert(data('x') == nil) end function _update() end function _draw() end"));
}

static int install(const char *name) {
    uint32_t n;
    uint8_t *f = file(name, &n);
    int r = tc_cart_install(f, n);
    free(f);
    return r;
}

static void test_install(void) {
    /* The test host's put always fails, so a cart the rules accept ends in PUT_FAILED. */
    CHECK_EQ(install("blob_v2.t9"), TC_INSTALL_PUT_FAILED);
    CHECK_EQ(install("blob_big.t9"), TC_INSTALL_PUT_FAILED);
    CHECK_EQ(install("blob_huge.t9"), TC_INSTALL_TOO_BIG);
    CHECK_EQ(install("blob_flag_wasm.t9"), TC_INSTALL_BAD_CART);
    CHECK_EQ(install("blob_ok_two.t9"), TC_INSTALL_PUT_FAILED);
    static const char *const broken[] = {"overlap", "range", "in_code", "same_name", "count0", "name", "empty", "code", "version", "entry_cut"};
    for (size_t i = 0; i < sizeof broken / sizeof broken[0]; i++) {
        char name[64];
        snprintf(name, sizeof name, "blob_bad_%s.t9", broken[i]);
        CHECK_EQ(install(name), TC_INSTALL_BAD_CART);
    }
    CHECK_EQ(boot("blob_bad_overlap.t9"), TC_LAUNCH_BAD_CART);
    CHECK(error_has("TC_CART_BAD_FIELD"));
    CHECK_EQ(boot("blob_huge.t9"), TC_LAUNCH_NO_ROOM);
}

static void test_cycles(void) {
    size_t warm = 0;
    for (int i = 0; i < 300; i++) {
        CHECK_EQ(boot(i % 2 ? "blob_v2.t9" : "prog_lua.t9"), 0);
        if (i == 99) warm = mallinfo2().uordblks;
    }
    long grew = (long)mallinfo2().uordblks - (long)warm;
    printf("blobs: 300 relaunches (blob cart / plain cart), heap %+ld bytes after the 100th\n", grew);
    CHECK(grew > -4096 && grew < 4096);
}

void test_blobs(void) {
    test_format();
    test_reads();
    test_pool_launch();
    test_pool_fallback();
    test_install();
    test_cycles();
}
