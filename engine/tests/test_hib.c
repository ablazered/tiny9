#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hib.h"
#include "hib_lz.h"
#include "hib_df.h"
#include "cart.h"

enum { FLASH = 2 << 20 };
static uint8_t flash[FLASH];
static uint32_t progress_last, progress_calls, writes_after_cut;
static int cut_at = -1;

static int rd(void *c, uint32_t off, void *d, uint32_t n) { (void)c; if (off + n > FLASH) return -1; memcpy(d, flash + off, n); return 0; }
static int er(void *c, uint32_t off, uint32_t n) { (void)c; if (off + n > FLASH) return -1; memset(flash + off, 0xFF, n); return 0; }
static int wr(void *c, uint32_t off, const void *s, uint32_t n) {
    (void)c;
    if (cut_at >= 0 && (int)off >= cut_at) { writes_after_cut++; return -1; }
    if (off + n > FLASH) return -1;
    for (uint32_t i = 0; i < n; i++) flash[off + i] &= ((const uint8_t *)s)[i];
    return 0;
}
static void pr(void *c, uint32_t done, uint32_t total) { (void)c; if (done > total) { fprintf(stderr, "progress went wrong\n"); exit(1); } progress_last = done; progress_calls++; }
static const tc_hib_io io = { rd, er, wr, pr, NULL, 0 };

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "test_hib.c:%d: %s\n", __LINE__, #c); return 1; } } while (0)

enum { WHOLE_LEN = 10000, DIFF_LEN = 70001 };
static uint8_t whole[WHOLE_LEN], diff[DIFF_LEN], diff_launch[DIFF_LEN], whole_want[WHOLE_LEN], diff_want[DIFF_LEN];
static tc_hib_region reg[2] = { { whole, WHOLE_LEN, TC_HIB_WHOLE }, { diff, DIFF_LEN, TC_HIB_DIFF } };
static uint32_t tab[(DIFF_LEN + 255) / 256], tab_now[(DIFF_LEN + 255) / 256];
static const uint8_t key[TC_HIB_KEY] = "build-A/carts-1";

static void launch(void) {
    for (uint32_t i = 0; i < DIFF_LEN; i++) diff_launch[i] = (uint8_t)(i * 31u + (i >> 8));
    memcpy(diff, diff_launch, DIFF_LEN);
    memset(whole, 0, WHOLE_LEN);
}


static int test_codec(void) {
    static uint8_t src[TC_HIB_LZ_CHUNK], coded[TC_HIB_LZ_BOUND], out[TC_HIB_LZ_CHUNK + 8];
    uint32_t x = 12345;
    for (int kind = 0; kind < 4; kind++) {
        uint32_t n = TC_HIB_LZ_CHUNK;
        for (uint32_t i = 0; i < n; i++) {
            x = x * 1664525u + 1013904223u;
            src[i] = kind == 0 ? 0 : kind == 1 ? (uint8_t)(x >> 24) : kind == 2 ? (uint8_t)(i < 300 ? x >> 24 : "abcabcabd"[(i - 300) % 9]) : (uint8_t)(i % 7 ? 0x11 : i);
        }
        const uint32_t c = tc_hib_lz_pack(coded, src, n);
        CHECK(kind == 1 ? c == 0 : c > 0 && c < (kind == 3 ? n : n / 4));
        if (!c) continue;
        memset(out, 0xA5, sizeof out);
        CHECK(tc_hib_lz_unpack(out, n, coded, c) == 0 && !memcmp(out, src, n) && out[n] == 0xA5);
        CHECK(tc_hib_lz_unpack(out, n, coded, c / 2) != 0);
        CHECK(tc_hib_lz_unpack(out, n - 1, coded, c) != 0 && out[n] == 0xA5);
        coded[c / 2] ^= 0xFF;
        tc_hib_lz_unpack(out, n, coded, c);
        CHECK(out[n] == 0xA5);
    }
    static const uint8_t bad_offset[] = { 0x10, 'a', 0x05, 0x00 };             /* One literal, then a match with offset 5 that points before the start of the output. */
    CHECK(tc_hib_lz_unpack(out, 9, bad_offset, sizeof bad_offset) != 0);
    for (uint32_t n = 1; n < 8; n++) { memset(src, 0x42, n); CHECK(tc_hib_lz_pack(coded, src, n) == 0 || tc_hib_lz_unpack(out, n, coded, tc_hib_lz_pack(coded, src, n)) == 0); }
    return 0;
}

