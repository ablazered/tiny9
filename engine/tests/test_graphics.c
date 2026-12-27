#include "phys.h"
#include <stdlib.h>
#include "run_host.h"
#include "blit.h"
#include "gfx_cost.h"
#include "sheet.h"
#include "tc_state.h"
#include "fx.h"
#include "p8_c.h"
#include "stack_mark.h"

static uint32_t seed = 4242;
static int rnd(int n) { seed = seed * 1664525u + 1013904223u; return (int)((seed >> 8) % (uint32_t)n); }

static void noise(void) { for (int i = 0; i < tc.stride * tc.h; i++) tc.fb[i] = (uint8_t)rnd(256); }
static void plain(void) { tc_set_scale(1); tc_color(1); tc_fillp(0); tc_fillp_opaque(0); tc_fillp_skip((const uint8_t[8]){0}); tc_dither(16); tc_drawmode(0); tc_text_step(0); }

static void test_lua_checks(void) {
    uint32_t len;
    char *src = (char *)slurp("tests/gfx_checks.lua", &len);
    release();
    CHECK_EQ(tc_run_lua(src, len), 0);
    float v = slot(0);
    if (tc_run_error()) printf("  gfx_checks.lua: %s\n", tc_run_error());
    CHECK(tc_run_error() == NULL && v >= 150);
    printf("test_graphics: %d checks of gfx_checks.lua passed\n", (int)v);
    free(src);
}

static void test_rspr_is_blit(void) {
    static uint8_t bits[40 * 5], mask[40 * 5], a[T_PHYS_BYTES];
    for (int n = 0; n < 4000; n++) {
        plain();
        int w = 1 + rnd(36), h = n % 3 ? 1 + rnd(30) : w, stride = (w + 7) / 8, quarter = n % 3 == 0 ? rnd(4) : 0;
        for (int i = 0; i < stride * h; i++) { bits[i] = (uint8_t)rnd(256); mask[i] = rnd(3) ? (uint8_t)rnd(256) : 0xFF; }
        tc_image im = {bits, rnd(4) ? mask : NULL, stride, 0, 0, w, h};
        tc_sprite sp = {(uint16_t)w, (uint16_t)h, bits, im.mask};
        int cx = rnd(460) - 30, cy = rnd(280) - 30, opaque = rnd(2), color = rnd(2);
        tc_camera(rnd(21) - 10, rnd(21) - 10);
        if (rnd(3)) tc_clip(rnd(80) - 10, rnd(80) - 10, rnd(300), rnd(200));
        tc_color(color);
        noise();
        memcpy(a, tc.fb, sizeof a);
        int flags = (opaque ? TC_OPAQUE : 0) | (quarter ? (4 - quarter) << TC_ROT_SHIFT : 0);     /* A counterclockwise turn of the rspr angle is a clockwise turn of the blit. */
        tc_blit(&sp, cx - (w >> 1) - 0, cy - (h >> 1), flags & ~TC_ROT_MASK);
        if (!quarter) {
            uint8_t want[T_PHYS_BYTES];
            memcpy(want, tc.fb, sizeof want);
            memcpy(tc.fb, a, sizeof a);
            tc_rspr(&im, cx, cy, 0, 256, 256, TC_BLIT_SKIP_CLEAR | (opaque ? 0 : TC_BLIT_SKIP_PAPER), color);
            if (memcmp(want, tc.fb, sizeof want)) {
                CHECK(0);
                printf("  rspr differs from blit: %dx%d at %d,%d opaque %d mask %d color %d cam %d,%d clip %d..%d %d..%d\n", w, h, cx, cy, opaque, im.mask != NULL, color, tc.cam_x, tc.cam_y, tc.clip_x0, tc.clip_x1, tc.clip_y0, tc.clip_y1);
                for (int y = 0; y < tc.h; y++) for (int x = 0; x < tc.w; x++) if (((want[y * tc.stride + x / 8] ^ tc.fb[y * tc.stride + x / 8]) >> (7 - x % 8)) & 1) { printf("    first difference at %d,%d (blit %d)\n", x, y, (want[y * tc.stride + x / 8] >> (7 - x % 8)) & 1); y = tc.h; break; }
                return;
            }
        } else {
            memcpy(tc.fb, a, sizeof a);
            tc_blit(&sp, cx - (h >> 1), cy - (w >> 1), (flags & ~TC_ROT_MASK) | ((4 - quarter) << TC_ROT_SHIFT));
            uint8_t want[T_PHYS_BYTES];
            memcpy(want, tc.fb, sizeof want);
            memcpy(tc.fb, a, sizeof a);
            tc_rspr(&im, cx, cy, quarter * 16384, 256, 256, TC_BLIT_SKIP_CLEAR | (opaque ? 0 : TC_BLIT_SKIP_PAPER), color);
            if (memcmp(want, tc.fb, sizeof want)) { CHECK(0); printf("  rspr quarter %d differs from the rotated blit: %dx%d at %d,%d\n", quarter, w, h, cx, cy); return; }
        }
    }
    plain();
    printf("test_graphics: 4000 random rspr calls equal tc_blit (angle 0, and quarter turns of squares)\n");
}

