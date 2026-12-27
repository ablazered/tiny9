/* Tests that an engine built without the ranged cart flag (64) rejects a ranged cart as TOO_NEW. */
#include "cart_test.h"
#undef TC_CART_FLAG_RANGED
#define TC_CART_FLAG_RANGED 0u
#include "../core/cart.c"

int cart_failures;

int main(void) {
    static const uint8_t body[] = "0123456789abcdef";
    uint8_t buf[512];
    tc_cart_info ci;
    spec_t s = {TC_CART_DATA, 64, 0, 1, "ROM", "emu", "", NULL, 0, body, sizeof body - 1};
    uint32_t n = mk_cart(buf, &s);
    CHECK_ERR(tc_cart_parse(buf, n, &ci), TC_CART_TOO_NEW);
    CHECK_ERR(tc_cart_parse_header(buf, n, &ci), TC_CART_TOO_NEW);
    s.flags = 0;
    n = mk_cart(buf, &s);
    CHECK_ERR(tc_cart_parse(buf, n, &ci), TC_CART_OK);
    printf(cart_failures ? "test_cart_unknown_flag: %d FAILED\n" : "test_cart_unknown_flag: all passed\n", cart_failures);
    return cart_failures != 0;
}
