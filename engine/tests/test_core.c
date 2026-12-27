#include "phys.h"
#include <stdlib.h>
#include "test.h"

int test_failures;

static void test_utf8(void) {
    struct { const char *s; uint32_t cp; int len; } t[] = {
        {"A", 'A', 1}, {"\xD0\x96", 0x416, 2}, {"\xE2\x82\xAC", 0x20AC, 3},
        {"\xF0\x9F\x98\x80", 0x1F600, 4}, {"\xD1\x91", 0x451, 2},
        {"\x80", '?', 1},
        {"\xC0\x80", '?', 2},
        {"\xC1\xBF", '?', 2},
        {"\xE0\x80\x80", '?', 3},
        {"\xF0\x80\x80\x80", '?', 4},
        {"\xED\xA0\x80", '?', 3},
        {"\xED\xBF\xBF", '?', 3},
        {"\xF4\x90\x80\x80", '?', 4},
        {"\xE2\x82" "A", '?', 1},
        {"\xC3", '?', 1},
        {"\xFF", '?', 1}, {"\xF8\x88\x80\x80\x80", '?', 1},
    };
    for (size_t i = 0; i < sizeof t / sizeof t[0]; i++) {
        const char *p = t[i].s;
        uint32_t cp = tc_utf8_next(&p);
        CHECK_EQ(cp, t[i].cp);
        CHECK_EQ(p - t[i].s, t[i].len);
    }
    const char *e = "";
    CHECK_EQ(tc_utf8_next(&e), 0);
}

static void test_text(void) {
    tc_set_scale(1);
    CHECK_EQ(tc_text_width("Hello"), 30);
    CHECK_EQ(tc_text_width("ab\ncde"), 18);
    CHECK_EQ(tc_text_width("\xD0\x9F\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82"), 36);
    CHECK_EQ(tc_text_width(""), 0);
    CHECK(memcmp(tc_glyph(0x3042), tc_glyph('?'), tc_font_h()) == 0);
    CHECK(memcmp(tc_glyph(0x416), tc_glyph('X'), tc_font_h()) != 0);
    tc_cls(0); tc_color(1);
    CHECK_EQ(tc_text("A", 10, 20), 6);
    CHECK_EQ(tc_pget(12, 21), 1);
    CHECK_EQ(tc_pget(10, 21), 0);
    CHECK_EQ(tc_pget(15, 22), 0);
    tc_cls(0);
    tc_text("a\nb", 0, 0);
    CHECK(count_ink() > 0);
    CHECK(tc_pget(0, 15) == 1 || tc_pget(1, 14) == 1 || tc_pget(0, 14) == 1);
    tc_cls(0);
    tc_camera(-5, -5);
    tc_text("A", 0, 0);
    tc_camera(0, 0);
    CHECK_EQ(tc_pget(7, 6), 1);
}

static void test_text_axes(void) {
    static uint8_t one[T_PHYS_BYTES], two[T_PHYS_BYTES];
    tc_set_scale(1);
    tc_cls(0); tc_color(1);
    CHECK_EQ(tc_text_scaled("A", 10, 20, 3, 1), 18);
    tc_cls(0); tc_color(1);
    tc_text_scaled("a\nb", 0, 0, 1, 2);
    CHECK_EQ(tc_pget(0, tc_font_h() * 2 - 1) + tc_pget(1, tc_font_h() * 2 - 1) + tc_pget(2, tc_font_h() * 2 - 1) + tc_pget(3, tc_font_h() * 2 - 1) + tc_pget(4, tc_font_h() * 2 - 1) + tc_pget(5, tc_font_h() * 2 - 1), 0);
    tc_cls(1); tc_color(1);
    CHECK_EQ(tc_text_outline("Ab", 20, 20, 2, 3), 24);
    tc_present(one);
    tc_cls(1);
    tc_color(0);
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
            if (dx || dy) tc_text_scaled("Ab", 20 + dx * 2, 20 + dy * 3, 2, 3);
    tc_color(1);
    tc_text_scaled("Ab", 20, 20, 2, 3);
    tc_present(two);
    CHECK(memcmp(one, two, tc_phys_bytes()) == 0);
}