static void draw_any(int kind, int a, int b, int c, int d) {
    static uint8_t bits[64];
    for (int i = 0; i < 64; i++) bits[i] = (uint8_t)(i * 37 + a);
    tc_sprite sp = {16, 16, bits, NULL};
    tc_image im = {bits, NULL, 2, 0, 0, 16, 16};
    int32_t p[10] = {a, b, c, d, b, a, c + 7, b + 9, a - 5, d + 3};
    switch (kind) {
    case 0: tc_rectfill(a, b, c % 40 + 1, d % 30 + 1); break;
    case 1: tc_line(a, b, c, d); break;
    case 2: tc_circfill(a, b, c % 20); break;
    case 3: tc_circ(a, b, c % 20); break;
    case 4: tc_trifill(a, b, c, d, b, a); break;
    case 5: tc_polyfill(p, 5); break;
    case 6: tc_poly(p, 5, 1); break;
    case 7: tc_text("Hello", a, b); break;
    case 8: tc_blit(&sp, a, b, TC_OPAQUE); break;
    case 9: tc_rspr(&im, a, b, c * 97, 256 + d, 300, TC_BLIT_SKIP_CLEAR, 1); break;
    case 10: tc_textbox("one two three four", 18, a, b, 60, (a + b) % 3, 1); break;
    default: tc_text_outline("Ab", a, b, 1, 1); break;
    }
}

static void test_xor_twice(void) {
    static uint8_t before[T_PHYS_BYTES];
    int bad = 0;
    for (int n = 0; n < 1200 && !bad; n++) {
        plain();
        noise();
        memcpy(before, tc.fb, sizeof before);
        int kind = n % 12, a = rnd(380), b = rnd(220), c = rnd(380), d = rnd(220);
        if (rnd(2)) tc_fillp_custom((const uint8_t[8]){0xAA, 0x55, 0xAA, 0x55, 0xF0, 0xF0, 0x0F, 0x0F});
        if (rnd(2)) tc_dither(1 + rnd(15));
        tc_drawmode(TC_DRAW_XOR);
        draw_any(kind, a, b, c, d);
        int changed = memcmp(before, tc.fb, sizeof before) != 0;
        draw_any(kind, a, b, c, d);
        tc_drawmode(TC_DRAW_INK);
        if (memcmp(before, tc.fb, sizeof before)) { CHECK(0); printf("  xor twice leaves a trace: shape %d at %d %d %d %d\n", kind, a, b, c, d); bad = 1; }
        (void)changed;
    }
    plain();
    printf("test_graphics: 1200 random shapes, pictures, text and polygons drawn twice in xor mode leave the screen as it was\n");
}

static int ink_at(int x, int y) { return tc_pget(x, y); }

