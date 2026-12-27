#include "phys.h"
#include <stdlib.h>
#include "run_host.h"
#include "blit.h"
#include "sheet.h"
#include "tc_state.h"
#include "cart.h"

static uint32_t seed = 12345;
static int rnd(int n) { seed = seed * 1664525u + 1013904223u; return (int)((seed >> 8) % (uint32_t)n); }

#include "ref_blit.h"

static void random_fb(void) { for (int i = 0; i < tc.stride * tc.h; i++) tc.fb[i] = (uint8_t)rnd(256); }
static void random_view(void) {
    tc_camera(rnd(41) - 20, rnd(41) - 20);
    if (rnd(3)) tc_clip(rnd(120) - 10, rnd(120) - 10, rnd(200), rnd(160)); else tc_clip_reset();
}

static void test_blit_equivalence(void) {
    static uint8_t fb_a[T_PHYS_BYTES], bits[64 * 8], mask[64 * 8];
    long cases = 0;
    tc_set_scale(1);
    for (int n = 0; n < 20000; n++) {
        int w = 1 + rnd(n % 7 == 0 ? 64 : 24), h = 1 + rnd(20), stride = (w + 7) >> 3;
        for (int i = 0; i < stride * h; i++) { bits[i] = (uint8_t)rnd(256); mask[i] = (uint8_t)rnd(256); if (rnd(4) == 0) mask[i] = 0xFF; }
        tc_sprite s = {(uint16_t)w, (uint16_t)h, bits, rnd(3) ? mask : NULL};
        int flags = rnd(4) | (rnd(2) ? TC_OPAQUE : 0) | (rnd(8) == 0 ? rnd(4) << TC_ROT_SHIFT : 0);
        int x = rnd(460) - 30, y = rnd(280) - 30, color = rnd(2);
        tc_set_scale(1 + (n % 5 == 0 ? rnd(2) : 0));
        random_view();
        tc_color(color);
        tc_modes(rnd(3) ? 16 : rnd(17), rnd(2) ? TC_DRAW_INK : rnd(3));
        random_fb();
        memcpy(fb_a, tc.fb, sizeof fb_a);
        tc_chip_acc.pixels = 0;
        ref_blit(&s, x, y, flags);
        uint32_t ref_px = tc_chip_acc.pixels;
        static uint8_t fb_ref[T_PHYS_BYTES];
        memcpy(fb_ref, tc.fb, sizeof fb_ref);
        memcpy(tc.fb, fb_a, sizeof fb_a);
        tc_chip_acc.pixels = 0;
        tc_blit(&s, x, y, flags);
        if (memcmp(fb_ref, tc.fb, sizeof fb_ref) || ref_px != tc_chip_acc.pixels) {
            CHECK(0);
            printf("  blit differs: mode %d dither %d, %dx%d at %d,%d flags %d mask %d clip %d..%d %d..%d cam %d,%d (pixels %u vs %u)\n", tc.drawmode, tc.dither, w, h, x, y, flags, s.mask != NULL,
                   tc.clip_x0, tc.clip_x1, tc.clip_y0, tc.clip_y1, tc.cam_x, tc.cam_y, ref_px, tc_chip_acc.pixels);
            return;
        }
        cases++;
    }
    tc_modes(16, TC_DRAW_INK);
    tc_set_scale(1);
    printf("test_sheet: %ld random blits identical to the per-pixel blit (screen and cost)\n", cases);
}

enum { MW = 40, MH = 24 };
static uint8_t mb[MH][MW], mm[MH][MW];

static void model_set(int x, int y, int v) { mb[y][x] = v == SHEET_INK; mm[y][x] = v != SHEET_CLEAR; }
static int model_get(int x, int y) { return mb[y][x] ? SHEET_INK : mm[y][x] ? SHEET_PAPER : SHEET_CLEAR; }

static void fill_random(void) {
    for (int y = 0; y < MH; y++)
        for (int x = 0; x < MW; x++) { int v = rnd(3); v = v == 0 ? SHEET_CLEAR : v == 1 ? SHEET_PAPER : SHEET_INK; model_set(x, y, v); tc_sheet_set(x, y, v); }
}

