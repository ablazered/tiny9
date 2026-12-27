#include <stdio.h>
#include <string.h>
#include "tc.h"
#include "tc_state.h"
#include "gray.h"
#include "pic.h"
#include "cols.h"

void tc_host_save_load(uint8_t *b, int n) { (void)b; (void)n; }
void tc_host_save_store(const uint8_t *b, int n) { (void)b; (void)n; }

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)
#define CHECK_EQ(a, b) do { const long a_ = (long)(a), b_ = (long)(b); if (a_ != b_) { printf("FAIL %s:%d: %s == %s (%ld vs %ld)\n", __FILE__, __LINE__, #a, #b, a_, b_); failures++; } } while (0)

enum { W = 400, H = 240 };
static uint32_t mem[W * H / 4], tmp[W * H / 4];
static uint8_t *const g = (uint8_t *)mem;
static void begin(int mode) { tc_gray_stop(); tc_set_screen(W, H); memset(mem, 0, sizeof mem); CHECK_EQ(tc_gray_begin(g, W, 0, 0, W, H, 1, mode, 20, 102), 0); }
static int at(int x, int y) { return g[y * W + x]; }
static int ink(int x, int y) { return tc_framebuffer()[y * tc_fb_stride() + x / 8] >> (7 - x % 8) & 1; }

static void test_draw(void) {
    begin(TC_PIC_BAYER);
    tc_color(1); tc.tone = 60; tc_rectfill(3, 5, 30, 4);
    CHECK_EQ(at(2, 5), 0); CHECK_EQ(at(3, 5), 60); CHECK_EQ(at(32, 8), 60); CHECK_EQ(at(33, 8), 0); CHECK_EQ(at(3, 9), 0);
    tc.mark = 128; tc_pset(10, 6, 1); tc.mark = 0;
    CHECK_EQ(at(10, 6), 128 | 60); CHECK_EQ(tc_pget(10, 6), 60);
    tc.tone = 100; tc_dither(8); tc_rectfill(10, 6, 1, 1); tc_dither(16);
    CHECK_EQ(at(10, 6), 128 | 80);
    tc_drawmode(TC_DRAW_XOR); tc_pset(4, 5, 1); tc_drawmode(TC_DRAW_INK); CHECK_EQ(at(4, 5), 67);
    tc.tone = 90; tc_clip(100, 100, 8, 8); tc_line(90, 104, 120, 104); tc_clip_reset();
    CHECK_EQ(at(99, 104), 0); CHECK_EQ(at(100, 104), 90); CHECK_EQ(at(107, 104), 90); CHECK_EQ(at(108, 104), 0);
    static const uint8_t bits[2] = {0xF0, 0x0F};
    const tc_sprite s = {.bits = bits, .mask = NULL, .w = 8, .h = 2};
    tc.tone = 127; tc_blit(&s, 201, 20, TC_OPAQUE); tc_blit(&s, W - 4, 30, 0); tc_blit(&s, -6, 40, 0);
    CHECK_EQ(at(201, 20), 127); CHECK_EQ(at(204, 20), 127); CHECK_EQ(at(205, 20), 0); CHECK_EQ(at(205, 21), 127); CHECK_EQ(at(208, 21), 127); CHECK_EQ(at(W - 1, 30), 127); CHECK_EQ(at(0, 41), 127); CHECK_EQ(at(2, 41), 0);
    tc_text("A", W - 3, 100);
    for (int y = 100; y < 112; y++) CHECK_EQ(at(0, y), 0);
}

static void test_dots(void) {
    for (int mode = 0; mode < TC_PIC_MODES; mode++) {
        int was = -1;
        for (int v = 0; v < 128; v++) {
            begin(mode); memset(mem, v, sizeof mem); tc_gray_show();
            int white = 0;
            for (int y = 8; y < 40; y++) for (int x = 8; x < 40; x++) white += !ink(x, y);
            if (v <= 20) CHECK_EQ(white, 0);
            if (v >= 102) CHECK_EQ(white, 1024);
            if (mode != TC_PIC_ATKINSON) CHECK(white >= was);
            was = white;
        }
    }
    CHECK(tc.gp == NULL && tc.w == W && tc.plain);
}