static void test_text_scaled(void) {
    tc_set_scale(1);
    CHECK_EQ(tc_text_scaled("A", 10, 20, 3, 3), 18);
    CHECK_EQ(tc_pget(14, 27), 1);
    CHECK_EQ(tc_pget(20, 28), 1);
    CHECK_EQ(tc_pget(12, 27), 0);
    CHECK_EQ(tc_pget(22, 27), 0);
    CHECK_EQ(tc_pget(17, 27), 0);
    CHECK_EQ(tc_pget(14, 25), 0);
    tc_cls(0);
    tc_text("Hi\nx", 7, 3);
    static uint8_t plain[T_PHYS_BYTES], scaled[T_PHYS_BYTES];
    tc_present(plain);
    tc_cls(0);
    tc_text_scaled("Hi\nx", 7, 3, 1, 1);
    tc_present(scaled);
    CHECK(memcmp(plain, scaled, tc_phys_bytes()) == 0);
    CHECK_EQ(tc_text_scaled("ab\ncde", 0, 0, 2, 2), 36);
    CHECK_EQ(tc_text_scaled("A", 0, 0, 0, 0), 6);
    CHECK_EQ(tc_text_scaled("A", 0, 0, 99, 99), 48);
    tc_cls(0);
    tc_text_scaled("a\nb", 0, 0, 2, 2);
    long top = 0, bottom = 0;
    for (int y = 0; y < tc_height(); y++)
        for (int x = 0; x < 12; x++) { if (y < 2 * tc_font_h()) top += tc_pget(x, y); else bottom += tc_pget(x, y); }
    CHECK(top > 0 && bottom > 0);
    tc_cls(0);
    tc_clip(4, 4, 20, 40);
    tc_text_scaled("W", 0, 0, 8, 8);
    tc_clip_reset();
    long inside = 0;
    for (int y = 0; y < tc_height(); y++)
        for (int x = 0; x < tc_width(); x++)
            if (tc_pget(x, y)) { inside++; CHECK(x >= 4 && x < 24 && y >= 4 && y < 44); }
    CHECK(inside > 0);
    tc_cls(0);
    tc_camera(-5, -5);
    tc_text_scaled("A", 0, 0, 2, 2);
    tc_camera(0, 0);
    CHECK_EQ(tc_pget(5 + 4, 5 + 2), 1);
    tc_cls(0);
}

static void test_prng(void) {
    static const uint32_t ref[6] = {0xa15c02b7u, 0x7b47f409u, 0xba1d3330u,
                                    0x83d2f293u, 0xbfa4784bu, 0xcbed606eu};
    tc_srand_seq(42, 54);
    for (int i = 0; i < 6; i++) CHECK_EQ(tc_rand(), ref[i]);
    tc_srand(42);
    uint32_t a = tc_rand(), b = tc_rand();
    tc_srand(42);
    CHECK_EQ(tc_rand(), a);
    CHECK_EQ(tc_rand(), b);
    CHECK_EQ(a, ref[0]);             /* tc_srand uses sequence 54 */
    tc_srand(7);
    uint32_t c = tc_rand();
    tc_srand(8);
    CHECK(tc_rand() != c);
    int hist[6] = {0};
    tc_srand(1);
    for (int i = 0; i < 6000; i++) {
        uint32_t r = tc_rnd(6);
        CHECK(r < 6);
        if (r < 6) hist[r]++;
    }
    for (int i = 0; i < 6; i++) CHECK(hist[i] > 800 && hist[i] < 1200);
    CHECK_EQ(tc_rnd(0), 0);
    CHECK_EQ(tc_rnd(1), 0);
}

int main(int argc, char **argv) {
    if (argc == 4 && strcmp(argv[1], "--dump-font") == 0) { dump_font(argv[2], atoi(argv[3])); return 0; }
    test_utf8();
    test_text();
    test_text_scaled();
    test_text_axes();
    test_font();
    test_cjk();
    test_lang();
    test_prng();
    test_gfx();
    test_present();
    test_present_border();
    test_sys();
    test_extreme();
    test_system();
    test_invert();
    test_chords();
    test_backlight();
    test_kbd();
    test_colors();
    test_settings();
    test_music();
    test_music_inst();
    test_pcm();
    test_music_grid();
    test_music_mod();
    if (test_failures) { printf("%d check(s) failed\n", test_failures); return 1; }
    printf("all tests passed\n");
    return 0;
}
