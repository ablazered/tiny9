#include "test.h"

static const int CELL_W[TC_FONTS] = {6, 6, 8}, CELL_H[TC_FONTS] = {10, 12, 16};

static void utf8(uint32_t cp, char *out) {
    int n = cp < 0x80 ? 1 : cp < 0x800 ? 2 : cp < 0x10000 ? 3 : 4;
    if (n == 1) out[0] = (char)cp;
    else {
        out[0] = (char)((0xF00 >> n) | (cp >> (6 * (n - 1))));
        for (int i = 1; i < n; i++) out[i] = (char)(0x80 | ((cp >> (6 * (n - 1 - i))) & 0x3F));
    }
    out[n] = 0;
}

static int ink_in(uint32_t cp, int *inside) {
    const int w = tc_font_w(), h = tc_font_h();
    char s[5];
    utf8(cp, s);
    tc_cls(0);
    tc_color(1);
    tc_text(s, w, h);
    int all = 0;
    *inside = 0;
    for (int y = 0; y < 3 * h; y++)
        for (int x = 0; x < 4 * w; x++) {
            int v = tc_pget(x, y);
            all += v;
            if (x >= w && x < 3 * w && y >= h && y < 2 * h) *inside += v;
        }
    return all;
}

static void test_width(void) {
    for (int id = 0; id < TC_FONTS; id++) {
        const int w = CELL_W[id];
        tc_font(id);
        CHECK_EQ(tc_cells('A'), 1);
        CHECK_EQ(tc_cells(0x4E2D), 2);
        CHECK_EQ(tc_cells(0x3042), 2);
        CHECK_EQ(tc_cells(0x30AB), 2);
        CHECK_EQ(tc_cells(0xFF0C), 2);
        CHECK_EQ(tc_cells(0x0416), 1);
        CHECK_EQ(tc_text_width("\xE4\xB8\xAD\xE6\x96\x87"), 4 * w);
        CHECK_EQ(tc_text_width("A\xE4\xB8\xAD" "B"), 4 * w);
        CHECK_EQ(tc_text_width("\xE3\x81\x82\xE3\x81\x84\xE3\x81\x86\n\xE3\x81\x82"), 6 * w);
        CHECK_EQ(tc_text_scaled("\xE4\xB8\xAD", 0, 0, 3, 3), 6 * w);
        tc_text_step(4);
        CHECK_EQ(tc_text_width("\xE4\xB8\xAD" "A"), 12);
        tc_text_step(0);
    }
    tc_font(0);
}

static void test_drawing(void) {
    static const uint32_t SAMPLE[] = {0x4E2D, 0x6587, 0x8BED, 0x8A00, 0x3042, 0x30AB, 0x3001, 0xFF1A};
    for (int id = 0; id < TC_FONTS; id++) {
        tc_font(id);
        for (unsigned i = 0; i < sizeof SAMPLE / sizeof *SAMPLE; i++) {
            int inside, all = ink_in(SAMPLE[i], &inside);
            CHECK(inside > 0);
            CHECK_EQ(all, inside);
        }
        int inside;
        ink_in(0x4E2D, &inside);
        long left = 0, right = 0, edge = 0;
        const int w = CELL_W[id], h = CELL_H[id];
        for (int y = h; y < 2 * h; y++)
            for (int x = w; x < 3 * w; x++) {
                int v = tc_pget(x, y);
                if (x < 2 * w) left += v; else right += v;
                if (x == w || x == 3 * w - 1 || y == h || y == 2 * h - 1) edge += v;
            }
        CHECK(left > 0 && right > 0);
        if (id == TC_FONTS - 1) CHECK_EQ(edge, 0);
        tc_cls(0); tc_color(1);
        tc_text_scaled("\xE4\xB8\xAD", 0, 0, 2, 2);
        long big = count_ink();
        ink_in(0x4E2D, &inside);
        CHECK_EQ(big, 4L * inside);
    }
    tc_font(0);
}

static void test_coverage(void) {
    for (int id = 0; id < TC_FONTS; id++) {
        tc_font(id);
        int blank = 0, hanzi = 0;
        for (uint32_t cp = 0x3041; cp <= 0x30FA; cp++) {
            int inside;
            if (cp == 0x3097 || (cp >= 0x3098 && cp <= 0x30A0)) continue;
            ink_in(cp, &inside);
            if (!inside) { printf("font %d: U+%04X is blank\n", id, cp); blank++; }
        }
        CHECK_EQ(blank, 0);
        for (uint32_t cp = 0x4E00; cp <= 0x9FA5; cp++) { int inside; ink_in(cp, &inside); hanzi += inside > 0; }
        CHECK(hanzi > (id == 0 ? 5900 : 6700));                                          /* GB2312 has 6763 hanzi. The font lacks 37 of them at 12 px and 819 at 10 px. */
        int inside;
        CHECK_EQ(ink_in(0x3000, &inside), 0);
        CHECK_EQ(tc_text_width("\xE3\x80\x80"), 2 * CELL_W[id]);
    }
    tc_font(0);
}

static void test_break_rule(void) {
    CHECK(tc_break_ok(0x4E00, 0x4E8C));
    CHECK(tc_break_ok('a', 0x4E00));
    CHECK(tc_break_ok(0x4E00, 'a'));
    CHECK(!tc_break_ok('a', 'b'));
    CHECK(!tc_break_ok(0x4E00, 0xFF0C));
    CHECK(!tc_break_ok(0x4E00, 0x3002));
    CHECK(!tc_break_ok(0x4E00, 0x300D));
    CHECK(!tc_break_ok(0x3042, 0x30FC));
    CHECK(!tc_break_ok(0x300C, 0x4E00));
    CHECK(!tc_break_ok(0xFF08, 0x4E00));
    CHECK(tc_break_ok(0x3002, 0x4E00));
}

static void test_fit(void) {
    char out[64];
    tc_font(0);
    CHECK_EQ(tc_text_fit("Hello", 30, out, sizeof out), 0);
    CHECK(!strcmp(out, "Hello"));
    CHECK_EQ(tc_text_fit("Hello world", 36, out, sizeof out), 1);
    CHECK(!strcmp(out, "Hello\xE2\x80\xA6"));
    CHECK(tc_text_width(out) <= 36);
    const char *zh = "\xE4\xB8\xAD\xE6\x96\x87\xE6\xB5\x8B\xE8\xAF\x95\xE6\x96\x87\xE5\xAD\x97";
    CHECK_EQ(tc_text_fit(zh, 40, out, sizeof out), 1);
    CHECK(!strcmp(out, "\xE4\xB8\xAD\xE6\x96\x87\xE2\x80\xA6"));
    CHECK(tc_text_width(out) <= 40);
    CHECK_EQ(tc_text_fit(zh, 5, out, sizeof out), 1);
    CHECK(!strcmp(out, "\xE2\x80\xA6") || !strcmp(out, ""));
    tc_text_fit(zh, 1000, out, 8);
    CHECK_EQ(strlen(out), 6);
}

void test_cjk(void) {
    tc_set_scale(1);
    test_width();
    test_drawing();
    test_coverage();
    test_break_rule();
    test_fit();
}