static int same_as_model(void) {
    for (int y = 0; y < MH; y++)
        for (int x = 0; x < MW; x++) if (tc_sheet_get(x, y) != model_get(x, y)) return 0;
    return 1;
}

static void model_op(int op, int sx, int sy, int w, int h, int dx, int dy, uint8_t sb[MH][MW], uint8_t sm[MH][MW]) {
    static uint8_t cb[MH][MW], cm[MH][MW];
    memcpy(cb, sb, sizeof cb); memcpy(cm, sm, sizeof cm);
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            int x = sx + i, y = sy + j, X = dx + i, Y = dy + j;
            if (x < 0 || y < 0 || x >= MW || y >= MH || X < 0 || Y < 0 || X >= MW || Y >= MH) continue;
            int b = cb[y][x], m = cm[y][x], B = mb[Y][X], M = mm[Y][X];
            switch (op) {
            case SHEET_OP_AND: B &= b; M &= m; break;
            case SHEET_OP_OR: B |= b; M |= m; break;
            case SHEET_OP_ANDNOT: B &= !b; M &= !m; break;
            case SHEET_OP_XOR: B ^= b; M |= m; break;
            default: B = b; M = m; break;
            }
            mb[Y][X] = (uint8_t)(B & M); mm[Y][X] = (uint8_t)M;
        }
}

static void test_ops_and_count(void) {
    static uint8_t ob[MH][MW], om[MH][MW];
    CHECK_EQ(tc_sheet_create(0, MW, MH, 8, 8), SHEET_OK);
    CHECK_EQ(tc_sheet_create(1, MW, MH, 8, 8), SHEET_OK);
    long same_cases = 0, other_cases = 0, counts = 0;
    for (int n = 0; n < 6000; n++) {
        int op = rnd(5), other = n % 2, w = 1 + rnd(MW), h = 1 + rnd(MH), sx = rnd(MW + 20) - 10, sy = rnd(MH + 12) - 6, dx = rnd(MW + 20) - 10, dy = rnd(MH + 12) - 6;
        tc_sheet_select(0);
        fill_random();
        if (other) {
            tc_sheet_select(1);
            for (int y = 0; y < MH; y++) for (int x = 0; x < MW; x++) { int v = rnd(3) == 0 ? SHEET_INK : rnd(2) ? SHEET_PAPER : SHEET_CLEAR; ob[y][x] = v == SHEET_INK; om[y][x] = v != SHEET_CLEAR; tc_sheet_set(x, y, v); }
            tc_sheet_select(0);
            model_op(op, sx, sy, w, h, dx, dy, ob, om);
        } else {
            memcpy(ob, mb, sizeof ob); memcpy(om, mm, sizeof om);
            model_op(op, sx, sy, w, h, dx, dy, ob, om);
        }
        tc_sheet_op(op, sx, sy, w, h, dx, dy, other ? 1 : -1);
        if (!same_as_model()) { CHECK(0); printf("  sheetop %d (%d,%d %dx%d) -> (%d,%d) other=%d differs\n", op, sx, sy, w, h, dx, dy, other); return; }
        other ? other_cases++ : same_cases++;
        int cx = rnd(MW + 10) - 5, cy = rnd(MH + 10) - 5, cw = rnd(MW + 10), ch = rnd(MH + 10), want = 0;
        for (int y = cy; y < cy + ch; y++) for (int x = cx; x < cx + cw; x++) if (x >= 0 && y >= 0 && x < MW && y < MH && mb[y][x]) want++;
        if (tc_sheet_count(cx, cy, cw, ch) != want) { CHECK(0); printf("  scount %d,%d %dx%d: %d vs %d\n", cx, cy, cw, ch, tc_sheet_count(cx, cy, cw, ch), want); return; }
        counts++;
    }
    printf("test_sheet: %ld sheetop on one sheet (overlapping rects included), %ld between two sheets, %ld scount: identical to the per-pixel model\n", same_cases, other_cases, counts);
}