static void test_view(void) {
    tc_gray_stop(); tc_set_screen(W, H); tc_cls(1);
    memset(mem, 127, sizeof mem);
    CHECK_EQ(tc_gray_begin(g, 52, 16, 30, 50, 20, 2, TC_PIC_BAYER, 0, 127), -1);
    CHECK_EQ(tc_gray_begin(g, 50, 16, 30, 48, 20, 2, TC_PIC_BAYER, 0, 127), -1);
    CHECK_EQ(tc_gray_begin(g, 52, 16, 30, 48, 20, 2, TC_PIC_BAYER, 0, 127), 0);
    CHECK_EQ(tc.w, 48);
    tc.tone = 0; tc_rectfill(0, 0, 1, 1);
    tc_gray_show();
    CHECK_EQ(tc.w, W);
    CHECK_EQ(ink(16, 30), 1); CHECK_EQ(ink(17, 31), 1); CHECK_EQ(ink(18, 30), 0); CHECK_EQ(ink(111, 69), 0); CHECK_EQ(ink(112, 69), 1); CHECK_EQ(ink(15, 30), 1); CHECK_EQ(ink(50, 29), 1); CHECK_EQ(ink(50, 70), 1);
}

static void scene(int mode) {
    begin(mode);
    for (int i = 0; i < W * H; i++) g[i] = (uint8_t)((i * 37 ^ i / W * 11) & 127);
    for (int i = W * 120; i < W * H; i++) g[i] |= (i / 64 & 1) << 7;
    static uint8_t map[4096]; for (int i = 0; i < 4096; i++) map[i] = i * 7 >> 3 & 3;
    const float v[5] = {200, 230, 1.5f, 12.25f, 3};
    const int32_t lamp[8] = {100, 60, 90, 200, 300, 200, 60, 300};
    CHECK_EQ(tc_reflect(120, 0, map, v), 0);
    tc_light(100, lamp, 2);
    CHECK_EQ(tc_smear((uint8_t *)tmp, sizeof tmp, 200.5f, 100, 0.4f), 0);
}
static void test_cores(void) {
    static uint8_t one[W * H], bits[W / 8 * H];
    for (int mode = 0; mode < TC_PIC_MODES; mode++) {
        tc_par_set_max(1); scene(mode); memcpy(one, g, sizeof one); tc_gray_show(); memcpy(bits, tc_framebuffer(), sizeof bits);
        tc_par_set_max(TC_PAR_MAX); scene(mode); CHECK_EQ(tc_par_parts(), 2); CHECK_EQ(memcmp(one, g, sizeof one), 0); tc_gray_show(); CHECK_EQ(memcmp(bits, tc_framebuffer(), sizeof bits), 0);
    }
}
static void test_effects(void) {
    begin(TC_PIC_BAYER); memset(mem, 40, sizeof mem); g[100 * W + 100] |= 128;
    tc_glow(100, 100, 20, 10, 200); CHECK_EQ(at(100, 100), 128 | 127); CHECK_EQ(at(121, 100), 40); CHECK(at(110, 100) > 40 && at(110, 100) < 127);
    tc_glow(100, 100, 20, 10, -255); CHECK_EQ(at(100, 100), 128);
    memset(mem, 0, sizeof mem); g[99 * W + 50] = 100; g[102 * W + 50] = 128 | 10; g[102 * W + 51] = 10;
    const float v[5] = {0};
    CHECK_EQ(tc_reflect(100, 2, NULL, v), 0);
    CHECK_EQ(at(51, 102), 10); CHECK_EQ(at(50, 102) & 128, 128);
    const uintptr_t was = (uintptr_t)mem; tc_gray_moved(was, sizeof mem, tmp); CHECK(tc.gp == (uint8_t *)tmp);
    tc_gray_moved(was, sizeof mem, tmp); CHECK(tc.gp == (uint8_t *)tmp);
    tc_gray_stop();
    CHECK_EQ(tc_smear((uint8_t *)tmp, sizeof tmp, 0, 0, 0.5f), -1);
    tc_glow(5, 5, 3, 3, 9); tc_light(5, NULL, 0); tc_gray_show();
}

