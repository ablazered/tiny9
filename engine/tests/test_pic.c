#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "blit.h"
#include "tc.h"
#include "tc_state.h"
#include "gfx_cost.h"
#include "cols.h"
#include "pic.h"
#include "stack_mark.h"

static int failures;
#define CHECK(cond) do { if (!(cond)) { failures++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { long long va_ = (long long)(a), vb_ = (long long)(b); if (va_ != vb_) { failures++; printf("FAIL %s:%d: %s == %s (%lld vs %lld)\n", __FILE__, __LINE__, #a, #b, va_, vb_); } } while (0)

enum { KEYS = 64 };
static struct { char key[48]; int v; } store[KEYS];
static const char *prog_id = "";
static int stores;
const char *tc_program_id(void) { return prog_id; }
int tc_host_setting_load(const char *key, int max) {
    for (int i = 0; i < KEYS; i++) if (!strcmp(store[i].key, key) && store[i].v <= max) return store[i].v;
    return -1;
}
void tc_host_setting_store(const char *key, int v) {
    stores++;
    for (int i = 0; i < KEYS; i++) if (!strcmp(store[i].key, key) || !store[i].key[0]) { snprintf(store[i].key, sizeof store[i].key, "%s", key); store[i].v = v; return; }
}
void tc_host_save_load(uint8_t *buf, int len) { memset(buf, 0, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { (void)buf; (void)len; }

static uint32_t now;
static void p_draw(void) { tc_cls(0); }
static const tc_program prog = { NULL, NULL, p_draw };
static void start(const char *id) {
    prog_id = id;
    tc_set_buttons(0);
    tc_input_latch();
    tc_run(&prog);
    tc_set_screen(400, 240);
    tc_color(7);
    now = 1000;
    tc_advance(now);
}
static uint32_t tap(uint32_t m) { tc_set_buttons(m); now += 17; tc_advance(now); tc_set_buttons(0); now += 17; return tc_advance(now); }

enum { W = 37, H = 29, PW = 70, PH = 50 };
static int luma(const uint8_t *p) { return (54 * p[2] + 183 * p[1] + 19 * p[0]) >> 8; }
static int tone_white(int lum, int x, int y) {
    switch (lum * 5 >> 8) {
    case 0: return 0;
    case 1: return !((x | y) & 1);
    case 2: return (x + y) & 1;
    case 3: return !((x & y) & 1);
    default: return 1;
    }
}
static const int BAY[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };

static int ref_ink(int mode, int lum, int sx, int sy) {
    switch (mode) {
    case TC_PIC_THRESHOLD: return lum < 96;
    case TC_PIC_CONTRAST: lum = lum <= 32 ? 0 : lum >= 208 ? 255 : (lum - 32) * 255 / 176; return !(lum > BAY[sy & 3][sx & 3] * 16 + 8);
    case TC_PIC_BAYER: return !(lum > BAY[sy & 3][sx & 3] * 16 + 8);
    default: return !tone_white(lum, sx, sy);
    }
}

static void ref_picture(int mode, const uint8_t *idx, int w, int h, const uint8_t *pal, int backdrop, int ox, int oy, int cx0, int cy0, int cx1, int cy1, int *ink ) {
    const int bdw = luma(pal) >= 64;
    for (int r = 0; r < h; r++) for (int c = 0; c < w; c++) ink[r * w + c] = -1;
    if (mode == TC_PIC_ATKINSON) {
        static int e[PH + 3][PW + 4];
        memset(e, 0, sizeof e);
        for (int y = cy0; y < cy1; y++) for (int x = cx0; x < cx1; x++) {
            const int c = x - ox, r = y - oy, i = idx[r * w + c], yy = y - cy0, xx = x - cx0;
            if (backdrop && i == 0) { ink[r * w + c] = !bdw; continue; }
            const int v = luma(pal + 4 * i) + e[yy][xx + 2], white = v >= 128, q = (v - (white ? 255 : 0)) / 8;
            ink[r * w + c] = !white;
            e[yy][xx + 3] += q; e[yy][xx + 4] += q; e[yy + 1][xx + 1] += q; e[yy + 1][xx + 2] += q; e[yy + 1][xx + 3] += q; e[yy + 2][xx + 2] += q;
        }
        return;
    }
    for (int y = cy0; y < cy1; y++) for (int x = cx0; x < cx1; x++) {
        const int c = x - ox, r = y - oy, i = idx[r * w + c];
        ink[r * w + c] = backdrop && i == 0 ? !bdw : ref_ink(mode, luma(pal + 4 * i), x, y);
    }
}

static uint32_t rng = 12345;
static unsigned rnd(void) { rng = rng * 1664525u + 1013904223u; return rng >> 8; }
static void make_palette(uint8_t *pal, int n) {
    for (int i = 0; i < n; i++) {
        const int g = n == 1 ? 0 : i * 255 / (n - 1);
        const int r = (g * 3 + (int)(rnd() & 63)) % 256, b = (g + (int)(rnd() & 31)) % 256;
        pal[4 * i] = (uint8_t)b; pal[4 * i + 1] = (uint8_t)g; pal[4 * i + 2] = (uint8_t)r; pal[4 * i + 3] = 0;
    }
}
static int stride_of(int w, int bpp) { return (w * bpp + 7) / 8; }
static void pack(const uint8_t *idx, int w, int h, int bpp, int stride, uint8_t *out) {
    memset(out, 0, (size_t)stride * (size_t)h);
    for (int r = 0; r < h; r++) for (int c = 0; c < w; c++) out[r * stride + c * bpp / 8] |= (uint8_t)(idx[r * w + c] << (8 - bpp - (c * bpp) % 8));
}
static int flags_for(int bpp) { return bpp == 8 ? TC_PAL_BPP8 : bpp == 4 ? TC_PAL_BPP4 : TC_PAL_BPP2; }

static void set_mode(int m) { while (tc_pic_mode() != m) tc_pic_mode_step(1); }

static void test_modes(void) {
    static uint8_t idx[H * W], pal[1024], pix[H * 80], ref_pal[1024];
    static int ink[H * W];
    for (int bpp = 2; bpp <= 8; bpp += bpp == 2 ? 2 : 4) {
        const int n = 1 << bpp, stride = stride_of(W, bpp);
        make_palette(pal, n);
        memcpy(ref_pal, pal, sizeof pal);
        for (int i = 0; i < W * H; i++) idx[i] = (uint8_t)(rnd() % (unsigned)n);
        pack(idx, W, H, bpp, stride, pix);
        for (int backdrop = 0; backdrop < 2; backdrop++) {
            for (int mode = 0; mode < TC_PIC_MODES; mode++) {
                start("modes");
                set_mode(mode);
                const int ox = 13, oy = 5;
                CHECK_EQ(tc_blit_pal(pix, H * stride, W, H, stride, ox, oy, pal, n * 4, flags_for(bpp) | TC_OPAQUE | (backdrop ? TC_PAL_BACKDROP : 0)), 0);
                ref_picture(mode, idx, W, H, ref_pal, backdrop, ox, oy, ox, oy, ox + W, oy + H, ink);
                int bad = 0;
                for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) bad += tc_pget(ox + x, oy + y) != ink[y * W + x];
                CHECK_EQ(bad, 0);
                if (bad) printf("  depth %d, backdrop %d, mode %d: %d pixels differ\n", bpp, backdrop, mode, bad);
                CHECK_EQ(tc_pget(ox - 1, oy), 0);
                CHECK_EQ(tc_pget(ox + W, oy + H - 1), 0);
            }
        }
    }
}

static void test_depths_agree(void) {
    static uint8_t idx[H * W], pix2[H * 10], pix4[H * 20], pix8[H * W], pal2[16], pal8[1024];
    make_palette(pal8, 256);
    for (int i = 0; i < 4; i++) memcpy(pal2 + 4 * i, pal8 + 4 * (i * 17), 4);
    for (int i = 0; i < W * H; i++) idx[i] = (uint8_t)(rnd() & 3);
    uint8_t full[1024];
    for (int i = 0; i < 256; i++) memcpy(full + 4 * i, pal2 + 4 * (i & 3), 4);
    pack(idx, W, H, 8, W, pix8); pack(idx, W, H, 4, stride_of(W, 4), pix4); pack(idx, W, H, 2, stride_of(W, 2), pix2);
    static uint8_t shot[3][H * W];
    for (int d = 0; d < 3; d++) {
        start("depths");
        set_mode(TC_PIC_BAYER);
        if (d == 0) tc_blit_pal(pix8, H * W, W, H, W, 0, 0, full, 1024, TC_PAL_BPP8 | TC_OPAQUE);
        if (d == 1) { uint8_t p4[64]; for (int i = 0; i < 16; i++) memcpy(p4 + 4 * i, pal2 + 4 * (i & 3), 4); tc_blit_pal(pix4, H * stride_of(W, 4), W, H, stride_of(W, 4), 0, 0, p4, 64, TC_PAL_BPP4 | TC_OPAQUE); }
        if (d == 2) tc_blit_pal(pix2, H * stride_of(W, 2), W, H, stride_of(W, 2), 0, 0, pal2, 16, TC_PAL_BPP2 | TC_OPAQUE);
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) shot[d][y * W + x] = (uint8_t)tc_pget(x, y);
    }
    CHECK(!memcmp(shot[0], shot[1], sizeof shot[0]) && !memcmp(shot[0], shot[2], sizeof shot[0]));
}

