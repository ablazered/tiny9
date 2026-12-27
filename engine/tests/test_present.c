#include "phys.h"
#include "test.h"
#include "tc_state.h"

static uint8_t phys[T_PHYS_BYTES];

static int phys_bit(int x, int y) { return (phys[y * tc_phys_stride() + (x >> 3)] >> (7 - (x & 7))) & 1; }

static long phys_ink(void) {
    long n = 0;
    for (int y = 0; y < tc_phys_h(); y++)
        for (int x = 0; x < tc_phys_w(); x++) n += phys_bit(x, y);
    return n;
}

static long phys_ink_in(int x0, int y0, int x1, int y1) {
    long n = 0;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) n += phys_bit(x, y);
    return n;
}

void test_present(void) {
    struct { int s, w, h; } d[] = {{1, 400, 240}, {2, 200, 120}, {3, 133, 80}, {4, 100, 60}};
    for (int i = 0; i < 4; i++) {
        int s = d[i].s;
        CHECK_EQ(tc_set_scale(s), 0);
        CHECK_EQ(tc_scale(), s);
        CHECK_EQ(tc_width(), d[i].w);
        CHECK_EQ(tc_height(), d[i].h);
        int ox = (400 - d[i].w * s) / 2, oy = (240 - d[i].h * s) / 2;
        tc_color(1);
        tc_pset(0, 0, 1);
        tc_pset(d[i].w - 1, d[i].h - 1, 1);
        tc_pset(1, 2, 1);
        memset(phys, 0xAA, sizeof phys);
        tc_present(phys);
        CHECK_EQ(phys_ink(), 3L * s * s);
        CHECK_EQ(phys_ink_in(ox, oy, ox + s - 1, oy + s - 1), (long)s * s);
        CHECK_EQ(phys_ink_in(ox + d[i].w * s - s, oy + d[i].h * s - s,
                             ox + d[i].w * s - 1, oy + d[i].h * s - 1), (long)s * s);
        CHECK_EQ(phys_ink_in(ox + s, oy + 2 * s, ox + 2 * s - 1, oy + 3 * s - 1), (long)s * s);
        tc_cls(1);
        tc_present(phys);
        CHECK_EQ(phys_ink(), (long)d[i].w * s * d[i].h * s);
    }
    tc_set_scale(3);
    tc_cls(1); tc_present(phys);
    CHECK_EQ(phys_bit(398, 239), 1); CHECK_EQ(phys_bit(399, 0), 0);
    tc_set_scale(1);
    tc_pset(0, 0, 1); tc_pset(7, 0, 1); tc_pset(8, 0, 1); tc_pset(399, 239, 1);
    tc_present(phys);
    CHECK_EQ(phys[0], 0x81); CHECK_EQ(phys[1], 0x80);
    CHECK_EQ(phys[239 * 50 + 49], 0x01);
    CHECK(tc_set_scale(0) != 0);
    CHECK(tc_set_scale(5) != 0);
    CHECK_EQ(tc_scale(), 1);
}

/* 300x200 has x offset 50 and tests the bit loop. 304x200 has x offset 48 and tests copying whole bytes of a row. */
void test_present_border(void) {
    static const uint8_t solid[8] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    static const uint8_t rows[8] = {0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55};
    const int pw = tc_phys_w(), ph = tc_phys_h();
    for (int w = 300; w <= 304; w += 4) {
        const int ox = (pw - w) / 2, oy = (ph - 200) / 2;
        const long margin = (long)pw * ph - (long)w * 200;
        tc_set_screen(w, 200);
        CHECK_EQ(tc_scale(), 1);
        tc_cls(0);
        tc_set_border(solid);
        tc_present(phys);
        CHECK_EQ(phys_ink(), margin);
        CHECK_EQ(phys_ink_in(ox, oy, ox + w - 1, oy + 199), 0L);
        tc_cls(1);
        tc_present(phys);
        CHECK_EQ(phys_ink(), (long)pw * ph);
        tc_set_border(rows);
        tc_cls(0);
        tc_present(phys);
        CHECK_EQ(phys_ink(), margin / 2);
        CHECK_EQ(phys_bit(0, 0), 1); CHECK_EQ(phys_bit(1, 0), 0); CHECK_EQ(phys_bit(0, 1), 0); CHECK_EQ(phys_bit(1, 1), 1);
        CHECK_EQ(phys_ink_in(ox, oy, ox + w - 1, oy + 199), 0L);
        tc_present_flip(phys, 0xFF);
        CHECK_EQ(phys_ink_in(ox, oy, ox + w - 1, oy + 199), (long)w * 200);
        CHECK_EQ(phys_bit(0, 0), 0); CHECK_EQ(phys_bit(1, 0), 1);
        tc_set_screen(w, 200);
        tc_present(phys);
        CHECK_EQ(phys_ink(), 0L);
    }
    tc_set_screen(pw, ph);
}
