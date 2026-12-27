#include "test.h"

static void reset(int scale) { tc_set_scale(scale); tc_color(1); tc_fillp(0); tc_fillp_opaque(0); }

static void test_clip(void) {
    reset(1);
    int w = tc_width(), h = tc_height();
    tc_pset(-1, 0, 1); tc_pset(0, -1, 1); tc_pset(w, 0, 1); tc_pset(0, h, 1);
    CHECK_EQ(count_ink(), 0);
    tc_pset(0, 0, 1); tc_pset(w - 1, h - 1, 1);
    CHECK_EQ(count_ink(), 2);
    CHECK_EQ(tc_pget(-1, 0), 0);
    CHECK_EQ(tc_pget(w, 0), 0);

    tc_cls(0); tc_rectfill(-10, -10, 20, 20);
    CHECK_EQ(count_ink(), 100);
    tc_cls(0); tc_rectfill(w - 5, h - 5, 20, 20);
    CHECK_EQ(count_ink(), 25);
    tc_cls(0); tc_rectfill(-5, 100, 10, 3);
    CHECK_EQ(count_ink(), 15);
    tc_cls(0); tc_rectfill(w - 5, 100, 10, 3);
    CHECK_EQ(count_ink(), 15);
    tc_cls(0); tc_rectfill(100, -1, 4, 4);
    CHECK_EQ(count_ink(), 12);
    tc_cls(0); tc_rectfill(100, h - 1, 4, 4);
    CHECK_EQ(count_ink(), 4);
    tc_cls(0); tc_hline(-1000, 1000, 5);
    CHECK_EQ(count_ink(), w);
    tc_cls(0); tc_hline(0, 10, -1); tc_hline(0, 10, h);
    CHECK_EQ(count_ink(), 0);
    tc_cls(0); tc_rect(-1, -1, w + 2, h + 2);
    CHECK_EQ(count_ink(), 0);
    tc_cls(0); tc_rect(0, 0, w, h);
    CHECK_EQ(count_ink(), 2 * w + 2 * (h - 2));
    tc_cls(0); tc_line(-50, -50, 60, 60);
    CHECK_EQ(count_ink(), 61);
    CHECK_EQ(tc_pget(0, 0), 1); CHECK_EQ(tc_pget(60, 60), 1);
    tc_cls(0); tc_circfill(0, 0, 20);
    CHECK(count_ink() > 330 && count_ink() < 370);
    tc_cls(0); tc_circ(-100, -100, 50); tc_circfill(w + 100, h + 100, 10);
    CHECK_EQ(count_ink(), 0);

    tc_cls(0); tc_clip(10, 10, 20, 20); tc_rectfill(0, 0, 400, 240);
    CHECK_EQ(count_ink(), 400);
    CHECK_EQ(tc_pget(9, 10), 0); CHECK_EQ(tc_pget(10, 10), 1);
    CHECK_EQ(tc_pget(29, 29), 1); CHECK_EQ(tc_pget(30, 29), 0);
    tc_clip(-5, -5, 5000, 5000);
    tc_cls(0); tc_rectfill(0, 0, 400, 240);
    CHECK_EQ(count_ink(), w * h);
    tc_clip_reset();
    tc_cls(0); tc_camera(10, 10); tc_pset(10, 10, 1);
    tc_camera(0, 0);
    CHECK_EQ(tc_pget(0, 0), 1);
    CHECK_EQ(tc_pget(10, 10), 0);
}

static void test_patterns(void) {
    reset(1);
    tc_fillp(2); tc_rectfill(0, 0, 16, 16);
    CHECK_EQ(count_ink(), 128);
    tc_cls(0); tc_fillp(3); tc_rectfill(0, 0, 16, 16);
    CHECK_EQ(count_ink(), 64);
    tc_cls(0); tc_fillp(4); tc_rectfill(0, 0, 16, 16);
    CHECK_EQ(count_ink(), 192);
    tc_cls(0); tc_fillp(0); tc_rectfill(0, 0, 16, 16);
    CHECK_EQ(count_ink(), 256);
    tc_cls(0); tc_fillp(1); tc_rectfill(0, 0, 16, 16);
    CHECK_EQ(count_ink(), 0);
    tc_cls(0); tc_fillp(8); tc_rectfill(0, 0, 16, 16);
    CHECK_EQ(count_ink(), 16);
    tc_cls(0); tc_fillp(2); tc_rectfill(3, 5, 8, 8);
    CHECK_EQ(count_ink(), 32);
    CHECK_EQ(tc_pget(4, 6), 1); CHECK_EQ(tc_pget(5, 6), 0); CHECK_EQ(tc_pget(5, 7), 1);
    tc_cls(0); tc_camera(1, 0); tc_rectfill(10, 0, 1, 1); tc_camera(0, 0);
    CHECK_EQ(tc_pget(9, 0), 0);
    tc_cls(0); tc_camera(0, 0); tc_rectfill(10, 0, 1, 1);
    CHECK_EQ(tc_pget(10, 0), 1);

    static const uint8_t custom[8] = {0xF0, 0xF0, 0xF0, 0xF0, 0x0F, 0x0F, 0x0F, 0x0F};
    tc_cls(0); tc_fillp_custom(custom); tc_rectfill(0, 0, 8, 8);
    CHECK_EQ(count_ink(), 32);
    CHECK_EQ(tc_pget(0, 0), 1); CHECK_EQ(tc_pget(4, 0), 0); CHECK_EQ(tc_pget(4, 4), 1);

    tc_cls(1); tc_fillp(2); tc_fillp_opaque(1); tc_rectfill(0, 0, 16, 16);
    CHECK_EQ(count_ink(), tc_width() * tc_height() - 256 + 128);
    tc_cls(1); tc_fillp_opaque(0); tc_rectfill(0, 0, 16, 16);
    CHECK_EQ(count_ink(), tc_width() * tc_height());
    tc_fillp(0); tc_color(0); tc_rectfill(0, 0, 16, 16);
    CHECK_EQ(count_ink(), tc_width() * tc_height() - 256);
    tc_fillp(2); tc_fillp_opaque(0); tc_color(1); tc_fillp(0);
    tc_cls(0); tc_fillp(2); tc_circfill(50, 50, 10);
    long half = count_ink();
    tc_cls(0); tc_fillp(0); tc_circfill(50, 50, 10);
    long full = count_ink();
    CHECK(half * 2 >= full - 8 && half * 2 <= full + 8);
    tc_fillp(0);
    tc_fillp(99);
    tc_cls(0); tc_rectfill(0, 0, 4, 4);
    CHECK_EQ(count_ink(), 16);
}