static void test_placement(void) {
    static uint8_t idx[PH * PW], pix[PH * PW], pal[16], a[PH * PW], b[PH * PW];
    make_palette(pal, 4);
    for (int i = 0; i < PW * PH; i++) idx[i] = (uint8_t)(rnd() & 3);
    pack(idx, PW, PH, 8, PW, pix);
    uint8_t pal8[1024];
    for (int i = 0; i < 256; i++) memcpy(pal8 + 4 * i, pal + 4 * (i & 3), 4);
    for (int mode = 0; mode < TC_PIC_ATKINSON; mode++) {
        start("place");
        set_mode(mode);
        tc_blit_pal(pix, PW * PH, PW, PH, PW, 20, 30, pal8, 1024, TC_PAL_BPP8 | TC_OPAQUE);
        for (int y = 0; y < PH; y++) for (int x = 0; x < PW; x++) a[y * PW + x] = (uint8_t)tc_pget(20 + x, 30 + y);
        start("place");
        set_mode(mode);
        tc_camera(7, 3);
        tc_blit_pal(pix, PW * PH, PW, PH, PW, 27, 33, pal8, 1024, TC_PAL_BPP8 | TC_OPAQUE);
        tc_camera(0, 0);
        for (int y = 0; y < PH; y++) for (int x = 0; x < PW; x++) b[y * PW + x] = (uint8_t)tc_pget(20 + x, 30 + y);
        CHECK(!memcmp(a, b, sizeof a));
        start("place");
        set_mode(mode);
        tc_clip(30, 40, 25, 17);
        tc_blit_pal(pix, PW * PH, PW, PH, PW, 20, 30, pal8, 1024, TC_PAL_BPP8 | TC_OPAQUE);
        tc_clip(0, 0, 400, 240);
        int bad = 0;
        for (int y = 30; y < 30 + PH; y++) for (int x = 20; x < 20 + PW; x++) {
            const int in = x >= 30 && x < 55 && y >= 40 && y < 57;
            bad += tc_pget(x, y) != (in ? a[(y - 30) * PW + (x - 20)] : 0);
        }
        CHECK_EQ(bad, 0);
    }
    {
        static int ink[PH * PW];
        start("place");
        set_mode(TC_PIC_ATKINSON);
        tc_clip(30, 40, 25, 17);
        tc_blit_pal(pix, PW * PH, PW, PH, PW, 20, 30, pal8, 1024, TC_PAL_BPP8 | TC_OPAQUE);
        tc_clip(0, 0, 400, 240);
        ref_picture(TC_PIC_ATKINSON, idx, PW, PH, pal8, 0, 20, 30, 30, 40, 55, 57, ink);
        int bad = 0;
        for (int y = 40; y < 57; y++) for (int x = 30; x < 55; x++) bad += tc_pget(x, y) != ink[(y - 30) * PW + (x - 20)];
        CHECK_EQ(bad, 0);
        CHECK_EQ(tc_pget(29, 45), 0);
        CHECK_EQ(tc_pget(30, 57), 0);
    }
    start("opaque");
    set_mode(TC_PIC_THRESHOLD);
    uint8_t white[1024], black[1024];
    for (int i = 0; i < 256; i++) { memset(white + 4 * i, 255, 3); white[4 * i + 3] = 0; memset(black + 4 * i, 0, 4); }
    static uint8_t one[8 * 8];
    tc_rectfill(0, 0, 8, 8);
    tc_blit_pal(one, 64, 8, 8, 8, 0, 0, white, 1024, TC_PAL_BPP8);
    CHECK_EQ(tc_pget(3, 3), 1);
    tc_blit_pal(one, 64, 8, 8, 8, 0, 0, white, 1024, TC_PAL_BPP8 | TC_OPAQUE);
    CHECK_EQ(tc_pget(3, 3), 0);
    tc_blit_pal(one, 64, 8, 8, 8, 0, 0, black, 1024, TC_PAL_BPP8);
    CHECK_EQ(tc_pget(3, 3), 1);
    tc_color(0);
    tc_blit_pal(one, 64, 8, 8, 8, 0, 0, black, 1024, TC_PAL_BPP8);
    CHECK_EQ(tc_pget(3, 3), 0);
    tc_color(7);
}

