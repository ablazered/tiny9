#include "boards.h"
#include <stdio.h>
#include "run_host.h"
#include "tc_state.h"
#include "board.h"

static int fb_px(int x, int y) { return (tc.fb[y * tc.stride + (x >> 3)] >> (7 - (x & 7))) & 1; }
static void select_board(int b) { CHECK_EQ(tb_select(b), 0); }

static void save_bin(const char *name) {
    char path[160];
    snprintf(path, sizeof path, "build/hints/%s-%dx%d.bin", name, tc_phys_w(), tc_phys_h());
    FILE *f = fopen(path, "wb");
    if (f) { fwrite(tc_screen(), 1, (size_t)tc_phys_bytes(), f); fclose(f); }
}

static void icons_sheet(void) {
    static const char *const one[] = { "\xe2\x92\xb6", "\xe2\x92\xb7", "\xe2\x93\x8d", "\xe2\x93\x8e", "\xe2\x86\x90", "\xe2\x86\x92", "\xe2\x86\x91", "\xe2\x86\x93" };
    static const int wide[] = { 4, 5, 6, 7, 0, 1, 2, 3, 10, 11, 12 };
    select_board(TB_LS027B7DH01);
    tc_set_screen(400, 240);
    tc_cls(0);
    for (int f = 0; f < 3; f++) {
        tc_font(f);
        int band = f * 80;
        tc_fillp(2);
        tc_color(1);
        tc_rectfill(200, band, 200, 80);
        tc_fillp(0);
        for (int half = 0; half < 2; half++) {
            int x0 = half * 200 + 6, y = band + 8;
            for (int i = 0; i < 8; i++) {
                tc_color(0); tc_rectfill(x0 + i * 2 * tc_font_w() - 1, y - 1, tc_font_w() + 2, tc_font_h() + 2);
                tc_color(1); tc_text(one[i], x0 + i * 2 * tc_font_w(), y);
            }
            y += tc_font_h() + 10;
            int x = x0;
            for (int i = 0; i < 11 && x < half * 200 + 190; i++) {
                int w = 2 * tc_font_w() - 1;
                tc_color(0); tc_rectfill(x - 1, y - 1, w + 2, tc_font_h() + 1);
                tc_color(1);
                x += tc_button_icon(wide[i], x, y) + 4;
            }
            y += tc_font_h() + 8;
            tc_color(0); tc_rectfill(x0 - 1, y - 1, 2 * tc_font_w() + 3 + 5 * tc_font_w(), tc_font_h() + 1);
            tc_color(1);
            int xs = tc_button_icon(4, x0, y);
            tc_text("Start", x0 + xs + 2, y);
        }
    }
    tc_font(0);
    tc_present((uint8_t *)tc_screen());
    save_bin("icons");
}

static void test_button_icon(void) {
    select_board(TB_LS027B7DH01);
    tc_set_screen(400, 240);
    tc_font(0);
    CHECK_EQ(tc_button_icon(4, 0, 0), 11);
    CHECK_EQ(tc_button_icon(12, 0, 0), 11);
    CHECK_EQ(tc_button_icon(8, 0, 0), 30);
    CHECK_EQ(tc_button_icon(13, 0, 0), 0);
    CHECK_EQ(tc_button_icon(-1, 0, 0), 0);
    tc_font(2);
    CHECK_EQ(tc_button_icon(5, 0, 0), 15);
    tc_font(0);
}

static void test_icons_centered(void) {
    select_board(TB_LS027B7DH01);
    tc_set_screen(400, 240);
    static const int b[] = { 4, 5, 6, 7, 0, 1, 2, 3, 10, 11, 12 };
    static const char *const name[] = { "A", "B", "X", "Y", "left", "right", "up", "down", "left/right", "up/down", "dpad" };
    static const uint8_t mirror_lr[] = { 1, 0, 1, 1, 0, 0, 1, 1, 1, 1, 1 }, mirror_ud[] = { 0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 1 };
    FILE *out = fopen("build/hints/icons-ascii.txt", "w");
    for (int f = 0; f < 3; f++) {
        tc_font(f);
        int w = 2 * tc_font_w() - 1, h = tc_font_h() - 1, x0 = 20, y0 = 20;
        for (int i = 0; i < 11; i++) {
            tc_cls(0);
            tc_color(1);
            tc_button_icon(b[i], x0, y0);
            int cut = b[i] != 12, ax = w, bx = -1, ay = h, by = -1, sym = 1;
            if (out) fprintf(out, "font %d, %s (%d x %d)\n", f, name[i], w, h);
            for (int y = 0; y < h; y++) {
                for (int x = 0; x < w; x++) {
                    int p = fb_px(x0 + x, y0 + y), corner = (x == 0 || x == w - 1) && (y == 0 || y == h - 1);
                    if (out) fputc(p ? '#' : '.', out);
                    if (mirror_lr[i] && p != fb_px(x0 + w - 1 - x, y0 + y)) sym = 0;
                    if (mirror_ud[i] && p != fb_px(x0 + x, y0 + h - 1 - y)) sym = 0;
                    if (corner || p != !cut) continue;
                    ax = x < ax ? x : ax; bx = x > bx ? x : bx; ay = y < ay ? y : ay; by = y > by ? y : by;
                }
                if (out) fputc('\n', out);
            }
            int dl = ax, dr = w - 1 - bx, dt = ay, db = h - 1 - by;
            if (out) fprintf(out, "margins left %d right %d top %d bottom %d%s\n\n", dl, dr, dt, db, sym ? "" : " NOT SYMMETRIC");
            if (bx < 0 || dl != dr || dt != db || !sym) printf("  icon %s font %d: margins left %d right %d top %d bottom %d, symmetric %d\n", name[i], f, dl, dr, dt, db, sym);
            CHECK(bx >= 0 && dl == dr && dt == db && sym);
        }
    }
    if (out) fclose(out);
    tc_font(0);
}

void test_icons(void) {
    test_icons_centered();
    test_button_icon();
    icons_sheet();
}