static void test_stretch_and_spr(void) {
    static uint8_t before[T_PHYS_BYTES];
    int cases = 0;
    tc_set_scale(1);
    tc_sheet_reset();
    for (int n = 0; n < 6000; n++) {
        tc_sheet_select(0);
        tc_sheet_create(0, MW, MH, 8, 8);
        fill_random();
        int sw = 1 + rnd(12), sh = 1 + rnd(12), sx = rnd(MW + 8) - 4, sy = rnd(MH + 8) - 4, x = rnd(150) - 20, y = rnd(90) - 20, fx = rnd(2), fy = rnd(2), spr = n % 3 == 0;
        int dw = n % 4 == 0 ? sw : 1 + rnd(30), dh = n % 4 == 0 ? sh : 1 + rnd(30);
        if (spr) { sw = 8 * (1 + rnd(2)); sh = 8 * (1 + rnd(2)); dw = sw; dh = sh; sx = rnd(MW / 8) * 8; sy = rnd(MH / 8) * 8; }
        random_view();
        random_fb();
        memcpy(before, tc.fb, sizeof before);
        if (spr) tc_sheet_spr(sx / 8 + sy / 8 * (MW / 8) , x, y, (float)sw / 8, (float)sh / 8, fx, fy);
        else tc_sheet_sspr(sx, sy, sw, sh, x, y, dw, dh, fx, fy);
        for (int j = 0; j < dh; j++)
            for (int i = 0; i < dw; i++) {
                int px = x + i - tc.cam_x, py = y + j - tc.cam_y;
                if (px < tc.clip_x0 || px >= tc.clip_x1 || py < tc.clip_y0 || py >= tc.clip_y1) continue;
                int c = (int)((long)i * sw / dw), r = (int)((long)j * sh / dh);
                int col = sx + (fx ? sw - 1 - c : c), row = sy + (fy ? sh - 1 - r : r);
                int cls = col < 0 || row < 0 || col >= MW || row >= MH ? -1 : model_get(col, row);
                if (cls == SHEET_CLEAR || cls < 0) continue;
                uint8_t m = (uint8_t)(0x80 >> (px & 7)), *p = &before[py * tc.stride + (px >> 3)];
                *p = cls == SHEET_INK ? (uint8_t)(*p | m) : (uint8_t)(*p & ~m);
            }
        if (memcmp(before, tc.fb, sizeof before)) {
            CHECK(0);
            printf("  %s src %d,%d %dx%d -> %d,%d %dx%d flip %d%d differs\n", spr ? "spr" : "sspr", sx, sy, sw, sh, x, y, dw, dh, fx, fy);
            return;
        }
        cases++;
    }
    tc_set_scale(1);
    printf("test_sheet: %d random spr / sspr (stretch, flips, camera, clip, source partly outside the sheet) identical to the per-pixel model\n", cases);
}

static void test_stretch_onto_wide_target(void) {
    enum { TW = 1024, TH = 16 };
    int cases = 0;
    tc_sheet_reset();
    for (int n = 0; n < 300; n++) {
        tc_sheet_create(2, TW, TH, 8, 8);
        tc_sheet_select(0);
        tc_sheet_create(0, MW, MH, 8, 8);
        fill_random();
        int sw = 1 + rnd(MW), sh = 1 + rnd(MH), sx = rnd(MW - sw + 1), sy = rnd(MH - sh + 1), fx = rnd(2), fy = rnd(2);
        int huge = n % 3 == 0, dw = huge ? 100000000 + rnd(1000) : 400 + rnd(1200), dh = 1 + rnd(TH), x = huge ? -(dw - 300) + rnd(400) : rnd(300) - 100, y = rnd(8) - 4;
        CHECK_EQ(tc_sheet_target(2), SHEET_OK);
        tc_sheet_sspr(sx, sy, sw, sh, x, y, dw, dh, fx, fy);
        tc_sheet_target(-1);
        for (int j = 0; j < TH; j++)
            for (int i = 0; i < TW; i++) {
                int want = SHEET_CLEAR, di = i - x, dj = j - y;
                if (di >= 0 && di < dw && dj >= 0 && dj < dh) {
                    int c = (int)((int64_t)di * sw / dw), r = (int)((int64_t)dj * sh / dh);
                    want = model_get(sx + (fx ? sw - 1 - c : c), sy + (fy ? sh - 1 - r : r));
                }
                int got = tc_sheet_select(2) == SHEET_OK ? tc_sheet_get(i, j) : -1;
                if (got != want) { CHECK(0); printf("  wide target: sspr %dx%d -> %dx%d at %d,%d flip %d%d: pixel %d,%d is %d, want %d\n", sw, sh, dw, dh, x, y, fx, fy, i, j, got, want); return; }
            }
        cases++;
    }
    tc_sheet_reset();
    printf("test_sheet: %d stretched sspr onto a 1024x16 target sheet (destination 100 million wide) identical to the per-pixel formula\n", cases);
}

