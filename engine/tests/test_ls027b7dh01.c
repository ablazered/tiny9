/* The LS027B7DH01 line format bytes follow the datasheet layout. */
#include "phys.h"
#include "boards.h"
#include <stdlib.h>
#include "run_host.h"
#include "panels.h"

enum { LINE = 1 + 50 + 1 };

static uint8_t panel[240][50];
static _Alignas(4) uint8_t phys[T_PHYS_BYTES];
static int vcom_seen;

static uint8_t rev8(unsigned b) { uint8_t r = 0; for (int i = 0; i < 8; i++) if (b & (1u << i)) r |= (uint8_t)(0x80 >> i); return r; }

/* Panel format: M0 (write), M1 (VCOM), rows of [address LSB first, 50 data bytes MSB first (pixel 0 first), dummy byte], then a dummy byte. */
static int apply(const uint8_t *t, size_t n, int *rows) {
    *rows = 0;
    if (n < 2 || !(rev8(t[0]) & 1)) return -1;
    vcom_seen = (rev8(t[0]) >> 1) & 1;
    size_t i = 1;
    while (i + LINE < n) {
        int line = rev8(t[i]);
        if (line < 1 || line > 240 || t[i + LINE - 1] != 0) return -2;
        for (int k = 0; k < 50; k++) panel[line - 1][k] = t[i + 1 + k];
        i += LINE; (*rows)++;
    }
    return i + 1 == n && t[i] == 0 ? 0 : -3;
}

static int panel_equals_frame(void) {
    const uint8_t *f = phys;
    for (int y = 0; y < 240; y++)
        for (int k = 0; k < 50; k++) if (panel[y][k] != (uint8_t)~f[y * tc_phys_stride() + k]) return 0;
    return 1;
}

static void draw_frame(int n) {
    tc_cls(0);
    tc_color(1);
    for (int i = 0; i < 6; i++) tc_rectfill((n * 37 + i * 61) % 380, (n * 23 + i * 41) % 220, 5 + (n + i) % 17, 3 + (n * i) % 11);
}

void test_ls027b7dh01(void) {
    static _Alignas(4) uint8_t buf[T9_LS027B7DH01_MAX(400, 240)], shown[T9_LS027B7DH01_SHOWN_BYTES(400, 240)];
    t9_ls027b7dh01 sh;
    int rows;
    CHECK_EQ(tb_select(0), 0);
    tc_set_screen(400, 240);
    memset(panel, 0x5A, sizeof panel);
    CHECK_EQ(t9_ls027b7dh01_init(&sh, shown, 400, 240), 0);
    draw_frame(0); tc_present(phys);
    size_t n = t9_ls027b7dh01_build(&sh, phys, buf, sizeof buf, 0);
    CHECK_EQ(n, 1 + 240 * LINE + 1);
    CHECK_EQ(t9_ls027b7dh01_rows(&sh), 240);
    CHECK_EQ(apply(buf, n, &rows), 0); CHECK_EQ(rows, 240); CHECK(panel_equals_frame());
    CHECK_EQ(buf[0], 0x80);
    CHECK_EQ(rev8(buf[1]), 1); CHECK_EQ(rev8(buf[1 + (240 - 1) * LINE]), 240);
    CHECK_EQ(t9_ls027b7dh01_build(&sh, phys, buf, sizeof buf, 0), 0);
    CHECK_EQ(t9_ls027b7dh01_rows(&sh), 0);
    for (int f = 1; f < 60; f++) {
        draw_frame(f);
        tc_present(phys);
        const uint8_t *s = phys;
        static uint8_t before[240][50];
        memcpy(before, panel, sizeof panel);
        int dirty = 0;
        for (int y = 0; y < 240; y++) {
            int d = 0;
            for (int k = 0; k < 50; k++) d |= panel[y][k] != (uint8_t)~s[y * tc_phys_stride() + k];
            dirty += d;
        }
        n = t9_ls027b7dh01_build(&sh, s, buf, sizeof buf, f & 1);
        CHECK_EQ(t9_ls027b7dh01_rows(&sh), dirty);
        CHECK_EQ(n, dirty ? 1 + (size_t)dirty * LINE + 1 : 0);
        if (n) { CHECK_EQ(apply(buf, n, &rows), 0); CHECK_EQ(rows, dirty); CHECK_EQ(vcom_seen, f & 1); }
        CHECK(panel_equals_frame());
    }
    tc_set_user_invert(1);
    tc_present(phys);
    n = t9_ls027b7dh01_build(&sh, phys, buf, sizeof buf, 0);
    CHECK_EQ(t9_ls027b7dh01_rows(&sh), 240);
    CHECK_EQ(apply(buf, n, &rows), 0); CHECK(panel_equals_frame());
    tc_set_user_invert(0);
    tc_set_screen(400, 240);
}
