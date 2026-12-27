#define _DEFAULT_SOURCE          /* MAP_ANONYMOUS */
#include <sys/mman.h>
#include <unistd.h>
#include "cart_test.h"

static const uint8_t BODY[] = "0123456789abcdef";
#define BODY_LEN 16u

static spec_t base(uint8_t type) {
    spec_t s = {type, 0, 0, 1, "Name", "", "", NULL, 0, BODY, BODY_LEN};
    if (type == TC_CART_DATA) s.target = "chip8"; else s.id = "prog";
    return s;
}

static int parse_spec(const spec_t *s, uint8_t *buf) {
    tc_cart_info ci;
    uint32_t n = mk_cart(buf, s);
    return tc_cart_parse(buf, n, &ci);
}

static void test_valid(void) {
    uint8_t buf[512];
    tc_cart_info ci;
    for (int t = TC_CART_WASM; t <= TC_CART_DATA; t++) {
        spec_t s = base((uint8_t)t);
        uint32_t n = mk_cart(buf, &s);
        CHECK_ERR(tc_cart_parse(buf, n, &ci), TC_CART_OK);
        uint8_t *d = g_new(BODY_LEN);
        CHECK_ERR(tc_cart_body(&ci, d, BODY_LEN), TC_CART_OK);
        CHECK(memcmp(d, BODY, BODY_LEN) == 0);
        g_free(d);
    }
    spec_t s = base(TC_CART_LUA);
    s.name = "0123456789012345678901234567890123456789012345678901234567890123";
    s.id = "abcdefghijklmnopqrstuvwxyz012345";
    s.xflags = 0xff;
    CHECK_ERR(parse_spec(&s, buf), TC_CART_OK);
    s.name = "";
    CHECK_ERR(parse_spec(&s, buf), TC_CART_OK);
}

static void test_string_rules(void) {
    uint8_t buf[512];
    static const char *bad_ids[] = {"Prog", "pro g", "pro.g", "pro/g", "прог", "012345678901234567890123456789012"};
    for (unsigned i = 0; i < sizeof bad_ids / sizeof *bad_ids; i++) {
        spec_t s = base(TC_CART_LUA);
        s.id = bad_ids[i];
        CHECK_ERR(parse_spec(&s, buf), TC_CART_BAD_FIELD);
        s = base(TC_CART_DATA);
        s.target = bad_ids[i];
        CHECK_ERR(parse_spec(&s, buf), TC_CART_BAD_FIELD);
    }
    spec_t s = base(TC_CART_LUA);
    s.name = "01234567890123456789012345678901234567890123456789012345678901234";
    CHECK_ERR(parse_spec(&s, buf), TC_CART_BAD_FIELD);
    spec_t c[] = {base(TC_CART_LUA), base(TC_CART_LUA), base(TC_CART_WASM), base(TC_CART_WASM),
                  base(TC_CART_DATA), base(TC_CART_DATA), base(TC_CART_DATA)};
    c[0].target = "chip8";
    c[1].id = "";
    c[2].target = "chip8";
    c[3].id = "";
    c[4].id = "prog";
    c[5].target = "";
    c[6].id = "prog"; c[6].target = "";
    for (unsigned i = 0; i < sizeof c / sizeof *c; i++) CHECK_ERR(parse_spec(&c[i], buf), TC_CART_BAD_FIELD);
}

