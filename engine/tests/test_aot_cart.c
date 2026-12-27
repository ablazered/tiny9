/* Tests of tc_cart_system_code, which decides whether the launcher must ask before it installs a cart with machine code. */
#include <stdio.h>
#include <stdlib.h>
#include "aot.h"
#include "run_host.h"

static int chip = TC_AOT_CHIP_ESP32S3;
int tc_host_aot_chip(void) { return chip; }
static uint8_t *load(const char *name, uint32_t *len) {
    char path[200];
    snprintf(path, sizeof path, "build/aot/%s", name);
    FILE *f = fopen(path, "rb");
    if (!f) { printf("cannot read %s (run tests/test_aot.py)\n", path); exit(2); }
    uint8_t *b = malloc(1 << 20);
    *len = (uint32_t)fread(b, 1, 1 << 20, f);
    fclose(f);
    return b;
}
void test_aot_cart(void) {
    uint32_t a, p, l, x;
    uint8_t *with = load("cart_aot.t9", &a), *plain = load("cart_plain.t9", &p), *lua = load("cart_lua.t9", &l), *other_abi = load("cart_aot_other_abi.t9", &x);
    CHECK(tc_cart_system_code(with, a) == 1);
    CHECK(tc_cart_system_code(with, (uint32_t)(with[10] | with[11] << 8)) == 1);
    CHECK(tc_cart_system_code(other_abi, x) == 0);
    CHECK(tc_cart_system_code(plain, p) == 0);
    CHECK(tc_cart_system_code(lua, l) == 0);
    CHECK(tc_cart_system_code(with, 10) == 0);
    chip = 0;
    CHECK(tc_cart_system_code(with, a) == 0);
    chip = TC_AOT_CHIP_ESP32S3;
}