static int test_codec_df(void) {
    static uint8_t src[TC_HIB_LZ_CHUNK], coded[TC_HIB_LZ_CHUNK], out[TC_HIB_LZ_CHUNK + 8];
    uint32_t x = 777;
    for (int kind = 0; kind < 6; kind++)
        for (uint32_t n = 1; n <= TC_HIB_LZ_CHUNK; n = n < 40 ? n + 1 : n * 3 / 2 + 1) {
            for (uint32_t i = 0; i < n; i++) {
                x = x * 1664525u + 1013904223u;
                src[i] = kind == 0 ? 0 : kind == 1 ? (uint8_t)(x >> 24) : kind == 2 ? (uint8_t)((x >> 20) & (x >> 12) & 15) : kind == 3 ? (uint8_t)"abcabcabd"[i % 9]
                       : kind == 4 ? (uint8_t)(i < 300 ? x >> 24 : i % 7 ? 0x11 : i) : (uint8_t)(i % 600 < 300 ? 0x20 + (x >> 29) : 0xFF);
            }
            const uint32_t c = tc_hib_df_pack(coded, src, n);
            CHECK(c < n);
            if (!c) continue;
            tc_inflate_res res;
            memset(out, 0xA5, sizeof out);
            CHECK(tc_inflate(coded, c, out, n, &res) == 0 && res.out_len == n && !memcmp(out, src, n) && out[n] == 0xA5);
        }
    return 0;
}

static int test_big(void) {
    enum { LEN = 1400000 };
    static uint8_t big[LEN], want[LEN];
    uint32_t x = 99;
    for (uint32_t i = 300000; i < 1000000; i++) { x = x * 1664525u + 1013904223u; big[i] = (uint8_t)((x >> 20) & (x >> 12) & 15); }
    for (uint32_t i = 1000000; i < 1200000; i++) big[i] = (uint8_t)"tiny nine "[i % 10];
    memcpy(want, big, LEN);
    tc_hib_region r = { big, LEN, TC_HIB_WHOLE };
    tc_hib_io lim = io;
    tc_hib_stats lz, df, refused;
    memset(flash, 0xFF, FLASH);
    CHECK(tc_hib_save(&lim, &r, 1, NULL, key, "", 0, &lz) == TC_HIB_OK && lz.codec == TC_HIB_LZ4 && lz.pages_saved < lz.pages_total);
    CHECK(lz.bytes > 600000);
    memset(flash, 0xFF, FLASH);
    lim.limit = lz.bytes - 1;
    CHECK(tc_hib_save(&lim, &r, 1, NULL, key, "", 0, &df) == TC_HIB_OK && df.codec == TC_HIB_DEFLATE && df.bytes <= lim.limit && df.bytes < lz.bytes * 3 / 4);
    CHECK(tc_hib_size(&io) == df.bytes);
    memset(big, 0x77, LEN);
    CHECK(tc_hib_load(&io, &r, 1, NULL, key, NULL, NULL) == TC_HIB_OK && !memcmp(big, want, LEN));
    flash[4096 + 30000] ^= 0x10;
    memset(big, 0x77, LEN);
    CHECK(tc_hib_load(&io, &r, 1, NULL, key, NULL, NULL) == TC_HIB_CRC && big[0] == 0x77);
    memcpy(big, want, LEN);
    memset(flash, 0xFF, FLASH);
    lim.limit = df.bytes - 1;
    CHECK(tc_hib_save(&lim, &r, 1, NULL, key, "", 0, &refused) == TC_HIB_TOO_BIG && refused.bytes == df.bytes && refused.codec == TC_HIB_DEFLATE);
    for (uint32_t i = 0; i < FLASH; i++) CHECK(flash[i] == 0xFF);
    lim.limit = lz.bytes;
    CHECK(tc_hib_save(&lim, &r, 1, NULL, key, "", 0, &refused) == TC_HIB_OK && refused.codec == TC_HIB_LZ4 && refused.bytes == lz.bytes);
    printf("test_hib: big region %u bytes: LZ4 %u, deflate %u\n", (unsigned)LEN, lz.bytes, df.bytes);
    return 0;
}