static void test_off_screen(void) {
    static uint8_t idx[PH * PW], pix[PH * PW], pal[1024];
    make_palette(pal, 256);
    for (int i = 0; i < PW * PH; i++) idx[i] = (uint8_t)rnd();
    pack(idx, PW, PH, 8, PW, pix);
    start("off");
    set_mode(TC_PIC_TONES);
    tc_blit_pal(pix, PW * PH, PW, PH, PW, -12, -9, pal, 1024, TC_PAL_BPP8 | TC_OPAQUE);
    tc_blit_pal(pix, PW * PH, PW, PH, PW, 380, 230, pal, 1024, TC_PAL_BPP8 | TC_OPAQUE);
    CHECK_EQ(tc_pget(5, 5), !tone_white(luma(pal + 4 * idx[(5 + 9) * PW + (5 + 12)]), 5, 5));
    CHECK_EQ(tc_pget(399, 239), !tone_white(luma(pal + 4 * idx[9 * PW + 19]), 399, 239));
    CHECK_EQ(tc_pget(399, 229), 0);
    CHECK_EQ(tc_pget(379, 239), 0);
    tc_blit_pal(pix, PW * PH, PW, PH, PW, 1 << 30, -(1 << 30), pal, 1024, TC_PAL_BPP8 | TC_OPAQUE);
    tc_blit_pal(pix, PW * PH, PW, PH, PW, -(1 << 30), 1 << 30, pal, 1024, TC_PAL_BPP8 | TC_OPAQUE);
}