static void test_polygons(void) {
    static uint8_t fan[T_PHYS_BYTES], whole[T_PHYS_BYTES];
    int worst_gap = 0;
    plain();
    for (int n = 0; n < 600; n++) {
        int cx = 60 + rnd(280), cy = 40 + rnd(160), count = 3 + rnd(7), r = 3 + rnd(40);
        int32_t p[20];
        uint32_t a = (uint32_t)rnd(1000);
        for (int i = 0; i < count; i++) {
            double t = (double)(a + (uint32_t)(i * 1000 / count)) / 1000.0 * 6.283185307179586;
            p[2 * i] = cx + (int)(r * __builtin_cos(t) * (n % 2 ? 1.0 : 1.7) + (__builtin_cos(t) < 0 ? -0.5 : 0.5));
            p[2 * i + 1] = cy + (int)(r * __builtin_sin(t) + (__builtin_sin(t) < 0 ? -0.5 : 0.5));
        }
        tc_cls(0); tc_color(1);
        for (int i = 0; i < count; i++) tc_trifill(cx, cy, p[2 * i], p[2 * i + 1], p[2 * ((i + 1) % count)], p[2 * ((i + 1) % count) + 1]);
        memcpy(fan, tc.fb, sizeof fan);
        tc_cls(0);
        tc_polyfill(p, count);
        memcpy(whole, tc.fb, sizeof whole);
        for (int i = 0; i < count; i++) if (p[2 * i] >= 0 && p[2 * i] < tc_width() && p[2 * i + 1] >= 0 && p[2 * i + 1] < tc_height() && !ink_at(p[2 * i], p[2 * i + 1])) {
            CHECK(0);
            printf("  polyfill misses its vertex %d (case %d):", i, n);
            for (int k = 0; k < count; k++) printf(" %d,%d", p[2 * k], p[2 * k + 1]);
            printf("\n");
        }
        int gaps = 0;
        for (size_t i = 0; i < sizeof whole; i++) gaps += __builtin_popcount(whole[i] ^ fan[i]);
        if (gaps > worst_gap) worst_gap = gaps;
        CHECK_EQ(gaps, 0);
        if (gaps) { printf("  polygon of %d vertices around %d,%d radius %d differs from its fan by %d pixels\n", count, cx, cy, r, gaps); break; }
    }
    printf("test_graphics: 600 convex polygons equal the union of their fans of trifill (no cracks), every vertex is drawn\n");
    plain();
    tc_cls(0);
    tc_trifill(0, 0, 399, 0, 200, 239);
    long ink = count_ink(), exact = 399L * 239 / 2, perim = 399 + 2 * 240;
    CHECK(ink >= exact - perim && ink <= exact + perim);
    tc_cls(0);
    tc_chip_acc.pixels = 0;
    tc_trifill(-100, -100, -50, -100, -75, -50);
    CHECK_EQ(tc_chip_acc.pixels, TC_COST_POLY_CALL);
    CHECK_EQ(count_ink(), 0);
}

static int box_solid(int x, int y, int w, int h, int bit) {
    const tc_sheet *s = tc_sheet_current();
    int tw = s->tw, th = s->th;
    for (int cy = (y >= 0 ? y / th : -((-y + th - 1) / th)); cy <= ((y + h - 1) >= 0 ? (y + h - 1) / th : -((-(y + h - 1) + th - 1) / th)); cy++)
        for (int cx = (x >= 0 ? x / tw : -((-x + tw - 1) / tw)); cx <= ((x + w - 1) >= 0 ? (x + w - 1) / tw : -((-(x + w - 1) + tw - 1) / tw)); cx++) {
            int n = tc_map_get(cx, cy) & tc_map_mask();
            if (n && n < s->ntiles && (s->flags[n] >> bit & 1)) return 1;
        }
    return 0;
}

