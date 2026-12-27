/* Tests the machine-code part of a cart (core/aot.c) on the files tests/test_aot.py writes into build/aot/. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "aot.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)
static uint8_t *load(const char *name, uint32_t *len) {
    char path[200];
    snprintf(path, sizeof path, "build/aot/%s", name);
    FILE *f = fopen(path, "rb");
    if (!f) { printf("cannot read %s\n", path); exit(2); }
    uint8_t *b = malloc(2 << 20);
    *len = (uint32_t)fread(b, 1, 2 << 20, f);
    fclose(f);
    return b;
}

static const uint8_t *store_file;
static uint32_t store_len, store_reads;
int32_t tc_host_store_read_at(const char *key, uint32_t off, uint8_t *buf, uint32_t len) {
    if (strcmp(key, "aot/big") || off > store_len || len > store_len - off) return -1;
    memcpy(buf, store_file + off, len);
    store_reads++;
    return (int32_t)len;
}

static uint8_t work[TC_AOT_WORK];

static int image_is(const uint8_t *elf, uint32_t n, uint32_t step) {
    static uint8_t got[2 << 20];
    for (uint32_t at = 0; at < n; at += step)
        if (tc_aot_read(at, got + at, n - at < step ? n - at : step)) return 0;
    return !memcmp(got, elf, n);
}

int main(void) {
    uint32_t n, en, bn, ben, pn, xn;
    uint8_t *good = load("cart_aot.t9", &n), *elf = load("elf.bin", &en), *big = load("cart_aot_big.t9", &bn), *big_elf = load("elf_big.bin", &ben), *plain = load("cart_plain.t9", &pn), *bad = load("cart_aot_bad.t9", &xn);
    tc_cart_info ci;
    CHECK(!tc_cart_parse(good, n, &ci) && ci.part && ci.aot.chip == TC_AOT_CHIP_ESP32S3 && ci.aot.abi == TC_AOT_ABI && ci.aot.mem_bytes == 65536 && ci.aot.elf_len == en, "the record");
    CHECK(ci.total_len == n && ci.load_len == ci.header_len + ci.body_len && ci.load_len < n, "the part is after the body: %u %u %u", ci.total_len, ci.load_len, n);
    tc_aot_stage(&ci, NULL);
    CHECK(tc_aot_staged() && tc_aot_staged()->elf_len == en, "staged from memory");
    CHECK(tc_aot_open(work) == TC_AOT_OK && image_is(elf, en, en) && image_is(elf, en, 7), "the image from memory");
    CHECK(tc_aot_read(en - 1, work, 2) == TC_AOT_BAD, "a read past the image");

    CHECK(!tc_cart_parse(big, bn, &ci) && ci.aot.elf_len == ben && ci.aot.part_len > 768u * 1024u, "a part larger than the code pool of an S3 board: %u", ci.aot.part_len);
    store_file = big; store_len = bn;
    CHECK(!tc_cart_parse(big, ci.load_len, &ci) && !ci.part && ci.body, "the launch read the file without its part");
    tc_aot_stage(&ci, "aot/big");
    CHECK(tc_aot_open(work) == TC_AOT_OK, "the part read from the store passes its checks");
    store_reads = 0;
    CHECK(image_is(big_elf, ben, 4093), "the image from the store, in pieces across blocks");
    CHECK(store_reads < 3 * (ben / 65536 + 1) + 3, "each block is read once in a forward pass: %u reads", store_reads);
    CHECK(image_is(big_elf, 70000, 70000) && tc_aot_read(ben - 10, work, 10) == TC_AOT_OK && !memcmp(work, big_elf + ben - 10, 10), "back to the start, then the end");
    tc_aot_stage(&ci, NULL);
    CHECK(!tc_aot_staged(), "a part not in memory and no key: nothing staged");

    CHECK(!tc_cart_parse(bad, xn, &ci), "a damaged part leaves the cart readable");
    tc_aot_stage(&ci, NULL);
    CHECK(tc_aot_open(work) == TC_AOT_BAD && tc_aot_read(0, work, 4) == TC_AOT_BAD, "a damaged part is refused by its CRC-32");

    CHECK(!tc_cart_parse(plain, pn, &ci) && !ci.aot.part_len && ci.total_len == pn, "a cart without machine code");
    tc_aot_stage(&ci, "aot/big");
    CHECK(!tc_aot_staged() && tc_aot_open(work) == TC_AOT_BAD, "stages nothing");
    tc_aot_stage(NULL, NULL);
    CHECK(!tc_aot_staged(), "the end of a launch clears it");
    printf(fails ? "test_aot: %d FAILED\n" : "test_aot: all passed\n", fails);
    return fails != 0;
}
