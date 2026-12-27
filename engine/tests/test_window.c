/* tests/run.sh creates the fixtures. */
#include <stdio.h>
#include <stdlib.h>
#include "test.h"
#include "arena.h"
#include "expand.h"
#include "run.h"
#include "store.h"

int test_failures;
#define W "build/window/"
enum { N_CARTS = 5 };
static const char *const cart_file[N_CARTS] = { W "blobs.t9", W "zipsmall.t9", W "zipbig.t9", W "stored.t9", W "blocks.t9" };
static uint32_t store_reads;
static uint8_t *cart_data[N_CARTS];
static uint32_t cart_len[N_CARTS];

static uint8_t *slurp(const char *path, uint32_t *n) {
    FILE *f = fopen(path, "rb");
    if (!f) { printf("FAIL cannot open %s\n", path); exit(1); }
    fseek(f, 0, SEEK_END); *n = (uint32_t)ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc(*n);
    if (fread(b, 1, *n, f) != *n) exit(1);
    fclose(f);
    return b;
}

const char *tc_program_id(void) { return "wprog"; }
void tc_host_store_list(tc_store_item_fn item) {
    for (int i = 0; i < N_CARTS; i++) item(cart_file[i], TC_STORE_USER, cart_data[i], cart_len[i] < TC_STORE_LIST_HDR_MAX ? cart_len[i] : TC_STORE_LIST_HDR_MAX, cart_len[i]);
}
int32_t tc_host_store_read(const char *key, uint8_t *buf, uint32_t cap) {
    for (int i = 0; i < N_CARTS; i++) if (!strcmp(key, cart_file[i])) { if (cart_len[i] > cap) return -1; memcpy(buf, cart_data[i], cart_len[i]); return (int32_t)cart_len[i]; }
    return -1;
}
int32_t tc_host_store_read_at(const char *key, uint32_t off, uint8_t *buf, uint32_t len) {
    store_reads++;
    for (int i = 0; i < N_CARTS; i++) if (!strcmp(key, cart_file[i])) { if (off > cart_len[i] || len > cart_len[i] - off) return -1; memmove(buf, cart_data[i] + off, len); return (int32_t)len; }
    return -1;
}
int tc_host_store_put(const char *k, const uint8_t *b, uint32_t n) { (void)k; (void)b; (void)n; return -1; }
int tc_host_store_delete(const char *k) { (void)k; return -1; }
uint32_t tc_host_store_free(void) { return 0; }
void tc_host_save_load(uint8_t *buf, int len) { memset(buf, 0, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { (void)buf; (void)len; }

static int make_mod(uint8_t *m) {
    memset(m, 0, 1084 + 1024 + 64);
    memcpy(m, "test module", 11);
    uint8_t *s1 = m + 20;
    s1[23] = 32; s1[25] = 64; s1[29] = 32;
    m[950] = 1;
    memcpy(m + 1080, "M.K.", 4);
    const int notes[][3] = { {0, 0, 428}, {2, 0, 214}, {4, 1, 285} };
    for (int i = 0; i < 3; i++) { uint8_t *c = m + 1084 + (notes[i][0] * 4 + notes[i][1]) * 4; c[0] = (uint8_t)(notes[i][2] >> 8); c[1] = (uint8_t)notes[i][2]; c[2] = 0x10; }
    for (int i = 0; i < 64; i++) m[1084 + 1024 + i] = (uint8_t)(i < 32 ? 100 : 156);
    return 1084 + 1024 + 64;
}

enum { CHUNK = 6000, CHUNKS = 6 };
static int16_t pcm[CHUNKS * CHUNK], ref[CHUNKS * CHUNK];
static uint8_t mod[1084 + 1024 + 64];

static int32_t mem_reader(void *ctx, uint32_t off, uint8_t *dst, uint32_t n) { memcpy(dst, (const uint8_t *)ctx + off, n); return (int32_t)n; }
static uint8_t pattern(uint32_t i) { return (uint8_t)(i * 7 % 251); }
static int pattern_ok(const uint8_t *p, uint32_t n) { for (uint32_t i = 0; i < n; i++) if (p[i] != pattern(i)) return 0; return 1; }

static int blob(const char *name, const uint8_t **p, uint32_t *n, char *why) { return tc_expand_read((const uint8_t *)name, (uint32_t)strlen(name), p, n, why, 160); }

int main(void) {
    for (int i = 0; i < N_CARTS; i++) cart_data[i] = slurp(cart_file[i], &cart_len[i]);
    tc_board b = *tc_board_now();
    b.body_max = 1216u << 10;
    CHECK_EQ(tc_board_set(&b), 0);
    const tc_board *bd = tc_board_now();
    const int len = make_mod(mod);
    uint8_t *dst = malloc(1u << 20);
    char why[160];
    const uint8_t *p;
    uint32_t n;

    CHECK_EQ(blob("big", &p, &n, why), 0); CHECK_EQ(n, 700u << 10); CHECK(pattern_ok(p, n));
    CHECK_EQ(tc_data_read("Zipbig", 1000, dst, 4096), 4096); CHECK(pattern_ok(dst, 0) && dst[0] == pattern(1000));
    CHECK_EQ(blob("big", &p, &n, why), 0);
    const uint32_t epoch = tc_arena_scratch_epoch();

    tc_audio_reset();
    CHECK_EQ(tc_music_module(mod, len, 1), 0);
    CHECK_EQ(tc_arena_scratch_epoch(), epoch);
    CHECK(tc_arena_leased_bytes() > 0);
    tc_audio_render(ref, CHUNK * CHUNKS);
    tc_music_stop(0);

    CHECK_EQ(tc_music_module(mod, len, 1), 0);
    for (int c = 0; c < CHUNKS; c++) {
        tc_audio_render(pcm + c * CHUNK, CHUNK);
        switch (c) {
        case 0:
            CHECK_EQ(blob("small", &p, &n, why), 0); CHECK_EQ(n, 100u << 10); CHECK(pattern_ok(p, n));
            CHECK_EQ(tc_data_read("Zipsmall", 0, dst, 100u << 10), 100 << 10); CHECK(pattern_ok(dst, 100u << 10));
            break;
        case 1:
            CHECK_EQ(blob("big", &p, &n, why), 0); CHECK_EQ(n, 700u << 10); CHECK(pattern_ok(p, n));
            CHECK_EQ(tc_data_read("Zipbig", 0, dst, 4096), 4096); CHECK(pattern_ok(dst, 4096));
            break;
        case 2:
            CHECK_EQ(tc_data_read("Zipsmall", 5000, dst, 4096), 4096); CHECK_EQ(dst[0], pattern(5000));
            CHECK_EQ(blob("small", &p, &n, why), 0); CHECK(pattern_ok(p, n));
            break;
        default: break;
        }
    }
    CHECK_EQ(memcmp(pcm, ref, sizeof pcm), 0);
    CHECK(tc_audio_peak() > 1000);

    tc_music_stop(0);
    tc_arena_release();
    CHECK_EQ(tc_arena_leased_bytes(), 0);
    CHECK_EQ(blob("big", &p, &n, why), 0); CHECK_EQ(n, 700u << 10);
    CHECK_EQ(tc_data_read("Zipbig", 0, dst, 4096), 4096);
    CHECK_EQ(tc_music_module(mod, len, 1), 0);
    static int16_t pcm2[CHUNKS * CHUNK];
    for (int c = 0; c < CHUNKS; c++) {
        tc_audio_render(pcm2 + c * CHUNK, CHUNK);
        if (c == 1) { CHECK_EQ(tc_data_read("Stored", 1000, dst, (316 << 10) - 1000), (316 << 10) - 1000); CHECK(dst[0] == pattern(1000) && dst[(316 << 10) - 1001] == pattern((316 << 10) - 1)); }
    }
    CHECK_EQ(memcmp(pcm2, ref, sizeof pcm2), 0);
    tc_music_stop(0);
    tc_arena_release();
    free(dst);
    uint32_t ref_len;
    uint8_t *want = slurp(W "Blocks.bin", &ref_len), *got = malloc(ref_len + 16);
    tc_cart_info bi;
    CHECK_EQ(tc_cart_parse(cart_data[4], cart_len[4], &bi), 0);
    CHECK(bi.flags == (TC_CART_FLAG_RANGED | TC_CART_FLAG_DEFLATE) && bi.raw_len == ref_len && bi.body_len < ref_len * 2 / 3);
    uint8_t work[4096];
    uint32_t window = 0;
    CHECK_EQ(tc_cart_crc_stream(&bi, mem_reader, cart_data[4], work, sizeof work), 0);
    CHECK_EQ(tc_cart_blocks_check(bi.header_len, bi.body_len, bi.raw_len, mem_reader, cart_data[4], work, sizeof work, &window), 0);
    CHECK(window > 65536 && window <= 2 * 65536);
    uint8_t *bad = malloc(cart_len[4]);
    tc_cart_info bb = bi;
    static const struct { uint32_t at, val; } dent[] = { {1, 7}, {1 + 4 * 5, 0}, {1 + 4 * 6, 0xfffff}, {1 + 4 * 33, 5} };
    for (unsigned k = 0; k < 4; k++) {
        memcpy(bad, cart_data[4], cart_len[4]);
        bad[bi.header_len + dent[k].at] = (uint8_t)dent[k].val; bad[bi.header_len + dent[k].at + 1] = (uint8_t)(dent[k].val >> 8); bad[bi.header_len + dent[k].at + 2] = (uint8_t)(dent[k].val >> 16);
        CHECK_EQ(tc_cart_blocks_check(bb.header_len, bb.body_len, bb.raw_len, mem_reader, bad, work, sizeof work, NULL), TC_CART_BAD_FIELD);
    }
    memcpy(bad, cart_data[4], cart_len[4]); bad[bi.header_len] = 17;
    CHECK_EQ(tc_cart_blocks_check(bb.header_len, bb.body_len, bb.raw_len, mem_reader, bad, work, sizeof work, NULL), TC_CART_BAD_FIELD);
    free(bad);

    uint32_t seed = 12345;
    for (int k = 0; k < 300; k++) {
        seed = seed * 1664525u + 1013904223u;
        uint32_t off = (seed >> 4) % ref_len, want_n = k < 100 ? 1 + (seed >> 9) % 300 : 1 + (seed >> 9) % 200000;
        if (k % 4 == 0) off = (off | 65535u) - 1 - k % 7;
        if (off >= ref_len) off = ref_len - 1;
        uint32_t n = ref_len - off < want_n ? ref_len - off : want_n;
        CHECK_EQ(tc_data_read("Blocks", (int)off, got, (int)want_n), (int)n);
        CHECK_EQ(memcmp(got, want + off, n), 0);
    }
    CHECK_EQ(tc_data_read("Blocks", 0, got, (int)ref_len), (int)ref_len); CHECK_EQ(memcmp(got, want, ref_len), 0);
    CHECK_EQ(tc_data_read("Blocks", (int)ref_len, got, 10), 0);
    CHECK_EQ(tc_data_read("Blocks", (int)ref_len - 5, got, 10), 5); CHECK_EQ(memcmp(got, want + ref_len - 5, 5), 0);
    CHECK_EQ(tc_data_read("Blocks", 70000, got, 100), 100);
    store_reads = 0;
    CHECK_EQ(tc_data_read("Blocks", 70100, got, 100), 100); CHECK_EQ(memcmp(got, want + 70100, 100), 0);
    CHECK_EQ(tc_data_read("Blocks", 131072 + 5, got, 10), 10);
    CHECK_EQ(tc_data_read("Blocks", 131072 + 15, got, 10), 10);
    CHECK_EQ(memcmp(got, want + 131072 + 15, 10), 0);
    CHECK(store_reads >= 2 && store_reads < 12);

    CHECK_EQ(tc_music_module(mod, len, 1), 0);
    static int16_t pcm3[CHUNKS * CHUNK];
    seed = 99;
    for (int c = 0; c < CHUNKS; c++) {
        tc_audio_render(pcm3 + c * CHUNK, CHUNK);
        for (int k = 0; k < 8; k++) {
            seed = seed * 1664525u + 1013904223u;
            uint32_t off = (seed >> 4) % ref_len, n = 1 + (seed >> 9) % 150000;
            if (n > ref_len - off) n = ref_len - off;
            CHECK_EQ(tc_data_read("Blocks", (int)off, got, (int)n), (int)n);
            CHECK_EQ(memcmp(got, want + off, n), 0);
        }
    }
    CHECK_EQ(memcmp(pcm3, ref, sizeof pcm3), 0);
    tc_music_stop(0);
    tc_arena_release();
    free(got); free(want);

    tc_board small = *bd;
    small.body_max = 70u << 10;
    CHECK_EQ(tc_board_set(&small), 0);
    want = slurp(W "Blocks.bin", &ref_len); got = malloc(ref_len);
    CHECK_EQ(tc_data_read("Blocks", 70000, got, 100), -1);
    CHECK_EQ(tc_data_read("Blocks", 131072 + 5, got, 100), 100); CHECK_EQ(memcmp(got, want + 131072 + 5, 100), 0);
    free(got); free(want);
    printf(test_failures ? "test_window: %d FAILED\n" : "test_window: all passed\n", test_failures);
    return test_failures != 0;
}