static void test_mapmove(void) {
    plain();
    tc_sheet_reset();
    CHECK_EQ(tc_sheet_create(0, 64, 64, 8, 8), SHEET_OK);
    for (int t = 1; t < 8; t++) tc_sheet_set_flags(t, t);
    long cases = 0, blocked = 0;
    for (int n = 0; n < 6000; n++) {
        int mw = 3 + rnd(12), mh = 3 + rnd(10), ring = n % 3 == 0 ? rnd(4) : 0, bit = rnd(3);
        CHECK_EQ(tc_map_size(mw, mh), SHEET_OK);
        tc_map_set_wrap(ring);
        for (int i = 0; i < mw * mh; i++) tc_map_set(i % mw, i / mw, rnd(4) ? 0 : 1 + rnd(7));
        int w = 1 + rnd(20), h = 1 + rnd(20), x, y, tries = 0;
        do { x = rnd(mw * 8 + 40) - 20; y = rnd(mh * 8 + 40) - 20; } while (box_solid(x, y, w, h, bit) && ++tries < 50);
        if (box_solid(x, y, w, h, bit)) continue;
        int dx = rnd(121) - 60, dy = rnd(121) - 60, rx = x, ry = y, hx = 0, hy = 0;
        const float in[6] = {(float)x, (float)y, (float)w, (float)h, (float)dx, (float)dy};
        float res[4];
        tc_map_move(in, bit, -1, res);
        const int out[4] = {(int)res[0], (int)res[1], (int)res[2], (int)res[3]};
        for (int s = 0; s < (dx < 0 ? -dx : dx); s++) { int nx = rx + (dx < 0 ? -1 : 1); if (box_solid(nx, ry, w, h, bit)) { hx = dx < 0 ? -1 : 1; break; } rx = nx; }
        for (int s = 0; s < (dy < 0 ? -dy : dy); s++) { int ny = ry + (dy < 0 ? -1 : 1); if (box_solid(rx, ny, w, h, bit)) { hy = dy < 0 ? -1 : 1; break; } ry = ny; }
        if (out[0] != rx || out[1] != ry || out[2] != hx || out[3] != hy) {
            CHECK(0);
            printf("  mapmove %dx%d box at %d,%d by %d,%d bit %d ring %d: got %d,%d,%d,%d, a walk gives %d,%d,%d,%d\n", w, h, x, y, dx, dy, bit, ring, out[0], out[1], out[2], out[3], rx, ry, hx, hy);
            return;
        }
        cases++;
        blocked += hx || hy;
    }
    printf("test_graphics: %ld random mapmove calls (%ld stopped by a wall or floor) equal a pixel-by-pixel walk, with and without rings\n", cases, blocked);
    tc_map_set_wrap(0);
    tc_sheet_reset();
}

static void test_cost(void) {
    static uint8_t bits[64];
    plain();
    tc_cls(0);
    tc_image im = {bits, NULL, 2, 0, 0, 16, 16};
    tc_chip_acc.pixels = 0;
    tc_rspr(&im, -500, -500, 1234, 256, 256, 0, 1);
    CHECK_EQ(tc_chip_acc.pixels, TC_COST_RSPR_CALL);
    tc_chip_acc.pixels = 0;
    tc_rspr(&im, 100, 100, 1234, 256, 256, 0, 1);
    uint32_t small = tc_chip_acc.pixels;
    CHECK(small > TC_COST_RSPR_CALL && (small - TC_COST_RSPR_CALL) % (1 + TC_COST_RSPR_PIXEL) == 0);
    CHECK((small - TC_COST_RSPR_CALL) / (1 + TC_COST_RSPR_PIXEL) >= 16 * 16);
    tc_chip_acc.pixels = 0;
    tc_rspr(&im, 100, 100, 1234, 512, 512, 0, 1);
    CHECK((tc_chip_acc.pixels - TC_COST_RSPR_CALL) > 3 * (small - TC_COST_RSPR_CALL));
    tc_chip_acc.pixels = 0;
    tc_textbox("ab cd", 5, 0, 0, 12, 0, 0);
    CHECK_EQ(tc_chip_acc.pixels, TC_COST_TEXTBOX_CALL + 5 / TC_COST_TEXTBOX_CHARS);
    tc_sheet_reset();
    CHECK_EQ(tc_sheet_create(1, 64, 64, 8, 8), SHEET_OK);
    float list[2 * TC_SPRLIST_FIELDS] = {-1, 0, 0, 0, 8, 8, -500, -500, 8, 8, 0, -1, 0, 0, 0, 8, 8, 100, 100, 8, 8, 0};
    tc_chip_acc.pixels = 0;
    tc_sheet_sprlist(list, 2);
    CHECK_EQ(tc_chip_acc.pixels, TC_COST_SPRLIST_CALL + 2 * TC_COST_SPRLIST_ITEM + tc_blit_units(8, 16, 0));
    tc_chip_acc.pixels = 0;
    tc_sheet_grab(1, 0, 0, 0, 0, 64, 64);
    CHECK_EQ(tc_chip_acc.pixels, TC_COST_GRAB_CALL + (64 * 64 * TC_COST_GRAB_PIXEL_TENTHS + 9) / 10);
    tc_chip_acc.pixels = 0;
    const float still[6] = {0, 0, 8, 8, 0, 0};
    float moved[4];
    tc_map_move(still, 0, -1, moved);
    CHECK_EQ(tc_chip_acc.pixels, TC_COST_MAPMOVE_CALL);
    tc_timer_clear();
    tc_timer_start(5, 1); tc_timer_start(5, 0);
    tc_chip_acc.pixels = 0;
    tc_timer_tick();
    CHECK_EQ(tc_chip_acc.pixels, 1);
    tc_timer_clear();
    tc_sheet_reset();
}