static void test_palette_cache(void) {
    static uint8_t pix[64], pal[1024];
    make_palette(pal, 256);
    start("cache");
    CHECK_EQ(tc_pic_palette_builds(), 0);
    tc_blit_pal(pix, 64, 8, 8, 8, 0, 0, pal, 1024, TC_PAL_BPP8 | TC_OPAQUE);
    tc_blit_pal(pix, 64, 8, 8, 8, 20, 0, pal, 1024, TC_PAL_BPP8 | TC_OPAQUE);
    tc_blit_pal(pix, 64, 8, 8, 8, 0, 20, pal, 1024, TC_PAL_BPP8);
    CHECK_EQ(tc_pic_palette_builds(), 1);
    pal[7] ^= 0x10;
    tc_blit_pal(pix, 64, 8, 8, 8, 0, 0, pal, 1024, TC_PAL_BPP8);
    CHECK_EQ(tc_pic_palette_builds(), 2);
    tc_blit_pal(pix, 64, 8, 8, 8, 0, 0, pal, 1024, TC_PAL_BPP8);
    CHECK_EQ(tc_pic_palette_builds(), 2);
    tc_blit_pal(pix, 16, 8, 8, 2, 0, 0, pal, 16, TC_PAL_BPP2);
    CHECK_EQ(tc_pic_palette_builds(), 3);
    start("cache");
    CHECK_EQ(tc_pic_palette_builds(), 0);
}

