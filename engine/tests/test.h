#ifndef TEST_H
#define TEST_H
#include <stdio.h>
#include <string.h>
#include "tc.h"

extern int test_failures;
#define CHECK(cond) do { if (!(cond)) { test_failures++; \
    printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { long long va_ = (long long)(a), vb_ = (long long)(b); \
    if (va_ != vb_) { test_failures++; \
    printf("FAIL %s:%d: %s == %s (%lld vs %lld)\n", __FILE__, __LINE__, #a, #b, va_, vb_); } } while (0)

static inline long count_ink(void) {
    long n = 0;
    for (int y = 0; y < tc_height(); y++)
        for (int x = 0; x < tc_width(); x++) n += tc_pget(x, y);
    return n;
}

static inline int region_matches(int x, int y, int w, int h, const char *const *rows) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            if (tc_pget(x + i, y + j) != (rows[j][i] == '#')) return 0;
    return 1;
}

void test_font(void);
void dump_font(const char *path, int id);
void test_cjk(void);
void test_cjk_wrap(void);
void test_lang(void);
void test_gfx(void);
void test_present(void);
void test_present_border(void);
void test_sys(void);
void test_extreme(void);
void test_system(void);
void test_invert(void);
void test_chords(void);
void test_backlight(void);
void test_kbd(void);
void test_colors(void);
void test_settings(void);
void test_music(void);
void test_pcm(void);
void test_music_grid(void);
void test_music_inst(void);
void test_music_mod(void);
#endif