static void test_integer_enlargement(void) {
    enum { TW = 200, TH = 120 };
    static uint8_t fb0[T_PHYS_BYTES], fb_general[T_PHYS_BYTES], tb0[TH * ((TW + 7) / 8)], tm0[TH * ((TW + 7) / 8)], tb_general[sizeof tb0], tm_general[sizeof tm0];
    long cases = 0, per_k[9] = {0};
    for (int n = 0; n < 12000; n++) {
        const int k = 2 + n % 7, to_target = n % 5 == 0;
        tc_sheet_reset();
        tc_sheet_create(2, TW, TH, 8, 8);
        tc_sheet_select(0);
        tc_sheet_create(0, MW, MH, 8, 8);
        fill_random();
        tc_set_scale(1 + (n % 11 == 0));
        const int sw = 1 + rnd(n % 3 == 0 ? MW : 14), sh = 1 + rnd(n % 3 == 0 ? MH : 10), sx = rnd(MW + 8) - 4, sy = rnd(MH + 8) - 4, x = rnd(260) - 80, y = rnd(160) - 60;
        for (int c = 0; c < 3; c++) tc_sheet_palt(c, rnd(2));
        const int dither = rnd(3) ? 16 : rnd(16), mode = rnd(3);
        random_fb();
        memcpy(fb0, tc.fb, sizeof fb0);
        const tc_sheet *tgt = NULL;
        if (to_target) {
            tc_sheet_select(2);
            tgt = tc_sheet_current();
            for (int i = 0; i < tgt->stride * tgt->h; i++) { tgt->bits[i] = (uint8_t)rnd(256); tgt->mask[i] = (uint8_t)(tgt->bits[i] | rnd(256)); }
            memcpy(tb0, tgt->bits, sizeof tb0); memcpy(tm0, tgt->mask, sizeof tm0);
            tc_sheet_select(0);
            CHECK_EQ(tc_sheet_target(2), SHEET_OK);
        }
        random_view();
        tc_dither(dither);
        tc_drawmode(mode);
        for (int pass = 0; pass < 2; pass++) {
            tc_sheet_sspr_general = !pass;
            memcpy(tc.fb, fb0, sizeof fb0);
            if (to_target) { memcpy(tgt->bits, tb0, sizeof tb0); memcpy(tgt->mask, tm0, sizeof tm0); }
            tc_sheet_sspr(sx, sy, sw, sh, x, y, sw * k, sh * k, 0, 0);
            if (!pass) memcpy(fb_general, tc.fb, sizeof fb_general);
            if (to_target && !pass) { memcpy(tb_general, tgt->bits, sizeof tb0); memcpy(tm_general, tgt->mask, sizeof tm0); }
            if (to_target && pass) { memcpy(tb0, tgt->bits, sizeof tb0); memcpy(tm0, tgt->mask, sizeof tm0); }
        }
        tc_sheet_sspr_general = 0;
        const int same = !memcmp(fb_general, tc.fb, sizeof fb_general) && (!to_target || (!memcmp(tb_general, tb0, sizeof tb0) && !memcmp(tm_general, tm0, sizeof tm0)));
        tc_dither(16); tc_drawmode(0);
        tc_sheet_target(-1);
        if (!same) {
            CHECK(0);
            printf("  integer sspr k=%d src %d,%d %dx%d at %d,%d target %d dither %d mode %d clip %d..%d %d..%d cam %d,%d differs\n", k, sx, sy, sw, sh, x, y, to_target, dither, mode, tc.clip_x0, tc.clip_x1, tc.clip_y0, tc.clip_y1, tc.cam_x, tc.cam_y);
            return;
        }
        cases++; per_k[k]++;
    }
    tc_set_scale(1);
    tc_sheet_reset();
    printf("test_sheet: %ld random integer enlargements (k = 2..8, %ld of k=3) byte-identical to the general path under random camera, clip, palt, dither, drawmode, target sheet\n", cases, per_k[3]);
}