static void test_utf8(void) {
    static const char *good[] = {"", "Ab", "\xd0\x81\xd0\xbb\xd0\xba\xd0\xb0", "\xe6\x97\xa5\xe6\x9c\xac", "\xf0\x9f\x98\x80",
        "\xc2\xa0", "\xe2\x80\xaf", "\xe2\x81\xa5", "\xe2\x81\xaa", "\xf4\x8f\xbf\xbf", "\xed\x9f\xbf", "\xee\x80\x80",
        "\xe2\x80\x8d", "\xe2\x80\xa7", "\xd8\x9b", "\xd8\x9d", "\xef\xbb\xbe", "\xef\xbf\xbd", "\xf0\x9f\x91\xa8\xe2\x80\x8d\xf0\x9f\x91\xa9",
        "\xf0\x9f\xbf\xbf"};
    static const char *bad[] = {"\xc0\x80", "\xc1\xbf", "\xe0\x80\x80", "\xe0\x9f\xbf", "\xf0\x80\x80\x80", "\xf0\x8f\xbf\xbf",
        "\xed\xa0\x80", "\xed\xbf\xbf", "\xf4\x90\x80\x80", "\xf5\x80\x80\x80", "\xf8\x88\x80\x80\x80", "\xff",
        "\xc2\x80", "\xc2\x9f", "\x7f", "\x01", "\x1f", "\xe2\x80\xaa", "\xe2\x80\xab", "\xe2\x80\xac", "\xe2\x80\xad",
        "\xe2\x80\xae", "\xe2\x80\x8e", "\xe2\x80\x8f", "\xd8\x9c", "\xef\xbb\xbf", "\xe2\x80\xa8", "\xe2\x80\xa9",
        "\xef\xbf\xbe", "\xef\xbf\xbf", "\x41\xe2\x80\x8e\x42", "\xe2\x81\xa6", "\xe2\x81\xa7", "\xe2\x81\xa8", "\xe2\x81\xa9", "\xd0", "\x80", "\xe2\x80", "\xc3(",
        "\xe2\x28\xa1", "\xf0\x9f\x98"};
    uint8_t buf[512];
    for (unsigned i = 0; i < sizeof good / sizeof *good; i++) {
        spec_t s = base(TC_CART_LUA);
        s.name = good[i];
        CHECK_ERR(parse_spec(&s, buf), TC_CART_OK);
    }
    for (unsigned i = 0; i < sizeof bad / sizeof *bad; i++) {
        spec_t s = base(TC_CART_LUA);
        s.name = bad[i];
        CHECK_ERR(parse_spec(&s, buf), TC_CART_BAD_FIELD);
    }
}

/* gen_fixtures.py writes the code point ranges that tools/pack.py rejects. */
static void test_name_agrees_with_packer(void) {
    static uint8_t rejected[0x110000];
    uint32_t n;
    uint8_t *txt = load_file("name_reject.txt", &n);
    char *t = (char *)realloc(txt, n + 1);
    t[n] = 0;
    unsigned lo, hi;
    int used;
    for (const char *p = t; sscanf(p, "%x %x%n", &lo, &hi, &used) == 2; p += used)
        for (unsigned c = lo; c <= hi && c < 0x110000; c++) rejected[c] = 1;
    free(t);
    CHECK(rejected[0] && rejected[0x200e] && rejected[0xfffe] && !rejected['a'] && !rejected[0x10ffff]);
    uint8_t buf[512];
    for (uint32_t cp = 0; cp < 0x110000; cp++) {
        char u[5] = {0};
        if (cp < 0x80) u[0] = (char)cp;
        else if (cp < 0x800) { u[0] = (char)(0xc0 | cp >> 6); u[1] = (char)(0x80 | (cp & 0x3f)); }
        else if (cp < 0x10000) { u[0] = (char)(0xe0 | cp >> 12); u[1] = (char)(0x80 | (cp >> 6 & 0x3f)); u[2] = (char)(0x80 | (cp & 0x3f)); }
        else { u[0] = (char)(0xf0 | cp >> 18); u[1] = (char)(0x80 | (cp >> 12 & 0x3f)); u[2] = (char)(0x80 | (cp >> 6 & 0x3f)); u[3] = (char)(0x80 | (cp & 0x3f)); }
        spec_t s = base(TC_CART_LUA);
        s.name = cp ? u : "\x01";
        if (parse_spec(&s, buf) != (rejected[cp] ? TC_CART_BAD_FIELD : TC_CART_OK)) {
            CHECK(!"name acceptance differs from pack.py"); printf("  U+%04X\n", cp); break;
        }
    }
}

static void test_version_before_length(void) {
    static const uint8_t vers[] = {2, 3, 255, 0};
    tc_cart_info ci;
    for (unsigned v = 0; v < sizeof vers; v++)
        for (uint32_t len = 5; len < TC_CART_FIXED_LEN; len++) {
            uint8_t b[TC_CART_FIXED_LEN] = {'T', 'C', 'R', 'T', vers[v], 2};
            int want = vers[v] > TC_CART_FORMAT_VERSION ? TC_CART_TOO_NEW : TC_CART_BAD_FIELD;
            CHECK_ERR(tc_cart_parse(b, len, &ci), want);
            CHECK_ERR(tc_cart_parse_header(b, len, &ci), want);
        }
    uint8_t b[5] = {'T', 'C', 'R', 'T', TC_CART_FORMAT_VERSION};
    CHECK_ERR(tc_cart_parse(b, 5, &ci), TC_CART_TRUNCATED);
    CHECK_ERR(tc_cart_parse(b, 4, &ci), TC_CART_TRUNCATED);
    CHECK_ERR(tc_cart_parse(b, 3, &ci), TC_CART_BAD_MAGIC);
}