static void test_refusals(void) {
    static uint8_t pix[4096], pal[1024];
    start("refuse");
    CHECK_EQ(tc_pic_used(), 0);
    CHECK_EQ(tc_blit_pal(pix, 4096, 8, 8, 8, 0, 0, pal, 1024, 3), -1);
    CHECK_EQ(tc_blit_pal(pix, 4096, 0, 8, 8, 0, 0, pal, 1024, TC_PAL_BPP8), -1);
    CHECK_EQ(tc_blit_pal(pix, 4096, 8, -1, 8, 0, 0, pal, 1024, TC_PAL_BPP8), -1);
    CHECK_EQ(tc_blit_pal(pix, 4096, 65536, 1, 65536, 0, 0, pal, 1024, TC_PAL_BPP8), -1);
    CHECK_EQ(tc_blit_pal(pix, 4096, 8, 8, 7, 0, 0, pal, 1024, TC_PAL_BPP8), -1);
    CHECK_EQ(tc_blit_pal(pix, 63, 8, 8, 8, 0, 0, pal, 1024, TC_PAL_BPP8), -1);
    CHECK_EQ(tc_blit_pal(pix, 64, 8, 8, 8, 0, 0, pal, 1023, TC_PAL_BPP8), -1);
    CHECK_EQ(tc_blit_pal(pix, 8, 4, 4, 2, 0, 0, pal, 63, TC_PAL_BPP4), -1);
    CHECK_EQ(tc_blit_pal(pix, 8, 16, 2, 4, 0, 0, pal, 16, TC_PAL_BPP2), 0);
    CHECK_EQ(tc_blit_pal(pix, 7, 16, 2, 4, 0, 0, pal, 16, TC_PAL_BPP2), -1);
    CHECK_EQ(tc_blit_pal(pix, 9, 16, 2, 5, 0, 0, pal, 16, TC_PAL_BPP2), 0);
    CHECK_EQ(tc_blit_pal(pix, 8, 16, 2, 5, 0, 0, pal, 16, TC_PAL_BPP2), -1);
    CHECK_EQ(tc_blit_pal(pix, 8, 16, 2, 4, 0, 0, pal, 16, TC_PAL_BPP2 | 0x7000), 0);
    start("refuse");
    CHECK_EQ(tc_blit_pal(pix, 4096, 8, 8, 8, 0, 0, pal, 1024, 3), -1);
    CHECK_EQ(tc_pic_used(), 0);
    tc_blit_pal(pix, 4096, 8, 8, 8, 1000, 1000, pal, 1024, TC_PAL_BPP8);
    CHECK_EQ(tc_pic_used(), 1);
}

