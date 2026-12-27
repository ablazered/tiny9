#include "run_host.h"
#include "panels.h"

static uint32_t rs = 12345;
static uint32_t rnd(void) { rs = rs * 1664525u + 1013904223u; return rs >> 8; }
static uint32_t fnv_acc(uint32_t h, const uint8_t *p, size_t n) { while (n--) { h ^= *p++; h *= 16777619u; } return h; }
static int pix(const uint8_t *f, int stride, int x, int y) { return (f[y * stride + (x >> 3)] >> (7 - (x & 7))) & 1; }

static void golden_ls027b7dh01(void) {
    static _Alignas(4) uint8_t phys[50 * 240], out[T9_LS027B7DH01_MAX(400, 240)], shown[T9_LS027B7DH01_SHOWN_BYTES(400, 240)];
    static const size_t want_bytes[6] = { 12482, 366, 678, 12482, 1354, 1562 };
    static const int want_rows[6] = { 240, 7, 13, 240, 26, 30 };
    t9_ls027b7dh01 s;
    CHECK_EQ(t9_ls027b7dh01_init(&s, shown, 400, 240), 0);
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < sizeof phys; i++) phys[i] = (uint8_t)rnd();
    for (int f = 0; f < 6; f++) {
        if (f > 0) for (int k = 0; k < f * 7; k++) phys[rnd() % sizeof phys] = (uint8_t)rnd();
        long n = t9_ls027b7dh01_build(&s, phys, out, sizeof out, f & 1);
        CHECK_EQ(n, want_bytes[f]); CHECK_EQ(t9_ls027b7dh01_rows(&s), want_rows[f]);
        uint8_t le[4] = { (uint8_t)n, (uint8_t)((unsigned long)n >> 8), (uint8_t)((unsigned long)n >> 16), (uint8_t)((unsigned long)n >> 24) };
        h = fnv_acc(h, out, (size_t)n); h = fnv_acc(h, le, 4);
        if (f == 2) t9_ls027b7dh01_reset(&s);
    }
    CHECK_EQ(h, 0x2f01fd6fu);
}

static int apply(const uint8_t *t, size_t n, uint8_t *mem, int w, int h) {
    const int stride = (w + 7) / 8, line = stride + 2;
    size_t i = 1;
    if (n < 2 || t[0] != 0x80) return -1;
    while (i + (size_t)line < n) {
        unsigned a = 0;
        for (int b = 0; b < 8; b++) if (t[i] & (1u << b)) a |= 0x80u >> b;
        if (a < 1 || (int)a > h || t[i + (size_t)line - 1] != 0) return -2;
        for (int k = 0; k < stride; k++) mem[(a - 1) * (unsigned)stride + (unsigned)k] = t[i + 1 + (size_t)k];
        i += (size_t)line;
    }
    return i + 1 == n && t[i] == 0 ? 0 : -3;
}