static void put32(uint8_t *p, uint32_t v) { memcpy(p, &v, 4); }

static void test_lengths(void) {
    uint8_t buf[512];
    tc_cart_info ci;
    spec_t s = base(TC_CART_LUA);
    uint32_t n = mk_cart(buf, &s);
    put32(buf + 16, BODY_LEN + 1); CHECK_ERR(tc_cart_parse(buf, n, &ci), TC_CART_BAD_FIELD);
    put32(buf + 16, 0xffffffffu);  CHECK_ERR(tc_cart_parse(buf, n, &ci), TC_CART_BAD_FIELD);
    put32(buf + 16, BODY_LEN);
    put32(buf + 12, 0xffffffffu);  CHECK_ERR(tc_cart_parse(buf, n, &ci), TC_CART_BAD_FIELD);
    put32(buf + 12, 0xffffffe0u);  CHECK_ERR(tc_cart_parse_header(buf, n, &ci), TC_CART_BAD_FIELD);
    buf[6] = TC_CART_FLAG_DEFLATE;
    put32(buf + 12, 0xffffffffu);  CHECK_ERR(tc_cart_parse(buf, n, &ci), TC_CART_BAD_FIELD);
    put32(buf + 12, 0x7fffffffu);
    CHECK_ERR(tc_cart_parse(buf, n, &ci), TC_CART_TRUNCATED);
    CHECK_ERR(tc_cart_parse_header(buf, n, &ci), TC_CART_OK);
    CHECK(ci.body == NULL && ci.total_len == ci.header_len + 0x7fffffffu);
    put32(buf + 12, BODY_LEN); put32(buf + 16, 0xffffffffu);
    CHECK_ERR(tc_cart_parse(buf, n, &ci), TC_CART_OK);
    uint8_t *d = g_new(64);
    CHECK_ERR(tc_cart_body(&ci, d, 64), TC_CART_NO_ROOM);
    g_free(d);
}

static void test_header_only(void) {
    uint8_t buf[512];
    tc_cart_info ci;
    spec_t s = base(TC_CART_LUA);
    s.body = NULL; s.body_len = 0;
    uint32_t n = mk_cart(buf, &s);
    CHECK_ERR(tc_cart_parse(buf, n, &ci), TC_CART_OK);
    CHECK_ERR(ci.total_len, n);
    CHECK_ERR(ci.header_len, n);
    uint8_t *d = g_new(0);
    CHECK_ERR(tc_cart_body(&ci, d, 0), TC_CART_OK);
    g_free(d);
    buf[6] = TC_CART_FLAG_DEFLATE;
    CHECK_ERR(tc_cart_parse(buf, n, &ci), TC_CART_OK);
    d = g_new(0);
    CHECK_ERR(tc_cart_body(&ci, d, 0), TC_CART_INFLATE);
    g_free(d);
    s = base(TC_CART_LUA);
    n = mk_cart(buf, &s);
    CHECK_ERR(tc_cart_parse(buf, n - 1, &ci), TC_CART_TRUNCATED);
    CHECK_ERR(tc_cart_parse_header(buf, n - 1, &ci), TC_CART_OK);
    CHECK(ci.body == NULL);
    CHECK_ERR(tc_cart_parse_header(buf, n, &ci), TC_CART_OK);
    CHECK(ci.body == buf + ci.header_len);
}