static void test_mode_choice(void) {
    static uint8_t pix[64], pal[1024];
    start("choice-a");
    CHECK_EQ(tc_pic_mode(), TC_PIC_TONES);
    tc_blit_pal(pix, 64, 8, 8, 8, 0, 0, pal, 1024, TC_PAL_BPP8 | TC_PAL_PREFER(TC_PIC_BAYER));
    CHECK_EQ(tc_pic_mode(), TC_PIC_BAYER);
    tc_blit_pal(pix, 64, 8, 8, 8, 0, 0, pal, 1024, TC_PAL_BPP8 | TC_PAL_PREFER(TC_PIC_MODES));
    CHECK_EQ(tc_pic_mode(), TC_PIC_TONES);
    tc_blit_pal(pix, 64, 8, 8, 8, 0, 0, pal, 1024, TC_PAL_BPP8 | TC_PAL_PREFER(TC_PIC_TONES));
    stores = 0;
    tc_pic_mode_step(1);
    CHECK_EQ(tc_pic_mode(), TC_PIC_BAYER);
    CHECK_EQ(stores, 1);
    CHECK_EQ(tc_host_setting_load("pic:choice-a", 9), TC_PIC_BAYER);
    tc_blit_pal(pix, 64, 8, 8, 8, 0, 0, pal, 1024, TC_PAL_BPP8 | TC_PAL_PREFER(TC_PIC_ATKINSON));
    CHECK_EQ(tc_pic_mode(), TC_PIC_BAYER);
    tc_pic_mode_step(-1); tc_pic_mode_step(-1); tc_pic_mode_step(-1);
    CHECK_EQ(tc_pic_mode(), TC_PIC_ATKINSON);
    tc_pic_mode_step(1);
    CHECK_EQ(tc_pic_mode(), TC_PIC_THRESHOLD);
    tc_pic_mode_step(0);
    CHECK_EQ(tc_pic_mode(), TC_PIC_THRESHOLD);
    tc_pic_mode_step(1);
    start("choice-b");
    CHECK_EQ(tc_pic_mode(), TC_PIC_TONES);
    tc_pic_mode_step(-1);
    CHECK_EQ(tc_host_setting_load("pic:choice-b", 9), TC_PIC_THRESHOLD);
    start("choice-a");
    CHECK_EQ(tc_pic_mode(), TC_PIC_TONES);
    tc_blit_pal(pix, 64, 8, 8, 8, 0, 0, pal, 1024, TC_PAL_BPP8 | TC_PAL_PREFER(TC_PIC_BAYER));
    CHECK_EQ(tc_pic_mode(), TC_PIC_TONES);
    stores = 0;
    start("");
    tc_pic_mode_step(1);
    CHECK_EQ(tc_pic_mode(), TC_PIC_BAYER);
    CHECK_EQ(stores, 0);
    tc_host_setting_store("pic:future", 9);
    start("future");
    CHECK_EQ(tc_pic_mode(), TC_PIC_TONES);
    tc_blit_pal(pix, 64, 8, 8, 8, 0, 0, pal, 1024, TC_PAL_BPP8 | TC_PAL_PREFER(TC_PIC_BAYER));
    CHECK_EQ(tc_pic_mode(), TC_PIC_BAYER);
}

static void test_names(void) {
    start("names");
    const char *seen[TC_PIC_MODES];
    for (int m = 0; m < TC_PIC_MODES; m++) {
        seen[m] = tc_pic_mode_name(m, 1);
        CHECK(seen[m][0] != 0);
        for (int k = 0; k < m; k++) CHECK(strcmp(seen[m], seen[k]) != 0);
    }
    CHECK_EQ(strcmp(tc_pic_mode_name(TC_PIC_TONES, 1), "Tones"), 0);
    CHECK_EQ((int)strlen(tc_pic_mode_name(TC_PIC_MODES, 1)), 0);
    CHECK_EQ((int)strlen(tc_pic_mode_name(-1, 1)), 0);
    tc_set_lang(TC_LANG_RU);
    CHECK(strcmp(tc_pic_mode_name(TC_PIC_TONES, 1), "Tones") != 0);
    tc_set_lang(TC_LANG_EN);
}