static void test_line_text(void) {
    unsigned rng = 7;
    tc_gray_stop(); tc_set_screen(W, H);
    for (int n = 0; n < 400; n++) {
        int v[4], bad = 0;
        for (int i = 0; i < 4; i++) { rng = rng * 1664525u + 1013904223u; v[i] = (int)(rng >> 8) % 60 + 10; if (v[i] < 0) v[i] = 20; }
        const int w = 2 + n % 11, cx = n % 5 == 0 ? 25 : 0;
        if (n % 7 == 0) v[2] = v[0];
        if (n % 9 == 0) v[3] = v[1];
        tc_cls(0); tc_color(1); if (cx) tc_clip(cx, 30, 20, 20); tc_line_wide(v[0], v[1], v[2], v[3], w); tc_clip_reset();
        const double lean = w & 1 ? 0 : 0.5, ax = v[0] - lean, ay = v[1] - lean, dx = v[2] - v[0], dy = v[3] - v[1], l2 = dx * dx + dy * dy, r = w * 0.5;
        for (int y = 0; y < 90; y++) for (int x = 0; x < 90; x++) {
            double t = l2 > 0 ? ((x - ax) * dx + (y - ay) * dy) / l2 : 0; t = t < 0 ? 0 : t > 1 ? 1 : t;
            const double ex = x - ax - t * dx, ey = y - ay - t * dy, d = ex * ex + ey * ey;
            if (cx && (x < 25 || x >= 45 || y < 30 || y >= 50)) { bad += ink(x, y); continue; }
            if (d < r * r - 0.02 && !ink(x, y)) bad++;
            if (d > r * r + 0.02 && ink(x, y)) bad++;
        }
        CHECK_EQ(bad, 0);
        if (bad) { printf("  %d,%d - %d,%d w %d\n", v[0], v[1], v[2], v[3], w); break; }
    }
    tc_cls(0); tc_line_wide(-2000000000, 5, 2000000000, 5, 3); CHECK_EQ(ink(0, 4), 1); CHECK_EQ(ink(W - 1, 6), 1); CHECK_EQ(ink(9, 7), 0);
    tc_cls(0); CHECK_EQ(tc_text_align("ab\nabcd", 100, 10, 2), 100);
    CHECK_EQ(tc_text_align("ab\nabcd", 100, 40, 1), 112); CHECK_EQ(tc_text_align("ab", 100, 70, 0), 112);
    for (int y = 0; y < 35; y++) for (int x = 100; x < 120; x++) CHECK_EQ(ink(x, y), 0);
    const char *const s = "\xe2\x92\xb6 go";
    CHECK_EQ(tc_text_width(s), 24); CHECK_EQ(tc_text_icons(1), 0); CHECK_EQ(tc_text_width(s), 30); CHECK_EQ(tc_text_icons(-1), 1);
    tc_cls(0); CHECK_EQ(tc_text(s, 10, 10), 30); CHECK_EQ(ink(12, 10), 1); CHECK_EQ(ink(20, 14), 1); CHECK_EQ(ink(21, 14), 0);
    tc_set_screen(W, H); CHECK_EQ(tc_text_icons(-1), 0);
}

int main(void) {
    test_line_text();
    test_draw(); test_dots(); test_view(); test_cores(); test_effects();
    printf(failures ? "test_gray: %d failed\n" : "test_gray: all passed\n", failures);
    return failures != 0;
}
