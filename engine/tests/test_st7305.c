/* The model of the ST7305 controller applies every window the way the datasheet and the Waveshare example describe it. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "panels.h"

int test_failures;
#define CHECK(cond) do { if (!(cond)) { test_failures++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { long long va_ = (long long)(a), vb_ = (long long)(b); if (va_ != vb_) { test_failures++; printf("FAIL %s:%d: %s == %s (%lld vs %lld)\n", __FILE__, __LINE__, #a, #b, va_, vb_); } } while (0)

enum { MAXW = 400, MAXH = 300, STRIDE = MAXW / 8 };
static uint8_t ram[256][64][3];               /* [RASET row][CASET column][byte in the band] */
static uint8_t frame[MAXH * STRIDE], buf[T9_ST7305_BYTES(MAXW, MAXH)];
static uint32_t shown[T9_ST7305_BYTES(MAXW, MAXH) / 4];
static unsigned rng = 12345;
static unsigned rnd(void) { rng = rng * 1664525u + 1013904223u; return rng >> 8; }

static int ink(int x, int y) { return (frame[y * STRIDE + (x >> 3)] >> (7 - (x & 7))) & 1; }
static void set(int x, int y, int v) { uint8_t m = (uint8_t)(0x80 >> (x & 7)); if (v) frame[y * STRIDE + (x >> 3)] |= m; else frame[y * STRIDE + (x >> 3)] &= (uint8_t)~m; }

static void apply(const t9_st7305_window *w, const uint8_t *d) {
    for (int r = w->raset[0]; r <= w->raset[1]; r++)
        for (int c = w->caset[1]; c >= w->caset[0]; c--) for (int i = 0; i < 3; i++) ram[r][c][i] = *d++;
}
/* ink_set: a 1 bit is ink, and the pixel is read from RAM by the Waveshare formula. */
static int panel_ink(int pw, int ph, int col0, int row0, int ink_set, int x, int y) {
    const int inv = ph - 1 - y, block = inv >> 2, band = block / 3, last = ph / 12 - 1;
    const int bit = (ram[row0 + (x >> 1)][col0 + last - band][block % 3] >> (7 - (((inv & 3) << 1) | (x & 1)))) & 1;
    (void)pw;
    return ink_set ? bit : !bit;
}
static int shows_frame(int pw, int ph, int col0, int row0, int ink_set) {
    for (int y = 0; y < ph; y++) for (int x = 0; x < pw; x++) if (panel_ink(pw, ph, col0, row0, ink_set, x, y) != ink(x, y)) return 0;
    return 1;
}

static void run(int pw, int ph, int col0, int row0, int ink_set) {
    t9_st7305 s;
    t9_st7305_window win;
    const int bands = ph / 12;
    memset(ram, 0x5A, sizeof ram); memset(frame, 0, sizeof frame);
    CHECK_EQ(t9_st7305_init(&s, shown, pw, ph, col0, row0, ink_set), 0);
    for (int i = 0; i < 400; i++) set((int)(rnd() % (unsigned)pw), (int)(rnd() % (unsigned)ph), 1);
    long n = t9_st7305_build(&s, frame, STRIDE, buf, sizeof buf, &win);
    CHECK_EQ(n, (long)T9_ST7305_BYTES(pw, ph));
    CHECK_EQ(win.caset[0], col0); CHECK_EQ(win.caset[1], col0 + bands - 1);
    CHECK_EQ(win.raset[0], row0); CHECK_EQ(win.raset[1], row0 + pw / 2 - 1);
    apply(&win, buf); CHECK(shows_frame(pw, ph, col0, row0, ink_set));
    CHECK_EQ(t9_st7305_build(&s, frame, STRIDE, buf, sizeof buf, &win), 0);
    for (int f = 0; f < 80; f++) {
        int x0 = pw, x1 = -1, y0 = ph, y1 = -1;
        const int n_changes = f % 4 == 3 ? 0 : 1 + (int)(rnd() % 6);
        const int px = (int)(rnd() % (unsigned)pw), py = (int)(rnd() % (unsigned)ph);
        for (int i = 0; i < n_changes; i++) {
            const int x = f % 2 ? px + (int)(rnd() % 9) : (int)(rnd() % (unsigned)pw), y = f % 2 ? py + (int)(rnd() % 30) : (int)(rnd() % (unsigned)ph);
            if (x >= pw || y >= ph) continue;
            set(x, y, !ink(x, y));
            if (x < x0) x0 = x;
            if (x > x1) x1 = x;
            if (y < y0) y0 = y;
            if (y > y1) y1 = y;
        }
        n = t9_st7305_build(&s, frame, STRIDE, buf, sizeof buf, &win);
        if (x1 < 0) { CHECK_EQ(n, 0); continue; }
        const int r0 = x0 >> 1, r1 = x1 >> 1, b0 = ((ph - 1 - y1) >> 2) / 3, b1 = ((ph - 1 - y0) >> 2) / 3;
        CHECK_EQ(win.raset[0], row0 + r0); CHECK_EQ(win.raset[1], row0 + r1);
        CHECK_EQ(win.caset[0], col0 + bands - 1 - b1); CHECK_EQ(win.caset[1], col0 + bands - 1 - b0);
        CHECK_EQ(n, (long)(r1 - r0 + 1) * (b1 - b0 + 1) * 3);
        apply(&win, buf);
        CHECK(shows_frame(pw, ph, col0, row0, ink_set));
    }
    for (int i = 0; i < (int)sizeof frame; i++) frame[i] ^= 0xFF;
    n = t9_st7305_build(&s, frame, STRIDE, buf, sizeof buf, &win);
    CHECK_EQ(n, (long)T9_ST7305_BYTES(pw, ph));
    apply(&win, buf); CHECK(shows_frame(pw, ph, col0, row0, ink_set));
    t9_st7305_reset(&s);
    CHECK_EQ(t9_st7305_build(&s, frame, STRIDE, buf, sizeof buf, &win), (long)T9_ST7305_BYTES(pw, ph));
}

int main(void) {
    t9_st7305 s;
    CHECK_EQ(t9_st7305_init(&s, shown, 404, 300, 0x12, 0, 0), -1);
    CHECK_EQ(t9_st7305_init(&s, shown, 400, 301, 0x12, 0, 0), -1);
    CHECK_EQ(t9_st7305_init(&s, shown, 400, 300, 0x3F, 0, 0), -1);
    CHECK_EQ(t9_st7305_init(&s, shown, 400, 300, 0x12, 100, 0), -1);
    CHECK_EQ(T9_ST7305_BYTES(400, 300), 15000);
    CHECK_EQ(T9_ST7305_BYTES(384, 168), 8064);
    run(400, 300, 0x12, 0x00, 0);                                       /* The 4.2" window 0x12..0x2A x 0..0xC7 is the Waveshare window. */
    run(384, 168, 0x17, 0x00, 1);
    t9_st7305 e; uint32_t tiny[T9_ST7305_BYTES(400, 300) / 4]; uint8_t small[10];
    t9_st7305_window w;
    CHECK_EQ(t9_st7305_init(&e, tiny, 400, 300, 0x12, 0, 0), 0);
    CHECK_EQ(t9_st7305_build(&e, frame, STRIDE, small, sizeof small, &w), -1);
    CHECK_EQ(t9_st7305_build(&e, frame, 10, buf, sizeof buf, &w), -1);
    printf(test_failures ? "test_st7305: %d FAILED\n" : "test_st7305: all passed\n", test_failures);
    return test_failures != 0;
}
