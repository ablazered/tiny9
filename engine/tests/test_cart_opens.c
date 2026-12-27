#include "cart_test.h"

static int parse_opens(const char *text, tc_cart_info *ci, int with_record) {
    static uint8_t buf[600], rec[100];
    uint32_t n = (uint32_t)strlen(text);
    rec[0] = TC_CART_TLV_OPENS; rec[1] = (uint8_t)n; rec[2] = 0;
    memcpy(rec + 3, text, n);
    spec_t s = {TC_CART_WASM, 0, 0, 1, "Emu", "", "emu", with_record ? rec : NULL, with_record ? 3 + n : 0, (const uint8_t *)"0123456789abcdef", 16};
    return tc_cart_parse(buf, mk_cart(buf, &s), ci);
}

void test_cart_opens(void) {
    tc_cart_info ci;
    static const struct { const char *text; int ok; } cases[] = {
        { "gb", 1 }, { "gb gbc", 1 }, { "a b c d e f g h", 1 }, { "a b c d e f g h i", 0 },
        { "12345678", 1 }, { "123456789", 0 }, { "tap z80 sna", 1 },
        { "", 0 }, { " gb", 0 }, { "gb ", 0 }, { "gb  gbc", 0 }, { "GB", 0 }, { "g.b", 0 }, { "gb\tgbc", 0 }, { "\xc3\xa9", 0 },
    };
    for (unsigned i = 0; i < sizeof cases / sizeof *cases; i++)
        CHECK_ERR(parse_opens(cases[i].text, &ci, 1), cases[i].ok ? TC_CART_OK : TC_CART_BAD_FIELD);
    CHECK_ERR(parse_opens("", &ci, 0), TC_CART_OK);
    CHECK(ci.opens.n == 0);
    CHECK_ERR(parse_opens("tap z80 sna", &ci, 1), TC_CART_OK);
    CHECK_ERR(tc_cart_opens(&ci, "tap"), 0);
    CHECK_ERR(tc_cart_opens(&ci, "z80"), 1);
    CHECK_ERR(tc_cart_opens(&ci, "sna"), 2);
    CHECK_ERR(tc_cart_opens(&ci, "ta"), -1);
    CHECK_ERR(tc_cart_opens(&ci, "tapp"), -1);
    CHECK_ERR(tc_cart_opens(&ci, "z8"), -1);
    CHECK_ERR(tc_cart_opens(&ci, ""), -1);
    CHECK_ERR(tc_cart_opens(&ci, "gb"), -1);
    CHECK_ERR(parse_opens("", &ci, 0), TC_CART_OK);
    CHECK_ERR(tc_cart_opens(&ci, "tap"), -1);
}

static int parse_file(uint8_t type, const char *ext, int twice, tc_cart_info *ci) {
    static uint8_t buf[600], rec[100];
    uint32_t n = (uint32_t)strlen(ext), at = 3 + n;
    rec[0] = TC_CART_TLV_FILE; rec[1] = (uint8_t)n; rec[2] = 0;
    memcpy(rec + 3, ext, n);
    if (twice) { memcpy(rec + at, rec, at); at *= 2; }
    spec_t s = {type, 0, 0, 1, "Rom", type == TC_CART_DATA ? "emu" : "", type == TC_CART_DATA ? "" : "emu", rec, at, (const uint8_t *)"0123456789abcdef", 16};
    return tc_cart_parse(buf, mk_cart(buf, &s), ci);
}

void test_cart_file(void) {
    tc_cart_info ci;
    CHECK_ERR(parse_file(TC_CART_DATA, "gbc", 0, &ci), TC_CART_OK);
    CHECK(ci.file.n == 3 && !memcmp(ci.file.p, "gbc", 3));
    CHECK_ERR(parse_file(TC_CART_DATA, "gbc", 1, &ci), TC_CART_BAD_FIELD);
    CHECK_ERR(parse_file(TC_CART_WASM, "gbc", 0, &ci), TC_CART_BAD_FIELD);
    CHECK_ERR(parse_file(TC_CART_DATA, "gb gbc", 0, &ci), TC_CART_BAD_FIELD);
    CHECK_ERR(parse_file(TC_CART_DATA, "GB", 0, &ci), TC_CART_BAD_FIELD);
    CHECK_ERR(parse_file(TC_CART_DATA, "", 0, &ci), TC_CART_BAD_FIELD);
    CHECK_ERR(parse_file(TC_CART_DATA, "123456789", 0, &ci), TC_CART_BAD_FIELD);
}