static void test_target_and_state(void) {
    static uint8_t phys[T_PHYS_BYTES];
    plain();
    tc_sheet_reset();
    CHECK_EQ(tc_sheet_create(1, 16, 16, 8, 8), SHEET_OK);
    tc_cls(0);
    CHECK_EQ(tc_sheet_target(1), SHEET_OK);
    CHECK_EQ(tc_width(), 16);
    tc_rectfill(0, 0, 3, 3);
    tc_present(phys);
    CHECK_EQ(tc_width(), 400);
    CHECK(tc.fbp == tc.fb && tc.maskp == NULL);
    CHECK_EQ(count_ink(), 0);
    CHECK_EQ(tc_sheet_target(1), SHEET_OK);
    tc_sheet_reset();
    CHECK(tc.fbp == tc.fb);
    CHECK_EQ(tc_width(), 400);
    CHECK_EQ(tc_sheet_target(2), SHEET_BAD_ARGS);
    tc_dither(5); tc_drawmode(TC_DRAW_XOR); tc_text_step(3);
    tc_set_screen(400, 240);
    CHECK(tc.dither == 16 && tc.drawmode == 0 && tc.text_step == 0);
    plain();
}

static uint32_t menu_screen(int with_state) {
    run(with_state ? "function _init() dither(0.3) drawmode('xor') textstep(3) end function _update() end function _draw() cls(0) end"
                   : "function _init() end function _update() end function _draw() cls(0) end");
    step(0, 4);
    tc_host_menu_request();
    tc_set_buttons(0);
    tc_advance(100000);
    tc_advance(100017);
    uint32_t h = fnv(tc_screen(), tc_phys_bytes());
    tc_host_menu_request();
    tc_advance(100034);
    return h;
}

static void test_menu_is_plain(void) {
    uint32_t plain_menu = menu_screen(0), with_state = menu_screen(1);
    CHECK_EQ(plain_menu, with_state);
    CHECK_EQ(tc.dither, 5);
    CHECK_EQ(tc.drawmode, TC_DRAW_XOR);
    CHECK_EQ(tc.text_step, 3);
    CHECK(tc_run_error() == NULL);
    release();
}

static void test_timers(void) {
    run("fires = {a = {}, b = {}, e = {}, z = {}, x = {}, y = {}, never = {}}\n"
        "function mark(name) local t = fires[name] t[#t + 1] = frame() end\n"
        "function _init()\n"
        "  after(3, function() mark('a') end)\n"
        "  hE = every(2, function() mark('e') if #fires.e == 3 then cancel(hE) end end)\n"
        "  local h = after(4, function() mark('never') end) cancel(h)\n"
        "  after(0, function() mark('z') end)\n"
        "  after(5, function() mark('x') after(2, function() mark('y') end) end)\n"
        "  assert(lerp(10, 20, 0.5) == 15 and clamp(5, 0, 3) == 3 and clamp(-1, 0, 3) == 0 and clamp(2, 0, 3) == 2)\n"
        "  assert(after(1, 5) == nil and every(1) == nil)\n"
        "  local c = after(5, function() mark('never') end) cancel(c)\n"
        "  after(5, function() mark('b') end) cancel(c)\n"
        "  dset(30, #fires.b == 0 and 1 or 0)\n"
        "end\n"
        "function _update()\n"
        "  if frame() == 12 then\n"
        "    dset(0, fires.a[1] or -1) dset(1, #fires.a) dset(2, #fires.e) dset(3, fires.e[1] or -1) dset(4, fires.e[3] or -1)\n"
        "    dset(5, #fires.never) dset(6, fires.z[1] or -1) dset(7, fires.x[1] or -1) dset(8, fires.y[1] or -1)\n"
        "    dset(31, #fires.b)\n"
        "  end\n"
        "end\n"
        "function _draw() end\n");
    step(0, 14);
    CHECK(tc_run_error() == NULL);
    CHECK_EQ(tc_p8_soft_error_count(), 0);
    CHECK_EQ((int)slot(0), 2);
    CHECK_EQ((int)slot(1), 1);
    CHECK_EQ((int)slot(2), 3);
    CHECK_EQ((int)slot(3), 1);
    CHECK_EQ((int)slot(4), 5);
    CHECK_EQ((int)slot(5), 0);
    CHECK_EQ((int)slot(6), 0);
    CHECK_EQ((int)slot(7), 4);
    CHECK_EQ((int)slot(8), 6);
    CHECK_EQ((int)slot(31), 1);

    run("function _init() after(3, function() dset(0, frame()) end) freeze(2) end function _update() end function _draw() end");
    step(0, 8);
    CHECK_EQ((int)slot(0), 4);

    run("function _init() dset(0, 0) dset(1, 0) after(2, function() dset(0, 1) end) every(1, function() dset(1, 1) end) fx_clear() end function _update() end function _draw() end");
    step(0, 6);
    CHECK_EQ((int)slot(0) + (int)slot(1), 0);
    run("function _init() dset(0, 0) after(2, function() dset(0, 1) end) cancel_all() end function _update() end function _draw() end");
    step(0, 6);
    CHECK_EQ((int)slot(0), 0);
    run("function _init() local c = 0 for i = 1, 600 do if after(100, function() end) then c += 1 end end dset(0, c) end function _update() end function _draw() end");
    step(0, 2);
    CHECK_EQ((int)slot(0), TC_TIMERS);
    run("local c = 0 function _init() for i = 1, 512 do every(3, function() c += 1 end) end end function _update() dset(0, c) end function _draw() end");
    step(0, 10);
    CHECK(slot(0) > 0 && (int)slot(0) % 512 == 0);
    run("function _init() after(2, function() dset(0, frame() + 1) end) end function _update() end function _draw() end");
    step(0, 5);
    CHECK_EQ((int)slot(0), 2);
    run("function _init() end function _update() end function _draw() end");
    step(0, 2);
    CHECK_EQ(tc_timer_next(), 0);
}