static void test_load_and_limits(void) {
    static const uint8_t two_planes[] = {0xA0, 0x40, 0xE0, 0x60};
    tc_sheet_reset();
    CHECK_EQ(tc_sheet_load(2, two_planes, 4, 3, 2, 0, 0), SHEET_OK);
    CHECK_EQ(tc_sheet_index(), 2);
    CHECK_EQ(tc_sheet_get(0, 0), SHEET_INK); CHECK_EQ(tc_sheet_get(1, 0), SHEET_PAPER); CHECK_EQ(tc_sheet_get(2, 0), SHEET_INK);
    CHECK_EQ(tc_sheet_get(0, 1), SHEET_CLEAR); CHECK_EQ(tc_sheet_get(1, 1), SHEET_INK); CHECK_EQ(tc_sheet_get(2, 1), SHEET_PAPER);
    CHECK_EQ(tc_sheet_get(3, 0), SHEET_CLEAR); CHECK_EQ(tc_sheet_get(-1, 0), SHEET_CLEAR); CHECK_EQ(tc_sheet_get(0, 2), SHEET_CLEAR);
    CHECK_EQ(tc_sheet_load(3, two_planes, 2, 3, 2, 0, 0), SHEET_OK);
    CHECK_EQ(tc_sheet_get(1, 0), SHEET_CLEAR); CHECK_EQ(tc_sheet_get(2, 0), SHEET_INK);
    CHECK_EQ(tc_sheet_load(0, two_planes, 0, 4097, 2, 0, 0), SHEET_BAD_ARGS);
    CHECK_EQ(tc_sheet_load(4, two_planes, 0, 8, 8, 0, 0), SHEET_BAD_ARGS);
    CHECK_EQ(tc_sheet_create(0, 2048, 1024, 8, 8), SHEET_BAD_ARGS);
    CHECK_EQ(tc_sheet_create(0, 1024, 1024, 1, 1), SHEET_BAD_ARGS);
    CHECK_EQ(tc_sheet_create(0, 16, 16, 32, 8), SHEET_BAD_ARGS);
    static const uint8_t cells[] = {1, 0, 2, 1, 0xFF, 0xFF};
    CHECK_EQ(tc_map_load(1, cells, sizeof cells, 3, 1), SHEET_OK);
    CHECK_EQ(tc_map_get(0, 0), 1); CHECK_EQ(tc_map_get(1, 0), 0x102); CHECK_EQ(tc_map_get(2, 0), 65535); CHECK_EQ(tc_map_get(3, 0), 0); CHECK_EQ(tc_map_get(0, -1), 0);
    tc_map_set(9, 9, 5); tc_map_set(-1, 0, 5);
    CHECK_EQ(tc_map_load(2, cells, 2, 3, 1), SHEET_OK);
    CHECK_EQ(tc_map_get(0, 0), 1); CHECK_EQ(tc_map_get(1, 0), 0);
    CHECK_EQ(tc_map_load(4, cells, 6, 3, 1), SHEET_BAD_ARGS);
    CHECK_EQ(tc_map_size(1000, 1000), SHEET_BAD_ARGS);
    tc_sheet_reset();
    int w, h;
    tc_map_dims(&w, &h);
    CHECK_EQ(w, 128); CHECK_EQ(h, 32);
    CHECK_EQ(tc_sheet_current()->w, 128); CHECK_EQ(tc_sheet_current()->tw, 8); CHECK_EQ(tc_sheet_current()->ntiles, 256);
}