static void used_draw(void) {
    static const uint8_t pix[64] = { 0 };
    static uint8_t pal[1024];
    tc_cls(0);
    tc_blit_pal(pix, 64, 8, 8, 8, 0, 0, pal, 1024, TC_PAL_BPP8);
}
static const tc_program used_prog = { NULL, NULL, used_draw };
static void open_settings(void) { tc_host_menu_request(); tap(0); for (int i = 0; i < 3; i++) tap(TC_BTN_DOWN); tap(TC_BTN_A); }
static void test_menu_row(void) {
    prog_id = "menu-a";
    tc_set_buttons(0); tc_input_latch(); tc_run(&used_prog); now = 1000; tc_advance(now); tap(0);
    CHECK_EQ(tc_pic_used(), 1);
    open_settings();
    for (int i = 0; i < 4; i++) tap(TC_BTN_DOWN);
    CHECK_EQ(tc_pic_mode(), TC_PIC_TONES);
    tap(TC_BTN_RIGHT);
    CHECK_EQ(tc_pic_mode(), TC_PIC_BAYER);
    CHECK_EQ(tc_host_setting_load("pic:menu-a", 9), TC_PIC_BAYER);
    tap(TC_BTN_A);
    CHECK_EQ(tc_pic_mode(), TC_PIC_CONTRAST);
    for (int i = 0; i < 4; i++) tap(TC_BTN_LEFT);
    CHECK_EQ(tc_pic_mode(), TC_PIC_ATKINSON);
    tap(TC_BTN_DOWN);
    int lang = tc_lang();
    tap(TC_BTN_RIGHT);
    CHECK(tc_lang() != lang);
    CHECK_EQ(tc_pic_mode(), TC_PIC_ATKINSON);
    tc_set_lang(TC_LANG_EN);
    start("menu-b");
    CHECK_EQ(tc_pic_used(), 0);
    open_settings();
    for (int i = 0; i < 4; i++) tap(TC_BTN_DOWN);
    lang = tc_lang();
    tap(TC_BTN_RIGHT);
    CHECK(tc_lang() != lang);
    CHECK_EQ(tc_pic_mode(), TC_PIC_TONES);
    CHECK_EQ(tc_host_setting_load("pic:menu-b", 9), -1);
    tc_set_lang(TC_LANG_EN);
}

static void test_price(void) {
    static uint8_t pix[PH * PW], pal[1024];
    make_palette(pal, 256);
    tc_par_set_max(1);
    for (int mode = 0; mode < TC_PIC_MODES; mode++) {
        start("price");
        set_mode(mode);
        tc_chip_acc.pixels = 0;
        tc_blit_pal(pix, PW * PH, PW, PH, PW, 10, 10, pal, 1024, TC_PAL_BPP8 | TC_OPAQUE);
        CHECK_EQ(tc_chip_acc.pixels, tc_blit_units(PH, PH * 9, 0) + TC_PAL_UNITS(mode, PW * PH));
        tc_chip_acc.pixels = 0;
        tc_blit_pal(pix, PW * PH, PW, PH, PW, -30, 200, pal, 1024, TC_PAL_BPP8 | TC_OPAQUE);
        CHECK_EQ(tc_chip_acc.pixels, tc_blit_units(40, 40 * 5, 0) + TC_PAL_UNITS(mode, 40 * 40));
    }
    tc_par_set_max(TC_PAR_MAX);
    for (int mode = 0; mode < TC_PIC_MODES; mode++) {
        start("price, two cores");
        set_mode(mode);
        tc_chip_acc.pixels = 0;
        tc_blit_pal(pix, PW * PH, PW, PH, PW, 10, 10, pal, 1024, TC_PAL_BPP8 | TC_OPAQUE);
        const uint32_t half = tc_blit_units(PH - PH / 2, (PH - PH / 2) * 9, 0) + TC_PAL_UNITS(mode, PW * (PH - PH / 2));
        CHECK_EQ(tc_chip_acc.pixels, mode == TC_PIC_ATKINSON || tc_par_parts() < 2 ? tc_blit_units(PH, PH * 9, 0) + TC_PAL_UNITS(mode, PW * PH)
                                     : (uint32_t)((uint64_t)half * TC_COST_PAR_PERMILLE * (uint32_t)tc_par_busy_permille() / 1000000u) + (uint32_t)TC_COST_PAR_JOIN);
    }
    CHECK(TC_PAL_UNITS(TC_PIC_ATKINSON, 1000) > TC_PAL_UNITS(TC_PIC_TONES, 1000));
}