enum { POLY_N = TC_POLY_MAX + 88 };
static const char poly_lua[] =
    "local function sig() local h = 0 for y = 0, 239, 3 do for x = 0, 399, 3 do h = (h * 31 + pget(x, y)) & 0x7fffffff end end return h end\n"
    "function _draw()\n"
    "  if frame() ~= 1 then return end\n"
    "  local a = array(2 * 600, 'f32') for i = 0, 599 do local t = i / 512 a[2 * i] = 200 + 100 * cos(t) a[2 * i + 1] = 120 + 100 * sin(t) end\n"
    "  cls(0) polyfill(a, 7) local f1 = sig() cls(0) polyfill(a, 7, 512) local f2 = sig() cls(0) polyfill(a, 7, 300) local f3 = sig()\n"
    "  cls(0) poly(a, 7) local o1 = sig() cls(0) poly(a, 7, 512) local o2 = sig() cls(0) poly(a, 7, 300) local o3 = sig()\n"
    "  dset(0, f1 == f2 and o1 == o2 and 1 or 0) dset(1, f1 ~= f3 and o1 ~= o3 and 1 or 0)\n"
    "end\n";
static const char poly_deep_lua[] =
    "local a = array(2 * 600, 'f32') for i = 0, 599 do local t = i / 512 a[2 * i] = 200 + 100 * cos(t) a[2 * i + 1] = 120 + 100 * sin(t) end\n"
    "local function deep(n) if n == 0 then polyfill(a, 7) return end deep(n - 1) end\n"
    "function _draw() if frame() == 3 then deep(30) end end\n";