static void odd_size_ls027b7dh01(void) {
    enum { W = 100, H = 41, STRIDE = 13 };
    static _Alignas(4) uint8_t phys[STRIDE * H], out[T9_LS027B7DH01_MAX(W, H)], shown[T9_LS027B7DH01_SHOWN_BYTES(W, H)], mem[STRIDE * H];
    t9_ls027b7dh01 s;
    CHECK_EQ(t9_ls027b7dh01_init(&s, shown, W, H), 0);
    for (size_t i = 0; i < sizeof phys; i++) phys[i] = (uint8_t)rnd();
    for (int f = 0; f < 40; f++) {
        int dirty = 0;
        if (f) for (int k = 0; k < 1 + f % 5; k++) phys[rnd() % sizeof phys] ^= (uint8_t)(1u << (rnd() % 8));
        if (f == 20) t9_ls027b7dh01_reset(&s);
        for (int y = 0; y < H; y++) { int d = 0; for (int k = 0; k < STRIDE; k++) d |= mem[y * STRIDE + k] != (uint8_t)~phys[y * STRIDE + k]; dirty += d; }
        long n = t9_ls027b7dh01_build(&s, phys, out, sizeof out, 0);
        CHECK_EQ(t9_ls027b7dh01_rows(&s), f == 20 ? H : dirty);
        if (n) CHECK_EQ(apply(out, (size_t)n, mem, W, H), 0); else CHECK_EQ(dirty, 0);
        for (int i = 0; i < STRIDE * H; i++) CHECK_EQ(mem[i], (uint8_t)~phys[i]);
    }
    static _Alignas(4) uint8_t shown2[T9_LS027B7DH01_SHOWN_BYTES(W, 256)];
    CHECK_EQ(t9_ls027b7dh01_init(&s, shown2, W, 256), -1);
    CHECK_EQ(t9_ls027b7dh01_init(&s, shown + 1, W, H), -1);
    CHECK_EQ(t9_ls027b7dh01_init(&s, shown, W, H), 0);
    CHECK_EQ(t9_ls027b7dh01_build(&s, phys, out, T9_LS027B7DH01_MAX(W, H) - 1, 0), -1);
    CHECK_EQ(t9_ls027b7dh01_build(&s, phys + 1, out, sizeof out, 0), -1);
    static _Alignas(4) uint8_t big[T9_LS027B7DH01_MAX(W, H) + 4];
    CHECK_EQ(t9_ls027b7dh01_build(&s, phys, big + 1, T9_LS027B7DH01_MAX(W, H) + 3, 0), -1);
}

static void ssd1306(void) {
    static uint8_t f[16 * 64], out[128 * 8];
    memset(f, 0, sizeof f);
    f[0] = 0x80;
    f[9 * 16 + 0] = 0x04;
    f[7 * 16 + 15] = 0x01;
    CHECK_EQ(t9_ssd1306_pages(f, 128, 64, 16, out, sizeof out), 128 * 8);
    CHECK_EQ(out[0], 0x01); CHECK_EQ(out[128 + 5], 0x02); CHECK_EQ(out[127], 0x80);
    for (int i = 1; i < 127; i++) CHECK_EQ(out[i], 0);
    for (size_t i = 0; i < sizeof f; i++) f[i] = (uint8_t)rnd();
    CHECK_EQ(t9_ssd1306_pages(f, 128, 64, 16, out, sizeof out), 128 * 8);
    for (int p = 0; p < 8; p++) for (int x = 0; x < 128; x++) {
        unsigned v = 0;
        for (int b = 0; b < 8; b++) v |= (unsigned)pix(f, 16, x, p * 8 + b) << b;
        CHECK_EQ(out[p * 128 + x], v);
    }
    CHECK_EQ(t9_ssd1306_pages(f, 100, 12, 13, out, sizeof out), 100 * 2);
    for (int x = 0; x < 100; x++) CHECK_EQ(out[100 + x] & 0xF0, 0);
    CHECK_EQ(t9_ssd1306_pages(f, 128, 64, 16, out, 128 * 8 - 1), 0);
    CHECK_EQ(t9_ssd1306_pages(f, 128, 64, 15, out, sizeof out), 0);
}

static void rgb565(void) {
    static uint16_t px[10 * 3];
    const uint8_t f[2 * 3] = { 0xA0, 0x40, 0xFF, 0x00, 0x80, 0x00 };
    const uint16_t I = 0x1111, P = 0x2222;
    CHECK_EQ(t9_rgb565(0xFF0000), 0xF800); CHECK_EQ(t9_rgb565(0x00FF00), 0x07E0); CHECK_EQ(t9_rgb565(0x0000FF), 0x001F); CHECK_EQ(t9_rgb565(0xFFFFFF), 0xFFFF);
    CHECK_EQ(t9_rgb565_strip(f, 10, 3, 2, 0, 3, I, P, px, 30), 30);
    const uint16_t r0[10] = { I, P, I, P, P, P, P, P, P, I };
    for (int x = 0; x < 10; x++) { CHECK_EQ(px[x], r0[x]); CHECK_EQ(px[10 + x], x < 8 ? I : P); CHECK_EQ(px[20 + x], x == 0 ? I : P); }
    CHECK_EQ(t9_rgb565_strip(f, 10, 3, 2, 1, 2, I, P, px, 30), 20);
    CHECK_EQ(px[0], I); CHECK_EQ(px[7], I); CHECK_EQ(px[8], P); CHECK_EQ(px[10], I); CHECK_EQ(px[11], P);
    CHECK_EQ(t9_rgb565_strip(f, 10, 3, 2, 0, 3, I, P, px, 29), 0);
    CHECK_EQ(t9_rgb565_strip(f, 10, 3, 2, 1, 3, I, P, px, 30), 0);
}