/* Lua calls blit_pal in a 16 KB task on boards without PSRAM. The size of the clipped picture sets the size of the stack buffers in blit_pal. */
enum { SMALL_W = 128, SMALL_H = 64 };
static size_t pal_stack(const uint8_t *pix, const uint8_t *pal, int mode, int w, int h) {
    start("stack");
    tc_set_screen(SMALL_W, SMALL_H);
    set_mode(mode);
    stack_paint();
    const int r = tc_blit_pal(pix, w * h, w, h, w, 0, 0, pal, 1024, TC_PAL_BPP8 | TC_OPAQUE);
    const size_t used = stack_used();
    CHECK_EQ(r, 0);
    return used;
}
static void test_stack(void) {
    static uint8_t pix[SMALL_W * SMALL_H], pal[1024];
    make_palette(pal, 256);
    for (int i = 0; i < SMALL_W * SMALL_H; i++) pix[i] = (uint8_t)rnd();
    for (int mode = 0; mode < TC_PIC_MODES; mode++) {
        const size_t full = pal_stack(pix, pal, mode, SMALL_W, SMALL_H);
        const size_t part = pal_stack(pix, pal, mode, 16, 8);
        printf("blit_pal stack, mode %d: %zu bytes (display-sized picture), %zu (16 x 8)\n", mode, full, part);
        CHECK(full <= (mode == TC_PIC_ATKINSON ? 3300u : 2400u));
        CHECK(part < full);
    }
}

static void color_layer(void) {
    static uint8_t pix[8 * 4 * 2], pal[1024];
    start("color");
    memset(pix, 200, sizeof pix); memset(pal, 90, sizeof pal);
    tc_cls(0);
    CHECK_EQ(tc_blit_pal(pix, sizeof pix, 8, 4, 8, 0, 0, pal, sizeof pal, TC_PAL_COLOR), 0);
    CHECK_EQ(tc_blit_pal(pix, sizeof pix, 8, 4, 16, 0, 0, NULL, 0, TC_PAL_RGB565 | TC_PAL_COLOR), 0);
    CHECK_EQ(tc_blit_pal(pix, sizeof pix, 8, 4, 16, 0, 0, NULL, 0, TC_PAL_RGB565), -1);
    CHECK_EQ(tc_blit_pal(pix, sizeof pix - 1, 8, 4, 16, 0, 0, NULL, 0, TC_PAL_RGB565 | TC_PAL_COLOR), -1);
    CHECK_EQ(tc_blit_pal(pix, sizeof pix, 8, 4, 15, 0, 0, NULL, 0, TC_PAL_RGB565 | TC_PAL_COLOR), -1);
    CHECK_EQ(tc_pic_used(), 0);
    for (int i = 0; i < tc_board_bytes(); i++) if (tc_framebuffer()[i]) { CHECK(!"PAL_COLOR drew a dot"); break; }
}

int main(void) {
    color_layer();
    test_modes();
    test_depths_agree();
    test_placement();
    test_off_screen();
    test_palette_cache();
    test_refusals();
    test_mode_choice();
    test_names();
    test_menu_row();
    test_price();
    test_stack();
    if (failures) { printf("%d check(s) failed\n", failures); return 1; }
    printf("blit_pal tests passed\n");
    return 0;
}