static void check_blit(const tc_sprite *s, int flags, int w, int h, const char *const *rows, int line) {
    tc_cls(0);
    tc_blit(s, 20, 30, flags);
    if (!region_matches(20, 30, w, h, rows) || count_ink() != 3) {
        test_failures++;
        printf("FAIL %s:%d: blit flags=%d mismatch\n", __FILE__, line, flags);
    }
}

static void test_blit(void) {
    reset(1);
    static const uint8_t bits[2] = {0xC0, 0x80};
    tc_sprite s = {3, 2, bits, 0};
    const char *const base[] = {"##.", "#.."};
    const char *const fx[] = {".##", "..#"};
    const char *const fy[] = {"#..", "##."};
    const char *const r1[] = {"##", ".#", ".."};
    const char *const r2[] = {"..#", ".##"};
    const char *const r3[] = {"..", "#.", "##"};
    const char *const fxr1[] = {"..", ".#", "##"};
    check_blit(&s, 0, 3, 2, base, __LINE__);
    check_blit(&s, TC_FLIP_X, 3, 2, fx, __LINE__);
    check_blit(&s, TC_FLIP_Y, 3, 2, fy, __LINE__);
    check_blit(&s, 1 << TC_ROT_SHIFT, 2, 3, r1, __LINE__);
    check_blit(&s, 2 << TC_ROT_SHIFT, 3, 2, r2, __LINE__);
    check_blit(&s, 3 << TC_ROT_SHIFT, 2, 3, r3, __LINE__);
    check_blit(&s, TC_FLIP_X | (1 << TC_ROT_SHIFT), 2, 3, fxr1, __LINE__);

    tc_cls(1); tc_blit(&s, 20, 30, 0);
    CHECK_EQ(count_ink(), tc_width() * tc_height());
    tc_blit(&s, 20, 30, TC_OPAQUE);
    CHECK_EQ(count_ink(), tc_width() * tc_height() - 3);
    static const uint8_t mask[2] = {0xC0, 0xC0};
    tc_sprite m = {3, 2, bits, mask};
    tc_cls(1); tc_blit(&m, 20, 30, TC_OPAQUE);
    CHECK_EQ(count_ink(), tc_width() * tc_height() - 1);
    CHECK_EQ(tc_pget(21, 31), 0);

    tc_cls(0); tc_blit(&s, -1, -1, 0);
    CHECK_EQ(count_ink(), 0);
    tc_blit(&s, -1, 0, 0);
    CHECK_EQ(count_ink(), 1);
    tc_cls(0); tc_blit(&s, tc_width() - 1, tc_height() - 1, 0);
    CHECK_EQ(count_ink(), 1);
    static const uint8_t wide[2 * 2] = {0xFF, 0x80, 0x00, 0x00};
    tc_sprite ws = {9, 2, wide, 0};
    tc_cls(0); tc_blit(&ws, 0, 0, TC_FLIP_X);
    CHECK_EQ(count_ink(), 9); CHECK_EQ(tc_pget(8, 0), 1); CHECK_EQ(tc_pget(0, 0), 1);
    tc_cls(0); tc_blit(&ws, 0, 0, 1 << TC_ROT_SHIFT);
    CHECK_EQ(count_ink(), 9); CHECK_EQ(tc_pget(1, 8), 1); CHECK_EQ(tc_pget(0, 8), 0);
}

void test_gfx(void) {
    test_clip();
    test_patterns();
    test_blit();
}