/* The native AXS15231B image is 320x480 portrait for a 480x320 picture. rot 1 is a clockwise quarter turn and rot 3 is counterclockwise. */
static int axs_ref(const uint8_t *f, int stride, int w, int h, int rot, int x, int y) {
    return rot == 1 ? pix(f, stride, y, h - 1 - x) : pix(f, stride, w - 1 - y, x);
}

static void axs15231b(void) {
    enum { W = 480, H = 320, STRIDE = 60, INK = 0xF800, PAPER = 0x07E0, BAND = T9_AXS15231B_BAND_ROWS };
    static uint8_t f[STRIDE * H], out[(size_t)BAND * H * 2], full[(size_t)W * H * 2];
    const uint32_t saved = rs;
    rs = 12345;
    for (size_t i = 0; i < sizeof f; i++) f[i] = (uint8_t)rnd();
    rs = saved;
    uint32_t h = 2166136261u;
    for (int rot = 1; rot <= 3; rot += 2) {
        size_t got = 0;
        for (int y0 = 0; y0 < W; y0 += BAND) {
            const int rows = W - y0 < BAND ? W - y0 : BAND;
            CHECK_EQ(t9_axs15231b_band(f, W, H, STRIDE, rot, y0, rows, INK, PAPER, out, sizeof out), (size_t)rows * H * 2);
            for (int r = 0; r < rows; r++)
                for (int x = 0; x < H; x++) {
                    const uint16_t want = axs_ref(f, STRIDE, W, H, rot, x, y0 + r) ? INK : PAPER;
                    const uint8_t *p = out + ((size_t)r * H + (size_t)x) * 2;
                    if (p[0] != (uint8_t)(want >> 8) || p[1] != (uint8_t)want) { CHECK(0); r = rows; break; }
                }
            h = fnv_acc(h, out, (size_t)rows * H * 2);
            memcpy(full + got, out, (size_t)rows * H * 2);
            got += (size_t)rows * H * 2;
        }
        CHECK_EQ(got, sizeof full);
        CHECK_EQ(t9_axs15231b_band(f, W, H, STRIDE, rot, 0, W, INK, PAPER, NULL, 0), 0);
    }
    CHECK_EQ(h, 0x66fc2a05u);
    static uint8_t one[STRIDE * H], o2[H * 2];
    one[0] = 0x80;
    CHECK_EQ(t9_axs15231b_band(one, W, H, STRIDE, 1, 0, 1, INK, PAPER, o2, sizeof o2), (size_t)H * 2);
    CHECK_EQ(o2[(H - 1) * 2], 0xF8); CHECK_EQ(o2[(H - 2) * 2], 0x07);
    CHECK_EQ(t9_axs15231b_band(one, W, H, STRIDE, 3, W - 1, 1, INK, PAPER, o2, sizeof o2), (size_t)H * 2);
    CHECK_EQ(o2[0], 0xF8); CHECK_EQ(o2[2], 0x07);
    CHECK_EQ(t9_axs15231b_band(f, W, H, STRIDE, 2, 0, 1, INK, PAPER, o2, sizeof o2), 0);
    CHECK_EQ(t9_axs15231b_band(f, W, H, STRIDE, 1, W - 1, 2, INK, PAPER, o2, sizeof o2), 0);
    CHECK_EQ(t9_axs15231b_band(f, W, H, STRIDE - 1, 1, 0, 1, INK, PAPER, o2, sizeof o2), 0);
}

void test_panels(void) {  golden_ls027b7dh01(); odd_size_ls027b7dh01(); ssd1306(); rgb565(); axs15231b(); }