static void test_blobs_as_sources(void) {
    static const uint8_t bytes[] = {0xF0, 0x0F, 1, 0, 2, 1};
    tc_blob_table t = {.count = 2};
    t.blob[0] = (tc_blob){(const uint8_t *)"pix", 3, 0, 2};
    t.blob[1] = (tc_blob){(const uint8_t *)"map", 3, 2, 4};
    static const char src[] =
        ""
        "function _init()\n"
        "  sheet(2, data('pix'), 8, 2) assert(sget(0, 0) == 7 and sget(4, 0) == 0 and sget(4, 1) == 7 and scount(0, 0, 8, 2) == 8)\n"
        "  mapload(1, data('map'), 2, 1) assert(mget(0, 0) == 1 and mget(1, 0) == 258)\n"
        "  sheet(0) sset(0, 0, 7) sset(8, 0, 7) mset(0, 0, 1) mset(1, 0, 1)\n"
        "end\n"
        "function _update() end\n"
        "function _draw() cls(0) map(0, 0, 0, 0, 2, 1) spr(1, 0, 20) sspr(8, 0, 1, 1, 0, 40, 4, 2) end\n";
    release();
    CHECK_EQ(tc_run_lua_data(src, sizeof src - 1, bytes, &t), 0);
    CHECK(tc_run_error() == NULL);
    tc_set_buttons(0);
    step(0, 3);
    CHECK(tc_run_error() == NULL);
    CHECK_EQ(tc_p8_soft_error_count(), 0);
    CHECK_EQ(tc_pget(0, 0) + tc_pget(0, 20), 2);
    CHECK_EQ(count_ink() > 8, 1);
    release();
    static const char names[] = "function _init() assert(sheet and map and spr and sspr and sheetop and scount and palt and animtile) end function _update() end function _draw() end";
    CHECK_EQ(tc_run_lua(names, sizeof names - 1), 0);
    step(0, 2);
    CHECK(tc_run_error() == NULL);
    CHECK_EQ(tc_p8_soft_error_count(), 0);
}

static void test_grab(void) {
    enum { GW = 96, GH = 20 };
    tc_set_scale(1);
    tc_camera(0, 0); tc_clip_reset();
    CHECK_EQ(tc_sheet_create(2, GW, GH, 8, 8), SHEET_OK);
    long cases = 0;
    for (int n = 0; n < 3000; n++) {
        random_fb();
        const int w = 1 + rnd(GW + 8), h = 1 + rnd(GH + 4), sx = rnd(n % 3 ? tc_width() : 4 * 8) - 2, sy = rnd(30) - 4;
        const int dx = n % 2 ? sx + 8 * (rnd(5) - 2) : rnd(GW + 12) - 6, dy = rnd(GH + 8) - 4;
        tc_sheet_select(2);
        for (int y = 0; y < GH; y++) for (int x = 0; x < GW; x++) tc_sheet_set(x, y, SHEET_CLEAR);
        tc_sheet_select(0);
        tc_sheet_grab(2, dx, dy, sx, sy, w, h);
        tc_sheet_select(2);
        for (int y = 0; y < GH; y++)
            for (int x = 0; x < GW; x++) {
                const int fx = x - dx + sx, fy = y - dy + sy;
                const int in = x >= dx && x < dx + w && y >= dy && y < dy + h && fx >= 0 && fx < tc_width() && fy >= 0 && fy < tc_height();
                const int want = in ? (tc_pget(fx, fy) ? SHEET_INK : SHEET_PAPER) : SHEET_CLEAR;
                if (tc_sheet_get(x, y) != want) { CHECK(0); printf("  grab(%d,%d <- %d,%d %dx%d): pixel %d,%d is %d, want %d\n", dx, dy, sx, sy, w, h, x, y, tc_sheet_get(x, y), want); return; }
            }
        tc_sheet_select(0);
        cases++;
    }
    printf("test_sheet: %ld grabs (aligned and unaligned, cut by the screen and the sheet): identical to the per-pixel copy\n", cases);
}

void test_sheet(const char *checks_path) {
    static char *src;
    uint32_t len;
    test_blit_equivalence();
    test_ops_and_count();
    test_grab();
    test_stretch_and_spr();
    test_stretch_onto_wide_target();
    test_integer_enlargement();
    test_load_and_limits();
    test_blobs_as_sources();
    tc_sheet_reset();
    src = (char *)slurp(checks_path, &len);
    release();
    CHECK_EQ(tc_run_lua(src, len), 0);
    float v = slot(0);
    if (tc_run_error()) printf("  sheet_checks.lua: %s\n", tc_run_error());
    CHECK(tc_run_error() == NULL && v >= 60);
    printf("test_sheet: %d checks of sheet_checks.lua passed\n", (int)v);
}
