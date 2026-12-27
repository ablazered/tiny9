#include "boards.h"
#include <stdio.h>
#include <stdlib.h>
#include "cover.h"
#include "run.h"
#include "store.h"
#include "test.h"

int test_failures;

typedef struct { char key[TC_STORE_KEY_MAX + 1]; uint8_t *data; uint32_t len; int builtin, used; } file_t;
static file_t files[24];
static uint8_t save_img[TC_SAVE_SIZE];
static uint8_t *probe_cart;
static uint32_t probe_len, clock_ms;

static uint8_t *slurp_file(const char *path, uint32_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) { printf("cannot open %s (run tests/run.sh)\n", path); exit(2); }
    fseek(f, 0, SEEK_END);
    *len = (uint32_t)ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc(*len + 1);
    if (fread(b, 1, *len, f) != *len) exit(2);
    fclose(f);
    return b;
}
static void add(const char *key, const char *path, int builtin) {
    for (int i = 0; i < 24; i++)
        if (!files[i].used) {
            snprintf(files[i].key, sizeof files[i].key, "%s", key);
            files[i].data = slurp_file(path, &files[i].len);
            files[i].builtin = builtin;
            files[i].used = 1;
            return;
        }
    exit(2);
}
void tc_host_store_list(tc_store_item_fn item) {
    for (int i = 0; i < 24; i++)
        if (files[i].used) item(files[i].key, files[i].builtin, files[i].data, files[i].data[10] | files[i].data[11] << 8, files[i].len);
}
int32_t tc_host_store_read(const char *key, uint8_t *buf, uint32_t cap) {
    for (int i = 0; i < 24; i++)
        if (files[i].used && !strcmp(files[i].key, key) && files[i].len <= cap) { memcpy(buf, files[i].data, files[i].len); return (int32_t)files[i].len; }
    return -1;
}
int tc_host_store_put(const char *key, const uint8_t *buf, uint32_t len) {
    for (int i = 0; i < 24; i++)
        if (!files[i].used) {
            snprintf(files[i].key, sizeof files[i].key, "%s", key);
            files[i].data = malloc(len);
            memcpy(files[i].data, buf, len);
            files[i].len = len; files[i].builtin = 0; files[i].used = 1;
            return 0;
        }
    return -1;
}
int tc_host_store_delete(const char *key) { (void)key; return -1; }
uint32_t tc_host_store_free(void) { return 1u << 24; }
void tc_host_save_load(uint8_t *buf, int len) { memcpy(buf, save_img, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { memcpy(save_img, buf, (size_t)len); }

static void frames(int n) { while (n-- > 0) tc_advance(clock_ms += 17); }
static int pattern(int x, int y) { return (x * 7 + y * 13) % 5 < 2; }
static long pattern_ink(int w, int h) { long n = 0; for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) n += pattern(x, y); return n; }

static void test_record(void) {
    static const struct { const char *file; int w, h; } good[] = { { "cov_prog", 232, 139 }, { "cov_max", 400, 240 }, { "cov_tiny", 1, 1 }, { "cov_data", 13, 5 } };
    for (unsigned k = 0; k < sizeof good / sizeof *good; k++) {
        char path[80];
        uint32_t n;
        snprintf(path, sizeof path, "build/cover/%s.t9", good[k].file);
        uint8_t *d = slurp_file(path, &n);
        tc_cart_info ci;
        CHECK_EQ(tc_cart_parse(d, n, &ci), TC_CART_OK);
        CHECK_EQ(ci.cover.w, good[k].w);
        CHECK_EQ(ci.cover.h, good[k].h);
        int stride = (good[k].w + 7) / 8, same = ci.cover.bits != NULL;
        if (k < 2 || k == 3) for (int y = 0; y < good[k].h && same; y++) for (int x = 0; x < good[k].w; x++)
            if (((ci.cover.bits[y * stride + (x >> 3)] >> (7 - (x & 7))) & 1) != pattern(x, y)) { same = 0; break; }
        CHECK(same);
        free(d);
    }
    static const char *const bad[] = { "w401", "h241", "w0", "h0", "short", "long", "tiny_payload", "twice" };
    for (unsigned k = 0; k < sizeof bad / sizeof *bad; k++) {
        char path[80];
        uint32_t n;
        snprintf(path, sizeof path, "build/cover/cov_bad_%s.t9", bad[k]);
        uint8_t *d = slurp_file(path, &n);
        tc_cart_info ci;
        CHECK_EQ(tc_cart_parse(d, n, &ci), TC_CART_BAD_FIELD);
        if (tc_cart_parse(d, n, &ci) != TC_CART_BAD_FIELD) printf("  cov_bad_%s was not refused\n", bad[k]);
        CHECK_EQ(tc_cart_install(d, n), TC_INSTALL_BAD_CART);
        free(d);
    }
}

typedef struct { char key[TC_STORE_KEY_MAX + 1]; int32_t w, h, ink, clear; } row_t;
static int read_rows(row_t *rows, int max) {
    uint8_t raw[8192];
    tc_save_get(0, raw, sizeof raw);
    int n = raw[0] | raw[1] << 8, at = 2;
    for (int i = 0; i < n && i < max; i++) {
        int kn = raw[at++];
        memcpy(rows[i].key, raw + at, (size_t)kn); rows[i].key[kn] = 0; at += kn;
        memcpy(&rows[i].w, raw + at, 16); at += 16;
    }
    return n;
}
static const row_t *row(const row_t *rows, int n, const char *key) {
    for (int i = 0; i < n; i++) if (!strcmp(rows[i].key, key)) return &rows[i];
    return NULL;
}

/* Layout of the probe data at offset 4096: language, shelf, extensions, then sys_cover results at several sizes of the 8x8 test picture. */
typedef struct { int32_t asked_w, asked_h, w, h, ink; } size_row;
static void test_scaling_and_texts(const char *lang_want) {
    uint8_t raw[1024];
    tc_save_get(4096, raw, sizeof raw);
    char lang[8], shelf[64], opens[64], none[64];
    char *dst[4] = { lang, shelf, opens, none };
    int at = 0;
    for (int k = 0; k < 4; k++) { int n = raw[at++]; memcpy(dst[k], raw + at, (size_t)n); dst[k][n] = 0; at += n; }
    CHECK(!strcmp(lang, lang_want));
    CHECK(!strcmp(shelf, "\xd0\x9a\xd0\xbb\xd0\xb0\xd1\x81\xd1\x81\xd0\xb8\xd0\xba\xd0\xb0 DOS"));
    CHECK(!strcmp(opens, "gb gbc"));
    CHECK(!strcmp(none, "|"));
    static const size_row want[] = {
        { 4, 4, 4, 4, 8 },
        { 2, 2, 2, 2, 2 }, { 1, 1, 1, 1, 0 },
        { 16, 16, 16, 16, 112 },
        { 4, 0, 4, 4, 8 }, { 0, 4, 4, 4, 8 },
        { 3, 5, 3, 5, 8 },
        { 401, 10, -1, -1, 0 },
        { 0, 0, 8, 8, 28 },
        { 10, 241, -1, -1, 0 }, { -1, 4, -1, -1, 0 },
    };
    for (unsigned k = 0; k < sizeof want / sizeof *want; k++) {
        size_row got;
        memcpy(&got, raw + at, sizeof got);
        at += (int)sizeof got;
        CHECK(!memcmp(&got, &want[k], sizeof got));
        if (memcmp(&got, &want[k], sizeof got)) printf("  size %dx%d: got %dx%d ink %d, wanted %dx%d ink %d\n", want[k].asked_w, want[k].asked_h, got.w, got.h, got.ink, want[k].w, want[k].h, want[k].ink);
    }
    int32_t bad_slot;
    memcpy(&bad_slot, raw + at, 4);
    CHECK_EQ(bad_slot, 1);
}

int main(void) {
    tc_set_scale(1);
    test_record();
    add("covprog", "build/cover/cov_prog.t9", 1);
    add("covnone", "build/cover/cov_none.t9", 1);
    add("d_cd", "build/cover/cov_data.t9", 1);
    add("covblocks", "build/cover/cov_blocks.t9", 1);
    add("covshelf", "build/cover/cov_shelf.t9", 1);
    add("covwasm", "build/cover/cov_wasm.t9", 1);
    uint32_t n;
    uint8_t *max = slurp_file("build/cover/cov_max.t9", &n);
    CHECK(((max[10] | max[11] << 8) - 7 - 50 * 240) < TC_STORE_HDR_MAX && (max[10] | max[11] << 8) > TC_STORE_HDR_MAX);
    CHECK_EQ(tc_cart_install(max, n), TC_INSTALL_NEW);
    CHECK_EQ(tc_cart_install(max, n), TC_INSTALL_SAME);
    probe_cart = slurp_file("build/cover/cov_probe.t9", &probe_len);

    CHECK_EQ(tc_run_shell(probe_cart, probe_len), 0);
    frames(2);
    row_t rows[16];
    int count = read_rows(rows, 16);
    const row_t *r = row(rows, count, "covprog");
    CHECK(r && r->w == 232 && r->h == 139 && r->ink == pattern_ink(232, 139) && r->clear == 0);
    r = row(rows, count, "p/covmax");
    CHECK(r && r->w == 400 && r->h == 240 && r->ink == pattern_ink(400, 240) && r->clear == 0);
    r = row(rows, count, "d_cd");
    CHECK(r && r->w == 13 && r->h == 5 && r->ink == pattern_ink(13, 5) && r->clear == 0);
    r = row(rows, count, "covnone");
    CHECK(r && r->w == -1 && r->h == -1);

    test_scaling_and_texts("en");
    tc_set_lang(1);
    CHECK_EQ(tc_run_shell(probe_cart, probe_len), 0);
    frames(2);
    test_scaling_and_texts("ru");
    tc_set_lang(0);

    printf(test_failures ? "test_cover: %d FAILED\n" : "test_cover: all passed\n", test_failures);
    return test_failures != 0;
}
