#include "test.h"
#include "run.h"

static const int CELL_W[TC_FONTS] = {6, 6, 8};

static void test_wrap(void) {
    const char *zh = "\xE8\xBF\x99\xE6\x98\xAF\xE4\xB8\x80\xE4\xB8\xAA\xE5\xBE\x88\xE9\x95\xBF\xE7\x9A\x84\xE5\x8F\xA5\xE5\xAD\x90\xE9\x9C\x80\xE8\xA6\x81\xE6\x8D\xA2\xE8\xA1\x8C";
    for (int id = 0; id < TC_FONTS; id++) {
        const int w = CELL_W[id];
        tc_font(id);
        CHECK_EQ(tc_textbox(zh, (int)strlen(zh), 0, 0, 10 * w, 0, 0), 3);
        CHECK_EQ(tc_textbox(zh, (int)strlen(zh), 0, 0, 26 * w, 0, 0), 1);
        CHECK_EQ(tc_textbox(zh, (int)strlen(zh), 0, 0, 25 * w, 0, 0), 2);
        CHECK_EQ(tc_textbox(zh, (int)strlen(zh), 0, 0, w, 0, 0), 13);
        const char *mixed = "Tiny9 \xE5\xBC\x95\xE6\x93\x8E \xE7\x89\x88\xE6\x9C\xAC";
        CHECK_EQ(tc_textbox(mixed, (int)strlen(mixed), 0, 0, 8 * w, 0, 0), 2);
        const char *punct = "\xE4\xB8\x80\xE4\xBA\x8C\xE4\xB8\x89\xE5\x9B\x9B\xEF\xBC\x8C\xE4\xBA\x94";
        CHECK_EQ(tc_textbox(punct, (int)strlen(punct), 0, 0, 9 * w, 0, 0), 2);
    }
    tc_font(0);
}

static void test_kinsoku_drawn(void) {
    const char *s = "\xE4\xB8\x80\xE4\xBA\x8C\xE4\xB8\x89\xE5\x9B\x9B\xEF\xBC\x8C\xE4\xBA\x94";
    tc_font(1);
    tc_cls(0); tc_color(1);
    tc_textbox(s, (int)strlen(s), 0, 0, 9 * 6, 0, 1);
    long first = 0, second = 0;
    for (int y = 0; y < 12; y++) for (int x = 0; x < 9 * 6; x++) first += tc_pget(x, y);
    for (int y = 12; y < 24; y++) for (int x = 0; x < 9 * 6; x++) second += tc_pget(x, y);
    long first_wide = 0;
    for (int y = 0; y < 12; y++) for (int x = 6 * 6; x < 9 * 6; x++) first_wide += tc_pget(x, y);
    CHECK(first > 0 && second > 0);
    CHECK_EQ(first_wide, 0);
    tc_font(0);
}


enum { SNAP_MAX = 400 * 300 };
static void snapshot(uint8_t *out) {
    for (int y = 0; y < tc_height(); y++) for (int x = 0; x < tc_width(); x++) out[y * tc_width() + x] = (uint8_t)tc_pget(x, y);
}

static void expect_error_lines(const char *glyph, int cells, int chars) {
    static uint8_t got[SNAP_MAX], want[SNAP_MAX];
    tc_font(0);
    const int per_line = (tc_width() - 4) / tc_font_w() / cells;
    char text[400] = "";
    for (int i = 0; i < chars; i++) strcat(text, glyph);
    tc_run_clear_error();
    tc_run_fail("", text);
    tc_run_draw_error();
    snapshot(got);
    tc_cls(0); tc_color(1);
    char line[400];
    for (int at = 0, row = 0; at < chars; at += per_line, row++) {
        line[0] = 0;
        for (int i = at; i < at + per_line && i < chars; i++) strcat(line, glyph);
        tc_text(line, 2, 4 + row * tc_font_h());
    }
    tc_text(tc_back_text(), 2, tc_height() - tc_font_h() - 2);
    snapshot(want);
    CHECK(memcmp(got, want, (size_t)tc_width() * (size_t)tc_height()) == 0);
    CHECK(!strstr(tc_run_error(), "?"));
    tc_run_clear_error();
}

static void test_error_screen_wrap(void) {
    expect_error_lines("\xD0\xB6", 1, 3 * ((tc_width() - 4) / tc_font_w()) / 2 + 1);
    expect_error_lines("\xE6\xB1\x89", 2, 3 * ((tc_width() - 4) / tc_font_w()) / 4 + 1);
}

static void test_utf8_cut(void) {
    const char *s = "a\xD0\xB6\xD0\xB6\xE6\xB1\x89z";
    CHECK_EQ(tc_utf8_cut(s, 0), 0);
    CHECK_EQ(tc_utf8_cut(s, 1), 1);
    CHECK_EQ(tc_utf8_cut(s, 2), 1);
    CHECK_EQ(tc_utf8_cut(s, 3), 3);
    CHECK_EQ(tc_utf8_cut(s, 6), 5);
    CHECK_EQ(tc_utf8_cut(s, 8), 8);
}

void test_cjk_wrap(void) {
    test_error_screen_wrap();
    test_utf8_cut();
    test_wrap();
    test_kinsoku_drawn();
}