static void test_names_past_the_end(void) {
    const size_t page = (size_t)sysconf(_SC_PAGESIZE);
    uint8_t *m = mmap(NULL, 2 * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (m == MAP_FAILED || mprotect(m + page, page, PROT_NONE)) { cart_failures++; printf("FAIL no guard page\n"); return; }
    static tc_blob_table t;
    tc_pack p;
    memset(m, 'a', page);
    for (uint32_t have = 0; have < 40; have++) {
        uint8_t *blobs = m + page - (7 + have), *packs = m + page - (3 + have);
        memcpy(blobs, (const uint8_t[]){1, 1, 1, 0, 0, 0, 255}, 7);
        CHECK_ERR(tc_cart_blobs(blobs, 7 + have, &t), TC_CART_BAD_FIELD);
        memcpy(packs, (const uint8_t[]){1, 1, 255}, 3);
        uint32_t pos = 0;
        CHECK_ERR(tc_cart_pack_next(packs, 3 + have, &pos, &p), TC_CART_BAD_FIELD);
        memset(m, 'a', page);
    }
    munmap(m, 2 * page);
}

static void test_extensions(void) {
    uint8_t buf[512];
    tc_cart_info ci;
    static const uint8_t one[] = {0xc0, 2, 0, 'a', 'b'};
    static const uint8_t two[] = {0x0e, 0, 0, 0x81, 3, 0, 1, 2, 3};
    static const uint8_t cut[] = {0xc0, 5, 0, 'a', 'b'};
    static const uint8_t stray1[] = {0xc0};
    static const uint8_t stray2[] = {0xc0, 1};
    const uint8_t *ok[] = {one, two};
    uint32_t ok_n[] = {sizeof one, sizeof two};
    for (int i = 0; i < 2; i++) {
        spec_t s = base(TC_CART_LUA);
        s.tlv = ok[i]; s.tlv_len = ok_n[i];
        uint32_t n = mk_cart(buf, &s);
        CHECK_ERR(tc_cart_parse(buf, n, &ci), TC_CART_OK);
        CHECK_ERR(ci.header_len, TC_CART_FIXED_LEN + 3 + 4 + 4 + ok_n[i]);
        uint8_t *d = g_new(BODY_LEN);
        CHECK_ERR(tc_cart_body(&ci, d, BODY_LEN), TC_CART_OK);
        buf[ci.header_len - 1] ^= 0x40;
        CHECK_ERR(tc_cart_body(&ci, d, BODY_LEN), TC_CART_CRC);
        g_free(d);
    }
    const uint8_t *bad[] = {cut, stray1, stray2};
    uint32_t bad_n[] = {sizeof cut, sizeof stray1, sizeof stray2};
    for (int i = 0; i < 3; i++) {
        spec_t s = base(TC_CART_LUA);
        s.tlv = bad[i]; s.tlv_len = bad_n[i];
        CHECK_ERR(parse_spec(&s, buf), TC_CART_BAD_FIELD);
    }
    for (int tag = 0x0e; tag < 0x100; tag++) {
        const uint8_t rec[] = {(uint8_t)tag, 1, 0, 7};
        spec_t u = base(TC_CART_LUA);
        u.tlv = rec; u.tlv_len = sizeof rec;
        CHECK_ERR(parse_spec(&u, buf), tag >= 0x40 && tag <= 0x7f ? TC_CART_TOO_NEW : TC_CART_OK);
    }
    spec_t s = base(TC_CART_LUA);
    uint32_t n = mk_cart(buf, &s);
    buf[10] = 28;
    CHECK_ERR(tc_cart_parse(buf, n, &ci), TC_CART_BAD_FIELD);
}

static uint32_t help_rec(uint8_t *o, uint8_t tag, const char *text, uint32_t n) {
    o[0] = tag; o[1] = (uint8_t)n; o[2] = (uint8_t)(n >> 8);
    memcpy(o + 3, text, n);
    return 3 + n;
}

static int parse_help(const uint8_t *tlv, uint32_t n, tc_cart_info *ci) {
    static uint8_t buf[1400];
    spec_t s = base(TC_CART_LUA);
    s.tlv = tlv; s.tlv_len = n; s.flags = TC_CART_FLAG_CRITICAL_TLV;
    uint32_t len = mk_cart(buf, &s);
    return tc_cart_parse(buf, len, ci);
}

static void test_help_records(void) {
    uint8_t t[1200];
    tc_cart_info ci;
    uint32_t n = help_rec(t, TC_CART_TLV_HOW, "\xd0\x9a\xd0\xb0\xd0\xbc\xd0\xbd\xd0\xb8", 10);
    n += help_rec(t + n, TC_CART_TLV_CONTROLS, "A=jump", 6);
    CHECK_ERR(parse_help(t, n, &ci), TC_CART_OK);
    CHECK(ci.how.n == 10 && !memcmp(ci.how.p, "\xd0\x9a\xd0\xb0\xd0\xbc\xd0\xbd\xd0\xb8", 10));
    CHECK(ci.controls.n == 6 && !memcmp(ci.controls.p, "A=jump", 6));
    CHECK_ERR(parse_help(NULL, 0, &ci), TC_CART_OK);
    CHECK(ci.how.n == 0 && ci.controls.n == 0);
    n = help_rec(t, TC_CART_TLV_CONTROLS, "A=jump", 6);
    CHECK_ERR(parse_help(t, n, &ci), TC_CART_OK);
    CHECK(ci.controls.n == 6);

    char text[600];
    static const struct { uint8_t tag; uint32_t max; } lim[] = { { TC_CART_TLV_HOW, 480 }, { TC_CART_TLV_CONTROLS, 240 } };
    memset(text, 'x', sizeof text);
    for (int i = 0; i < 2; i++) {
        n = help_rec(t, lim[i].tag, text, lim[i].max);
        CHECK_ERR(parse_help(t, n, &ci), TC_CART_OK);
        n = help_rec(t, lim[i].tag, text, lim[i].max + 1);
        CHECK_ERR(parse_help(t, n, &ci), TC_CART_BAD_FIELD);
        n = help_rec(t, lim[i].tag, text, 0);
        CHECK_ERR(parse_help(t, n, &ci), TC_CART_BAD_FIELD);
        n = help_rec(t, lim[i].tag, "a", 1);
        n += help_rec(t + n, lim[i].tag, "b", 1);
        CHECK_ERR(parse_help(t, n, &ci), TC_CART_BAD_FIELD);
    }
    static const char *const bad[] = { "\x01", "a\tb", "\x7f", "\xc0\x80", "\xed\xa0\x80", "\xff", "\xe2\x80\xa8", "\xe2\x80\xae", "\xd0" };
    for (unsigned i = 0; i < sizeof bad / sizeof *bad; i++) {
        n = help_rec(t, TC_CART_TLV_HOW, bad[i], (uint32_t)strlen(bad[i]));
        CHECK_ERR(parse_help(t, n, &ci), TC_CART_BAD_FIELD);
    }
    n = help_rec(t, TC_CART_TLV_HOW, "a\n\n\xd0\x96", 5);
    CHECK_ERR(parse_help(t, n, &ci), TC_CART_OK);
}

static void test_difficulty_record(void) {
    uint8_t t[200];
    tc_cart_info ci;
    uint32_t n = help_rec(t, TC_CART_TLV_DIFFICULTY, "easy normal hard", 16);
    CHECK_ERR(parse_help(t, n, &ci), TC_CART_OK);
    CHECK(ci.difficulty.n == 16 && !memcmp(ci.difficulty.p, "easy normal hard", 16));
    CHECK_ERR(parse_help(NULL, 0, &ci), TC_CART_OK);
    CHECK(ci.difficulty.n == 0);
    static const struct { const char *text; int ok; } cases[] = {
        { "a b", 1 }, { "a b c d e", 1 }, { "\xd0\x9b\xd1\x91\xd0\xb3\xd0\xba\xd0\xbe \xd0\xa1\xd0\xbb\xd0\xbe\xd0\xb6\xd0\xbd\xd0\xbe", 1 },
        { "0123456789abcdef b", 1 }, { "0123456789abcdefg b", 0 },
        { "only", 0 }, { "a b c d e f", 0 }, { " a b", 0 }, { "a b ", 0 }, { "a  b", 0 }, { "a\nb", 0 }, { "a,b c", 1 },
        { "aaaaaaaaaaaa aaaaaaaaaaaa aaaaaaaaaaaa aaaaaaaaaaaa aaaaaaaaaaaa", 1 }, { "aaaaaaaaaaaaa aaaaaaaaaaaaa aaaaaaaaaaaaa aaaaaaaaaaaaa aaaaaaaaaaaaa", 0 },
        { "a \xff", 0 }, { "a \x01", 0 }, { "a\tb", 0 },
    };
    for (unsigned i = 0; i < sizeof cases / sizeof *cases; i++) {
        n = help_rec(t, TC_CART_TLV_DIFFICULTY, cases[i].text, (uint32_t)strlen(cases[i].text));
        CHECK_ERR(parse_help(t, n, &ci), cases[i].ok ? TC_CART_OK : TC_CART_BAD_FIELD);
    }
    n = help_rec(t, TC_CART_TLV_DIFFICULTY, "", 0);
    CHECK_ERR(parse_help(t, n, &ci), TC_CART_BAD_FIELD);
    n = help_rec(t, TC_CART_TLV_DIFFICULTY, "a b", 3);
    n += help_rec(t + n, TC_CART_TLV_DIFFICULTY, "c d", 3);
    CHECK_ERR(parse_help(t, n, &ci), TC_CART_BAD_FIELD);
}

static void test_made_with_record(void) {
    uint8_t t[200];
    tc_cart_info ci;
    uint32_t n = help_rec(t, TC_CART_TLV_MADE_WITH, "Example tool 5.5 (demo)", 23);
    CHECK_ERR(parse_help(t, n, &ci), TC_CART_OK);
    CHECK(ci.made_with.n == 23 && !memcmp(ci.made_with.p, "Example tool 5.5 (demo)", 23));
    CHECK_ERR(parse_help(NULL, 0, &ci), TC_CART_OK);
    CHECK(ci.made_with.n == 0);
    static const struct { const char *text; int ok; } cases[] = {
        { "x", 1 }, { "\xd0\x9f\xd1\x80\xd0\xb8\xd0\xbc\xd0\xb5\xd1\x80 (\xd0\xb4\xd0\xb5\xd0\xbc\xd0\xbe)", 1 },
        { "123456789012345678901234567890123456789012345678", 1 }, { "1234567890123456789012345678901234567890123456789", 0 },
        { "a\nb", 0 }, { "a\tb", 0 }, { "a \xff", 0 }, { "a \x01", 0 },
    };
    for (unsigned i = 0; i < sizeof cases / sizeof *cases; i++) {
        n = help_rec(t, TC_CART_TLV_MADE_WITH, cases[i].text, (uint32_t)strlen(cases[i].text));
        CHECK_ERR(parse_help(t, n, &ci), cases[i].ok ? TC_CART_OK : TC_CART_BAD_FIELD);
    }
    n = help_rec(t, TC_CART_TLV_MADE_WITH, "", 0);
    CHECK_ERR(parse_help(t, n, &ci), TC_CART_BAD_FIELD);
    n = help_rec(t, TC_CART_TLV_MADE_WITH, "a", 1);
    n += help_rec(t + n, TC_CART_TLV_MADE_WITH, "b", 1);
    CHECK_ERR(parse_help(t, n, &ci), TC_CART_BAD_FIELD);
}

static void test_shelf_record(void) {
    uint8_t t[160];
    tc_cart_info ci;
    uint32_t n = help_rec(t, TC_CART_TLV_SHELF, "Game Boy", 8);
    CHECK_ERR(parse_help(t, n, &ci), TC_CART_OK);
    CHECK(!strcmp(ci.shelf, "Game Boy"));
    CHECK_ERR(parse_help(NULL, 0, &ci), TC_CART_OK);
    CHECK(ci.shelf[0] == 0);
    n = help_rec(t, TC_CART_TLV_SHELF, "\xd0\x9a\xd0\xbb\xd0\xb0\xd1\x81\xd1\x81\xd0\xb8\xd0\xba\xd0\xb0 DOS", 20);
    CHECK_ERR(parse_help(t, n, &ci), TC_CART_OK);
    CHECK(!strcmp(ci.shelf, "\xd0\x9a\xd0\xbb\xd0\xb0\xd1\x81\xd1\x81\xd0\xb8\xd0\xba\xd0\xb0 DOS"));
    n = help_rec(t, TC_CART_TLV_SHELF, "0123456789abcdef0123456789abcdef", 32);
    CHECK_ERR(parse_help(t, n, &ci), TC_CART_OK);
    CHECK(strlen(ci.shelf) == 32);
    n = help_rec(t, TC_CART_TLV_SHELF, "0123456789abcdef0123456789abcdefg", 33);
    CHECK_ERR(parse_help(t, n, &ci), TC_CART_BAD_FIELD);
    n = help_rec(t, TC_CART_TLV_SHELF, "", 0);
    CHECK_ERR(parse_help(t, n, &ci), TC_CART_BAD_FIELD);
    n = help_rec(t, TC_CART_TLV_SHELF, "a\nb", 3);
    CHECK_ERR(parse_help(t, n, &ci), TC_CART_BAD_FIELD);
    n = help_rec(t, TC_CART_TLV_SHELF, "a\x01" "b", 3);
    CHECK_ERR(parse_help(t, n, &ci), TC_CART_BAD_FIELD);
    n = help_rec(t, TC_CART_TLV_SHELF, "a\xff", 2);
    CHECK_ERR(parse_help(t, n, &ci), TC_CART_BAD_FIELD);
    n = help_rec(t, TC_CART_TLV_SHELF, "a", 1);
    n += help_rec(t + n, TC_CART_TLV_SHELF, "b", 1);
    CHECK_ERR(parse_help(t, n, &ci), TC_CART_BAD_FIELD);
}

static void test_hints_record(void) {
    uint8_t t[16];
    tc_cart_info ci;
    uint32_t n = help_rec(t, TC_CART_TLV_HINTS, "\x01", 1);
    CHECK_ERR(parse_help(t, n, &ci), TC_CART_OK);
    CHECK(ci.hints == 1);
    CHECK_ERR(parse_help(NULL, 0, &ci), TC_CART_OK);
    CHECK(ci.hints == 0);
    n = help_rec(t, TC_CART_TLV_HINTS, "\x00", 1);
    CHECK_ERR(parse_help(t, n, &ci), TC_CART_BAD_FIELD);
    n = help_rec(t, TC_CART_TLV_HINTS, "\x01\x01", 2);
    CHECK_ERR(parse_help(t, n, &ci), TC_CART_BAD_FIELD);
    n = help_rec(t, TC_CART_TLV_HINTS, "", 0);
    CHECK_ERR(parse_help(t, n, &ci), TC_CART_BAD_FIELD);
    n = help_rec(t, TC_CART_TLV_HINTS, "\x01", 1);
    n += help_rec(t + n, TC_CART_TLV_HINTS, "\x01", 1);
    CHECK_ERR(parse_help(t, n, &ci), TC_CART_BAD_FIELD);
    static uint8_t buf[200];
    spec_t s = base(TC_CART_DATA);
    n = help_rec(t, TC_CART_TLV_HINTS, "\x01", 1);
    s.tlv = t; s.tlv_len = n; s.flags = TC_CART_FLAG_CRITICAL_TLV;
    CHECK_ERR(tc_cart_parse(buf, mk_cart(buf, &s), &ci), TC_CART_BAD_FIELD);
}

static void test_critical_records(void) {
    static uint8_t buf[200];
    uint8_t t[16];
    tc_cart_info ci;
    spec_t s = base(TC_CART_LUA);
    uint32_t n = help_rec(t, TC_CART_TLV_HINTS, "\x01", 1);
    s.tlv = t; s.tlv_len = n;
    CHECK_ERR(tc_cart_parse(buf, mk_cart(buf, &s), &ci), TC_CART_BAD_FIELD);
    n = help_rec(t, TC_CART_TLV_NEEDS, "\x90\x01\xf0\x00\x20\x00\x00\x00", 8);
    s.tlv_len = n;
    CHECK_ERR(tc_cart_parse(buf, mk_cart(buf, &s), &ci), TC_CART_BAD_FIELD);
    s.flags = TC_CART_FLAG_CRITICAL_TLV;
    CHECK_ERR(tc_cart_parse(buf, mk_cart(buf, &s), &ci), TC_CART_OK);
    CHECK(ci.need.w == 400 && ci.need.h == 240 && ci.need.heap_kb == 32 && !ci.need.min);
    n = help_rec(t, TC_CART_TLV_NEEDS, "\x90\x01\xf0\x00\x20\x00\x00\x00\x01", 9);
    s.tlv_len = n;
    CHECK_ERR(tc_cart_parse(buf, mk_cart(buf, &s), &ci), TC_CART_OK);
    CHECK(ci.need.w == 400 && ci.need.h == 240 && ci.need.min);
    n = help_rec(t, TC_CART_TLV_NEEDS, "\x90\x01\xf0\x00\x20\x00\x00\x00\x00", 9);
    s.tlv_len = n;
    CHECK_ERR(tc_cart_parse(buf, mk_cart(buf, &s), &ci), TC_CART_BAD_FIELD);
    n = help_rec(t, TC_CART_TLV_NEEDS, "\x00\x00\x00\x00\x20\x00\x00\x00\x01", 9);
    s.tlv_len = n;
    CHECK_ERR(tc_cart_parse(buf, mk_cart(buf, &s), &ci), TC_CART_BAD_FIELD);
}

static int32_t mem_reader(void *ctx, uint32_t off, uint8_t *dst, uint32_t n) { memcpy(dst, (const uint8_t *)ctx + off, n); return (int32_t)n; }
static void test_ranged_flag(void) {
    uint8_t buf[512], chunk[5];
    tc_cart_info ci;
    spec_t s = base(TC_CART_DATA);
    s.flags = TC_CART_FLAG_RANGED;
    uint32_t n = mk_cart(buf, &s);
    CHECK_ERR(tc_cart_parse(buf, n, &ci), TC_CART_OK);
    CHECK(ci.flags == TC_CART_FLAG_RANGED && ci.body_len == BODY_LEN && ci.raw_len == BODY_LEN);
    CHECK_ERR(tc_cart_parse_header(buf, ci.header_len, &ci), TC_CART_OK);
    CHECK(ci.body == NULL && ci.total_len == n);
    CHECK_ERR(tc_cart_crc_stream(&ci, mem_reader, buf, chunk, sizeof chunk), TC_CART_OK);
    buf[n - 1] ^= 1;
    CHECK_ERR(tc_cart_crc_stream(&ci, mem_reader, buf, chunk, sizeof chunk), TC_CART_CRC);
    buf[n - 1] ^= 1;
    buf[20] ^= 1;
    CHECK_ERR(tc_cart_parse_header(buf, n, &ci), TC_CART_OK);
    CHECK_ERR(tc_cart_crc_stream(&ci, mem_reader, buf, chunk, sizeof chunk), TC_CART_CRC);
    s.min_engine = 2;
    CHECK_ERR(parse_spec(&s, buf), TC_CART_TOO_NEW);
    s.min_engine = 1;
    for (int t = TC_CART_WASM; t <= TC_CART_LUA; t++) { s.type = (uint8_t)t; s.id = "prog"; s.target = ""; CHECK_ERR(parse_spec(&s, buf), TC_CART_BAD_FIELD); }
    s = base(TC_CART_DATA);
    s.flags = TC_CART_FLAG_RANGED | TC_CART_FLAG_BLOBS; CHECK_ERR(parse_spec(&s, buf), TC_CART_BAD_FIELD);
    s.flags = TC_CART_FLAG_RANGED | TC_CART_FLAG_PACKS; CHECK_ERR(parse_spec(&s, buf), TC_CART_BAD_FIELD);
    s.flags = TC_CART_FLAG_RANGED | 128u; CHECK_ERR(parse_spec(&s, buf), TC_CART_TOO_NEW);
    s.flags = TC_CART_FLAG_DEFLATE; CHECK_ERR(tc_cart_crc_stream(&(tc_cart_info){ .flags = TC_CART_FLAG_DEFLATE }, mem_reader, buf, chunk, sizeof chunk), TC_CART_BAD_FIELD);
}

static void test_aot_record(void) {
    uint8_t buf[512];
    tc_cart_info ci;
    uint8_t rec[3 + TC_CART_AOT_TLV_LEN] = {TC_CART_TLV_AOT, TC_CART_AOT_TLV_LEN, 0, 1, 1, 0, 0, 0, 1, 0, 100, 0, 0, 0, 5, 0, 0, 0, 0x78, 0x56, 0x34, 0x12};
    uint8_t twice[2 * sizeof rec];
    memcpy(twice, rec, sizeof rec); memcpy(twice + sizeof rec, rec, sizeof rec);
    spec_t s = base(TC_CART_WASM);
    s.flags = TC_CART_FLAG_CRITICAL_TLV; s.tlv = rec; s.tlv_len = sizeof rec;
    uint32_t n = mk_cart(buf, &s);
    memset(buf + n, 0xAB, 5);
    CHECK_ERR(tc_cart_parse(buf, n, &ci), TC_CART_OK);
    CHECK(ci.aot.chip == 1 && ci.aot.abi == 1 && ci.aot.mem_bytes == 65536 && ci.aot.elf_len == 100 && ci.aot.part_len == 5 && ci.aot.crc32 == 0x12345678);
    CHECK(ci.load_len == n && ci.total_len == n + 5 && ci.body && !ci.part);
    uint8_t *d = g_new(BODY_LEN);
    CHECK_ERR(tc_cart_body(&ci, d, BODY_LEN), TC_CART_OK);
    g_free(d);
    CHECK_ERR(tc_cart_parse(buf, n + 5, &ci), TC_CART_OK);
    CHECK(ci.part == buf + n);
    s.flags = 0; CHECK_ERR(parse_spec(&s, buf), TC_CART_BAD_FIELD);
    s.flags = TC_CART_FLAG_CRITICAL_TLV; s.type = TC_CART_LUA; CHECK_ERR(parse_spec(&s, buf), TC_CART_BAD_FIELD);
    s.type = TC_CART_WASM; s.tlv = twice; s.tlv_len = sizeof twice; CHECK_ERR(parse_spec(&s, buf), TC_CART_BAD_FIELD);
    s.tlv = rec; rec[1] = TC_CART_AOT_TLV_LEN - 1; s.tlv_len = sizeof rec - 1; CHECK_ERR(parse_spec(&s, buf), TC_CART_BAD_FIELD);
    rec[1] = TC_CART_AOT_TLV_LEN; s.tlv_len = sizeof rec; rec[14] = 0; CHECK_ERR(parse_spec(&s, buf), TC_CART_BAD_FIELD);
}

void test_cart_fields(void) {
    test_aot_record();
    test_ranged_flag();
    test_valid();
    test_string_rules();
    test_utf8();
    test_name_agrees_with_packer();
    test_version_before_length();
    test_lengths();
    test_header_only();
    test_extensions();
    test_help_records();
    test_names_past_the_end();
    test_critical_records();
    test_difficulty_record();
    test_made_with_record();
    test_shelf_record();
    test_hints_record();
}