int main(void) {
    if (test_codec() || test_codec_df() || test_big()) return 1;
    CHECK(tc_hib_pages(reg, 2) == (DIFF_LEN + 255) / 256);
    launch();
    tc_hib_baseline(reg, 2, tab);
    for (uint32_t i = 0; i < WHOLE_LEN; i++) if (i >= 3000 && i < 3700) whole[i] = (uint8_t)(i | 1);
    for (uint32_t i = 40000; i < 41000; i++) diff[i] ^= 0x5A;
    diff[DIFF_LEN - 1] ^= 1;
    memcpy(whole_want, whole, WHOLE_LEN);
    memcpy(diff_want, diff, DIFF_LEN);

    uint8_t user[8] = "user!";
    tc_hib_stats st;
    CHECK(tc_hib_save(&io, reg, 2, tab, key, user, 6, &st) == TC_HIB_OK);
    CHECK(st.pages_saved < st.pages_total / 10 && st.bytes < 12000 && progress_last == st.bytes - 4096 && progress_calls >= 1);

    launch();
    tc_hib_baseline(reg, 2, tab_now);
    memset(whole, 0x77, WHOLE_LEN);
    uint8_t back[8];
    uint32_t back_len = 0;
    CHECK(tc_hib_load(&io, reg, 2, tab_now, key, back, &back_len) == TC_HIB_OK);
    CHECK(back_len == 6 && !memcmp(back, "user!", 6));
    CHECK(!memcmp(whole, whole_want, WHOLE_LEN) && !memcmp(diff, diff_want, DIFF_LEN));

    uint8_t other[TC_HIB_KEY] = "build-B/carts-1";
    launch(); tc_hib_baseline(reg, 2, tab_now);
    memset(whole, 0x77, WHOLE_LEN);
    CHECK(tc_hib_load(&io, reg, 2, tab_now, other, NULL, NULL) == TC_HIB_KEY_MISMATCH && whole[0] == 0x77);
    tc_hib_region shorter[2] = { { whole, WHOLE_LEN, TC_HIB_WHOLE }, { diff, DIFF_LEN - 1, TC_HIB_DIFF } };
    CHECK(tc_hib_load(&io, shorter, 2, tab_now, key, NULL, NULL) == TC_HIB_LAYOUT);
    diff[5000] ^= 1; tc_hib_baseline(reg, 2, tab_now);
    CHECK(tc_hib_load(&io, reg, 2, tab_now, key, NULL, NULL) == TC_HIB_BASELINE && whole[0] == 0x77);
    launch(); tc_hib_baseline(reg, 2, tab_now);
    memset(whole, 0x77, WHOLE_LEN);
    flash[4096 + 700] ^= 0x10;
    CHECK(tc_hib_load(&io, reg, 2, tab_now, key, NULL, NULL) == TC_HIB_CRC && whole[0] == 0x77);
    flash[4096 + 700] ^= 0x10;
    CHECK(tc_hib_load(&io, reg, 2, tab_now, key, NULL, NULL) == TC_HIB_OK);
    CHECK(tc_hib_size(&io) > 4096);
    CHECK(tc_hib_invalidate(&io) == 0 && tc_hib_load(&io, reg, 2, tab_now, key, NULL, NULL) == TC_HIB_NONE && tc_hib_size(&io) == 0);

    cut_at = 4096;
    memcpy(whole, whole_want, WHOLE_LEN); memcpy(diff, diff_want, DIFF_LEN);
    CHECK(tc_hib_save(&io, reg, 2, tab, key, user, 6, NULL) == TC_HIB_IO && writes_after_cut == 1);
    cut_at = 0;
    CHECK(tc_hib_save(&io, reg, 2, tab, key, user, 6, NULL) == TC_HIB_IO);
    launch(); tc_hib_baseline(reg, 2, tab_now);
    CHECK(tc_hib_load(&io, reg, 2, tab_now, key, NULL, NULL) == TC_HIB_NONE);

    tc_hib_io capped = io;
    tc_hib_stats big;
    memset(flash, 0xFF, FLASH);
    cut_at = -1;
    memcpy(whole, whole_want, WHOLE_LEN); memcpy(diff, diff_want, DIFF_LEN);
    capped.limit = 4096 + 1;
    CHECK(tc_hib_save(&capped, reg, 2, tab, key, user, 6, &big) == TC_HIB_TOO_BIG && big.bytes > 4096 + 1 && big.bytes <= st.bytes);
    for (uint32_t i = 0; i < FLASH; i++) CHECK(flash[i] == 0xFF);
    capped.limit = st.bytes;
    CHECK(tc_hib_save(&capped, reg, 2, tab, key, user, 6, NULL) == TC_HIB_OK);
    printf("test_hib: ok (snapshot %u bytes of %u)\n", st.bytes, WHOLE_LEN + DIFF_LEN);
    return 0;
}
