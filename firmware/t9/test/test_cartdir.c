/* Tests cartdir.c on crafted, untrusted images. A read past the partition fails the test. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../main/cartdir.h"
#include "../main/slots.h"

enum { TOTAL = 16384 + 8192, HDR_CAP = 64 };
static int fails, listed;
#define CHECK(c) do { if (!(c)) { fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

typedef struct { char key[40]; uint32_t off, len, crc, zero; } entry;
static uint8_t img[TOTAL];
static int rd(void *ctx, uint32_t off, void *dst, size_t n) {
    (void)ctx;
    CHECK(off <= TOTAL && n <= TOTAL - off);
    if (off > TOTAL || n > TOTAL - off) return -1;
    memcpy(dst, img + off, n);
    return 0;
}
static const t9_flash flash = { rd, NULL, NULL, NULL, TOTAL, 4096 };

static void fresh(void) { memset(img, 0, TOTAL); memcpy(img, "T9CARTS1", 8); }
static void put(int i, const char *key, uint32_t off, uint32_t len, int good_crc) {
    entry e;
    memset(&e, 0, sizeof e);
    strncpy(e.key, key, sizeof e.key);
    e.off = off; e.len = len;
    e.crc = off < TOTAL && len <= TOTAL - off ? t9_crc32(0, img + off, len) : 0;
    if (!good_crc) e.crc ^= 1;
    memcpy(img + 16 + i * sizeof e, &e, sizeof e);
}
static void seal(uint32_t count) {
    memcpy(img + 8, &count, 4);
    uint32_t c = t9_crc32(0, img + 16, count * 56);
    memcpy(img + 12, &c, 4);
}
static void cart(uint32_t off, uint32_t len, uint16_t hl) { memset(img + off, 7, len); memcpy(img + off, "TCRT", 4); img[off + 10] = hl & 255; img[off + 11] = hl >> 8; }
static void on_item(void *ctx, const char *key, const uint8_t *f, uint32_t len, uint32_t hl) { (void)ctx; (void)f; (void)len; (void)hl; if (key[0] != 'z') listed++; }
static int count_listed(const t9_cartdir *d) { uint8_t hdr[HDR_CAP]; listed = 0; t9_cartdir_each(d, hdr, sizeof hdr, on_item, NULL); return listed; }
static int found(const t9_cartdir *d, const char *key, uint32_t *off, uint32_t *len) { return t9_cartdir_find(d, key, off, len) == 0; }

int main(void) {
    static t9_cartdir d;
    uint32_t n, off;

    fresh(); cart(16384, 100, 30); put(0, "good", 16384, 100, 1); seal(1);
    CHECK(t9_cartdir_open(&d, &flash) == 0 && d.count == 1);
    CHECK(found(&d, "good", &off, &n) && off == 16384 && n == 100);
    CHECK(!found(&d, "other", &n, &n));
    CHECK(count_listed(&d) == 1);

    {
        const char *k39 = "music-introchip-14-betafux-and-the-rest", *k45 = "music-introchip-14-betafux-and-the-rest-extra";
        fresh(); cart(16384, 100, 30); put(0, k39, 16384, 100, 1); seal(1);
        CHECK(strlen(k39) == 39 && t9_cartdir_open(&d, &flash) == 0 && found(&d, k39, NULL, NULL) && !found(&d, k45, NULL, NULL) && count_listed(&d) == 1);
    }

    fresh(); cart(16384, 100, 30); put(0, "bad-crc", 16384, 100, 0); seal(1);
    CHECK(t9_cartdir_open(&d, &flash) == 0 && found(&d, "bad-crc", NULL, NULL) && count_listed(&d) == 1);

    for (uint32_t len = 0; len < T9_CART_MIN; len++) {
        fresh(); put(0, "short", TOTAL - len, len, 1); seal(1);
        CHECK(t9_cartdir_open(&d, &flash) == 0 && !found(&d, "short", NULL, NULL) && count_listed(&d) == 0);
    }
    fresh(); put(0, "at-end", TOTAL, 0, 1); seal(1);
    CHECK(t9_cartdir_open(&d, &flash) == 0 && !found(&d, "at-end", NULL, NULL) && count_listed(&d) == 0);
    fresh(); cart(TOTAL - T9_CART_MIN, T9_CART_MIN, T9_CART_MIN); put(0, "last", TOTAL - T9_CART_MIN, T9_CART_MIN, 1); seal(1);
    CHECK(t9_cartdir_open(&d, &flash) == 0 && found(&d, "last", NULL, &n) && n == T9_CART_MIN && count_listed(&d) == 1);
    fresh(); cart(TOTAL - 40, 40, 40); put(0, "over", TOTAL - 40, 41, 1); seal(1);
    CHECK(t9_cartdir_open(&d, &flash) == 0 && !found(&d, "over", NULL, NULL));
    fresh(); put(0, "wrap", 0xFFFFFFF0u, 0x20, 1); seal(1);
    CHECK(t9_cartdir_open(&d, &flash) == 0 && !found(&d, "wrap", NULL, NULL) && count_listed(&d) == 0);
    fresh(); put(0, "in-dir", 16, 100, 1); seal(1);
    CHECK(t9_cartdir_open(&d, &flash) == 0 && !found(&d, "in-dir", NULL, NULL));
    fresh(); cart(16384, 100, 101); put(0, "hl-long", 16384, 100, 1); seal(1);
    CHECK(t9_cartdir_open(&d, &flash) == 0 && found(&d, "hl-long", NULL, NULL) && count_listed(&d) == 0);
    fresh(); cart(16384, 100, HDR_CAP + 1); put(0, "hl-over-cap", 16384, 100, 1); seal(1);
    CHECK(t9_cartdir_open(&d, &flash) == 0 && found(&d, "hl-over-cap", NULL, NULL) && count_listed(&d) == 0);
    fresh(); cart(16384, 100, HDR_CAP); put(0, "hl-cap", 16384, 100, 1); seal(1);
    CHECK(t9_cartdir_open(&d, &flash) == 0 && count_listed(&d) == 1);
    fresh(); cart(16384, 100, 5); put(0, "hl-short", 16384, 100, 1); seal(1);
    CHECK(t9_cartdir_open(&d, &flash) == 0 && count_listed(&d) == 0);
    fresh(); cart(16384, 100, 30); memcpy(img + 16384, "XXXX", 4); put(0, "magic", 16384, 100, 1); seal(1);
    CHECK(t9_cartdir_open(&d, &flash) == 0 && found(&d, "magic", NULL, NULL) && count_listed(&d) == 0);

    fresh(); cart(16384, 100, 30); put(0, "good", 16384, 100, 1); seal(1);
    img[16 + 3] ^= 1;
    CHECK(t9_cartdir_open(&d, &flash) == -1);
    fresh(); seal(292); CHECK(t9_cartdir_open(&d, &flash) == 0 && d.count == 292);     /* 292 is the largest entry count that fits the 16 KB directory. */
    seal(293); CHECK(t9_cartdir_open(&d, &flash) == -1);
    memcpy(img + 8, "\xff\xff\xff\xff", 4); CHECK(t9_cartdir_open(&d, &flash) == -1);
    fresh(); memcpy(img, "T9CARTS2", 8); seal(0); CHECK(t9_cartdir_open(&d, &flash) == -1);
    CHECK(t9_cartdir_open(&d, &(t9_flash){ rd, NULL, NULL, NULL, 100, 4096 }) == -1);
    fresh(); cart(16384, 100, 30); memset(img + 16, 'k', 40); put(0, "x", 16384, 100, 1);
    memset(img + 16, 'k', 40); { uint32_t c = t9_crc32(0, img + 16, 56); memcpy(img + 8, (uint32_t[]){ 1 }, 4); memcpy(img + 12, &c, 4); }
    CHECK(t9_cartdir_open(&d, &flash) == 0 && !found(&d, "kkkk", NULL, NULL) && count_listed(&d) == 0);

    printf(fails ? "test_cartdir: %d FAILED\n" : "test_cartdir: all passed\n", fails);
    return fails != 0;
}