static void test_poly_max(void) {
    static int32_t p[2 * POLY_N];
    static uint8_t bytes[8 * POLY_N], ref[T_PHYS_BYTES];
    for (int i = 0; i < POLY_N; i++) {
        const double t = (double)i / TC_POLY_MAX * 6.283185307179586;
        p[2 * i] = 200 + (int)(100 * __builtin_cos(t)); p[2 * i + 1] = 120 + (int)(100 * __builtin_sin(t));
    }
    memcpy(bytes, p, sizeof bytes);
    plain(); tc_cls(0);
    tc_polyfill(p, TC_POLY_MAX);
    memcpy(ref, tc.fb, sizeof ref);
    CHECK(count_ink() > 20000);
    CHECK(ink_at(p[2 * (TC_POLY_MAX - 1)], p[2 * (TC_POLY_MAX - 1) + 1]));
    tc_cls(0);
    tc_polyfill(p, POLY_N);
    CHECK(!memcmp(ref, tc.fb, sizeof ref));
    tc_cls(0);
    p8_c_polyfill(bytes, 8 * TC_POLY_MAX);
    memcpy(ref, tc.fb, sizeof ref);
    tc_cls(0);
    p8_c_polyfill(bytes, 8 * POLY_N);
    CHECK(!memcmp(ref, tc.fb, sizeof ref));
    CHECK(count_ink() > 20000);
    tc_cls(0);
    p8_c_poly(bytes, 8 * POLY_N, 1);
    CHECK(count_ink() > 500);
    stack_paint();
    p8_c_polyfill(bytes, 8 * POLY_N);
    const size_t wasm_stack = stack_used();
    run(poly_lua);
    step(0, 3);
    CHECK(tc_run_error() == NULL);
    CHECK_EQ((int)slot(0), 1); CHECK_EQ((int)slot(1), 1);
    run(poly_deep_lua);
    step(0, 2);
    stack_paint();
    step(0, 3);
    CHECK(tc_run_error() == NULL);
    const size_t lua_stack = stack_used();
    printf("test_graphics: polyfill of %d vertices: %zu bytes of stack from a WASM buffer, %zu in a frame that calls it 30 Lua calls deep\n", POLY_N, wasm_stack, lua_stack);
    CHECK(wasm_stack < 8 * 1024);                                                     /* Stack limits for a 16 KB task on a board without PSRAM. */
    CHECK(lua_stack < 12 * 1024);
}

static void test_pack(void) {
    static uint8_t out[2 * 13 * 24 + 1];
    for (int n = 0; n < 20000; n++) {
        const int sw = 1 + rnd(70), sh = 1 + rnd(16), x = rnd(100) - 25, y = rnd(26) - 6, w = 1 + rnd(100), h = 1 + rnd(24), rb = (w + 7) / 8;
        uint8_t src[2 * 9 * 16];
        for (size_t i = 0; i < sizeof src; i++) src[i] = (uint8_t)rnd(256);
        CHECK_EQ(tc_sheet_load(2, src, 2 * (size_t)((sw + 7) / 8) * (size_t)sh, sw, sh, 1, 1), SHEET_OK);
        memset(out, 0xA5, sizeof out);
        const size_t len = tc_sheet_pack(out, x, y, w, h), plane = (size_t)rb * (size_t)h;
        int bad = len != 2 * plane || out[len] != 0xA5;
        for (int r = 0; r < h; r++)
            for (int c = 0; c < 8 * rb; c++) {
                const int v = c < w ? tc_sheet_get(x + c, y + r) : SHEET_CLEAR, sh7 = 7 - (c & 7);
                const size_t o = (size_t)r * (size_t)rb + (size_t)(c >> 3);
                bad |= (out[o] >> sh7 & 1) != (v == SHEET_INK) || (out[plane + o] >> sh7 & 1) != (v != SHEET_CLEAR);
            }
        if (bad) { CHECK(0); printf("  sheetpack(%d, %d, %d, %d) of a %dx%d sheet\n", x, y, w, h, sw, sh); return; }
    }
    static uint8_t whole[2 * 50 * 240];
    CHECK_EQ(tc_sheet_create(2, 400, 240, 8, 8), SHEET_OK);
    static const struct { int x, w, h; uint32_t us; } BOARD[] = { { 0, 400, 240, 2804 }, { 3, 389, 240, 6910 }, { 0, 16, 16, 25 }, { 3, 16, 16, 33 } };
    for (size_t i = 0; i < sizeof BOARD / sizeof BOARD[0]; i++) {
        const uint32_t before = tc_chip_acc.pixels;
        tc_sheet_pack(whole, BOARD[i].x, 0, BOARD[i].w, BOARD[i].h);
        const uint32_t us = (tc_chip_acc.pixels - before) / 250;
        CHECK(us * 100 >= BOARD[i].us * 95 && us * 100 <= BOARD[i].us * 115);
    }
    tc_sheet_select(0);
}

void test_graphics(void) {
    test_lua_checks();
    test_rspr_is_blit();
    test_xor_twice();
    test_polygons();
    test_poly_max();
    test_pack();
    test_mapmove();
    test_cost();
    test_target_and_state();
    test_menu_is_plain();
    test_timers();
}
