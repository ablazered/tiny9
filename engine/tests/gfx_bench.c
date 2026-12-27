/* Benchmark of the graphics primitives (ns per call and per pixel). Usage: sh tests/gfx_bench.sh */
#define _POSIX_C_SOURCE 200809L
#include "phys.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "tc.h"
#include "tc_state.h"
#include "blit.h"
#include "fx.h"
#include "gfx_cost.h"
#include "sheet.h"
#include "cols.h"
#include "grid_scene.h"
#include "terrain_scene.h"

int test_failures;
int gfx_bench_par_max;
int gfx_bench_only_cols;                     /* 1: column renderers and grid. 2: grid only. 3: low-flight view only. */
uint64_t tc_host_entropy(void) { return 0x5EED; }
void tc_host_save_load(uint8_t *buf, int len) { memset(buf, 0, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { (void)buf; (void)len; }

static double now_ns(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec * 1e9 + (double)t.tv_nsec; }

typedef void (*job)(int n);
static double run_ns(job f, int n, int reps) {
    double best = 1e30;
    for (int k = 0; k < 3; k++) { double t = now_ns(); for (int i = 0; i < reps; i++) f(n); t = (now_ns() - t) / reps; if (t < best) best = t; }
    return best;
}

static void j_rect(int n) { tc_rectfill(10, 10, n, n); }
static void j_tri(int n) { tc_trifill(10, 10, 10 + n, 10, 10, 10 + n); }
static void j_poly(int n) { const int32_t p[10] = {10, 10, 10 + n, 10, 10 + n, 10 + n, 10 + n / 2, 10 + n / 3, 10, 10 + n}; tc_polyfill(p, 5); }
static void j_tri_outline(int n) { tc_tri(10, 10, 10 + n, 10, 10, 10 + n); }
static void j_xor(int n) { tc_drawmode(TC_DRAW_XOR); tc_rectfill(10, 10, n, n); tc_drawmode(TC_DRAW_INK); }
static void j_dither(int n) { tc_dither(8); tc_rectfill(10, 10, n, n); tc_dither(16); }
static uint8_t pic[32 * 4];
static void j_blit(int n) { tc_sprite s = {32, 32, pic, NULL}; for (int i = 0; i < n; i++) tc_blit(&s, 20 + i, 20, TC_OPAQUE); }
static void j_blit_ring(int n) { tc_sprite_outline(1); j_blit(n); tc_sprite_outline(0); }
static void j_rspr_turned(int n) { tc_image im = {pic, NULL, 4, 0, 0, 32, 32}; tc_rspr(&im, 150, 120, 5000, 256 * n, 256 * n, TC_BLIT_SKIP_CLEAR, 1); }
static void j_rspr_flat(int n) { tc_image im = {pic, NULL, 4, 0, 0, 32, 32}; tc_rspr(&im, 150, 120, 0, 256 * n, 256 * n, TC_BLIT_SKIP_CLEAR, 1); }
static float recs[100 * TC_SPRLIST_FIELDS];
static void j_sprlist(int n) { tc_sheet_sprlist(recs, n); }
static void j_stretch(int n) { tc_sheet_sspr(0, 0, 32, 32, 20, 20, 32 * n, 32 * n, 0, 0); }
static void j_enlarge(int k) { int sw = k == 2 ? 200 : 128, sh = k == 2 ? 120 : 64; tc_sheet_select(1); tc_sheet_sspr(0, 0, sw, sh, 0, 0, sw * k, sh * k, 0, 0); tc_sheet_select(0); }
static const char TEXT[] = "The quick brown fox jumps over the lazy dog and then it jumps again and again until the box is full";
static void j_textbox(int n) { tc_textbox(TEXT, n, 0, 0, 120, 0, 1); }
static void j_text(int n) { char b[128]; memcpy(b, TEXT, (size_t)n); b[n] = 0; tc_text(b, 0, 0); }
static void j_outline(int n) { char b[128]; memcpy(b, TEXT, (size_t)n); b[n] = 0; tc_text_outline(b, 3, 3, 1, 1); }
static void j_grab(int n) { tc_sheet_grab(1, 0, 0, 0, 0, n, n); }
static void j_move(int n) { float o[4]; const float in[6] = {40, 40, 8, 8, 30, 30}; for (int i = 0; i < n; i++) tc_map_move(in, 0, -1, o); }
static float c_h[256 * 256] TC_BIG_BSS, c_cam[CAM_FIELDS];
static uint8_t c_mat[256 * 256] TC_BIG_BSS, c_gh[128 * 64], c_gm[128 * 64];
static uint16_t c_pats[12] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0, 0, 0, 0, 0x5A5A, 0xA5A5, 0x0F0F, 0xFFF0};
static void cam_fill(float yaw_s, float yaw_c, float tilt, float R, float camh) {
    memset(c_cam, 0, sizeof c_cam);
    c_cam[CAM_EX] = 128; c_cam[CAM_EZ] = 4; c_cam[CAM_CELL] = 10; c_cam[CAM_H] = camh; c_cam[CAM_YAW_S] = yaw_s; c_cam[CAM_YAW_C] = yaw_c;
    c_cam[CAM_TILT_S] = sinf(tilt); c_cam[CAM_TILT_C] = cosf(tilt); c_cam[CAM_FOCAL] = 220; c_cam[CAM_CX] = 200; c_cam[CAM_CY] = 120; c_cam[CAM_R] = R;
    c_cam[CAM_T0] = 10; c_cam[CAM_SUN_U] = 1; c_cam[CAM_CW] = 1; c_cam[CAM_NIGHT] = -1;
}
static scene g_scene;
static float g_cam[CAM_FIELDS];
static void j_grid(int n) {
    tc_grid g = grid_of(&g_scene);
    tc_cam c;
    const char *why;
    g_cam[CAM_RECURSE] = (float)n;
    tc_bytes raw = {(const uint8_t *)g_cam, sizeof g_cam};
    tc_cam_parse(&raw, &c, &why);
    tc_gridview(&g, &c, &why);
}
static scene m_scene;
static float m_cam[CAM_FIELDS];
static void j_grid_mixed(int n) {
    tc_grid g = grid_of(&m_scene);
    tc_cam c;
    const char *why;
    if (n == 0) g.portals.len = 0;
    m_cam[CAM_FLAGS] = n >= 2 ? (float)COL_EDGES : 0.0f;
    tc_bytes raw = {(const uint8_t *)m_cam, sizeof m_cam};
    tc_cam_parse(&raw, &c, &why);
    tc_gridview(&g, &c, &why);
}
static void j_terrain(int n) {
    const char *why;
    tc_cam c;
    tc_bytes raw = {(const uint8_t *)c_cam, sizeof c_cam};
    tc_terrain_in in = {{(const uint8_t *)c_h, sizeof c_h}, {c_mat, sizeof c_mat}, {(const uint8_t *)c_pats, sizeof c_pats}, {NULL, 0}, 256, 0};
    c_cam[CAM_STEP] = 1900.0f / (float)n;
    tc_cam_parse(&raw, &c, &why);
    tc_terrain(&in, &c, &why);
}
static void j_terrain_adaptive(int n) {
    const char *why;
    tc_cam c;
    tc_bytes raw = {(const uint8_t *)c_cam, sizeof c_cam};
    tc_terrain_in in = {{(const uint8_t *)c_h, sizeof c_h}, {c_mat, sizeof c_mat}, {(const uint8_t *)c_pats, sizeof c_pats}, {NULL, 0}, 256, 0};
    (void)n;
    c_cam[CAM_FLAGS] = getenv("BF") ? (float)atoi(getenv("BF")) : 0;
    c_cam[CAM_STEP] = 0.25f; c_cam[CAM_REL] = 0.02f; c_cam[CAM_YSTEP] = 1.0f; c_cam[CAM_TMAX] = 0;
    tc_cam_parse(&raw, &c, &why);
    tc_terrain(&in, &c, &why);
}
static void j_terrain_low(int n) { (void)n; ts_draw(); }
static void j_span(int n) { tc_col_span(10, 0, n, 0x5A5A, 16); }
static void j_planet(int n) {
    const char *why;
    tc_cam c;
    tc_bytes raw = {(const uint8_t *)c_cam, sizeof c_cam};
    tc_planet_in in = {{c_gh, sizeof c_gh}, {c_gm, sizeof c_gm}, {(const uint8_t *)c_pats, sizeof c_pats}};
    tc_cls(0);
    c_cam[CAM_BLOCK] = (float)n;
    tc_cam_parse(&raw, &c, &why);
    tc_planet(&in, &c, &why);
}
static void j_ticks(int n) { for (int i = 0; i < n; i++) tc_timer_tick(); }

static void frame_hash(const char *name, job f, int n) {
    if (!gfx_bench_par_max) return;
    uint32_t h = 2166136261u, units = tc_chip_acc.pixels;
    tc_cls(0); f(n);
    tc_chip_acc.pixels = units;                              /* The following output lines read the pixel count of the previous call. */
    for (int i = 0; i < tc.stride * tc.h; i++) h = (h ^ tc.fb[i]) * 16777619u;
    printf("FRAMEHASH\t%s\t%08x\n", name, (unsigned)h);
}

static uint32_t fb_hash(void) { uint32_t h = 2166136261u; for (int i = 0; i < tc.stride * tc.h; i++) h = (h ^ tc.fb[i]) * 16777619u; return h; }
static int chosen(job f, float *knob, int top, int by_arg, int fixed_arg) {
    tc_cls(0); *knob = 0.0f; f(by_arg ? 0 : fixed_arg); uint32_t a = fb_hash();
    for (int n = 1; n <= top; n++) { tc_cls(0); *knob = (float)n; f(by_arg ? n : fixed_arg); if (fb_hash() == a) { *knob = 0.0f; return n; } }
    *knob = 0.0f;
    return -1;
}

static long written(job f, int n) { tc_cls(0); f(n); long c = 0; for (int i = 0; i < tc.stride * tc.h; i++) c += __builtin_popcount(tc.fb[i]); return c; }

static void row(const char *name, job f, int small, int big, int reps, double unit) {
    long xs = written(f, small), xb = written(f, big);
    double a = run_ns(f, small, reps), b = run_ns(f, big, reps / 200 > 0 ? reps / 200 : 1);
    double per = (b - a) / (double)(xb - xs), over = a - per * (double)xs;
    if (over < 0) over = 0;
    printf("%-34s per call %7.0f ns = %5.1f units, per pixel written %5.2f ns = %4.2f units (n=%d,%d; pixels %ld,%ld)\n", name, over, over / unit, per, per / unit, small, big, xs, xb);
}

static void row_visited(const char *name, job f, int small, int big, int reps, double unit, uint32_t call, uint32_t per_box) {
    tc_chip_acc.pixels = 0; f(small); double xs = (double)(tc_chip_acc.pixels - call) / per_box;
    tc_chip_acc.pixels = 0; f(big); double xb = (double)(tc_chip_acc.pixels - call) / per_box;
    double a = run_ns(f, small, reps), b = run_ns(f, big, reps / 200 > 0 ? reps / 200 : 1);
    double per = (b - a) / (xb - xs), over = a - per * xs;
    if (over < 0) over = 0;
    printf("%-34s per call %7.0f ns = %5.1f units, per box pixel %5.2f ns = %4.2f units (n=%d,%d; box %.0f,%.0f)\n", name, over, over / unit, per, per / unit, small, big, xs, xb);
}

int main(void) {
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (gfx_bench_par_max) tc_par_set_max(gfx_bench_par_max);
    tc_set_scale(1);
    tc_color(1);
    for (int i = 0; i < 128; i++) pic[i] = (uint8_t)(i * 37 + 11);
    tc_sheet_create(1, 400, 240, 8, 8);
    tc_sheet_create(0, 64, 64, 8, 8);
    tc_sheet_select(0);
    for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) tc_sheet_set(x, y, (x * 7 + y * 3) % 5 ? 7 : 0);
    tc_map_size(40, 30);
    for (int i = 0; i < 1200; i++) tc_map_set(i % 40, i / 40, i % 7 == 0 ? 1 : 0);
    tc_sheet_set_flags(1, 1);
    double a = run_ns(j_rect, 3, 100000), b = run_ns(j_rect, 200, 500);
    double unit = (b - a) / (double)(200 * 200 - 3 * 3);
    printf("unit: rectfill %.3f ns per pixel here, %.0f ns per call\n", unit, a - unit * 9);
    if (gfx_bench_only_cols == 2) goto gridrows;
    if (gfx_bench_only_cols == 3) goto lowflight;
    if (gfx_bench_only_cols) goto columns;
    row("rectfill (reference)", j_rect, 3, 200, 100000, unit);
    row("trifill (right triangle)", j_tri, 3, 200, 100000, unit);
    row("polyfill (concave pentagon)", j_poly, 6, 200, 50000, unit);
    row("tri (outline, 2 diagonal edges)", j_tri_outline, 3, 200, 50000, unit);
    row("rectfill in xor mode", j_xor, 3, 200, 100000, unit);
    row("rectfill with dither(0.5)", j_dither, 3, 200, 100000, unit);
    row_visited("rspr 32x32 at angle 0", j_rspr_flat, 1, 4, 20000, unit, TC_COST_RSPR_CALL, 1 + TC_COST_RSPR_PIXEL);
    row_visited("rspr 32x32 turned", j_rspr_turned, 1, 4, 20000, unit, TC_COST_RSPR_CALL, 1 + TC_COST_RSPR_PIXEL);
    row("sspr stretch 32x32 -> n times", j_stretch, 1, 4, 20000, unit);
    for (int k = 2; k <= 3; k++) {
        double fast = run_ns(j_enlarge, k, 300); tc_sheet_sspr_general = 1; double general = run_ns(j_enlarge, k, 100); tc_sheet_sspr_general = 0;
        tc_chip_acc.pixels = 0; j_enlarge(k); uint32_t u_fast = tc_chip_acc.pixels; tc_sheet_sspr_general = 1; tc_chip_acc.pixels = 0; j_enlarge(k); uint32_t u_general = tc_chip_acc.pixels; tc_sheet_sspr_general = 0;
        printf("sspr enlarge x%d (%s)           byte-wise %8.0f ns, general %8.0f ns = %.1f times faster; model %u units against %u = %.1f times\n", k, k == 2 ? "200x120" : "128x64", fast, general, general / fast, u_fast, u_general, (double)u_general / u_fast);
    }
    for (int i = 0; i < 100; i++) { float *r = recs + i * TC_SPRLIST_FIELDS; r[0] = -1; r[4] = r[5] = r[8] = r[9] = 1; r[6] = (float)(i % 50 * 6); r[7] = (float)(i / 50 * 6); }
    { double s1 = run_ns(j_sprlist, 1, 200000), s100 = run_ns(j_sprlist, 100, 3000), per = (s100 - s1) / 99;
      printf("%-34s per record %5.0f ns = %4.1f units with 1 pixel each (call %0.f ns)\n", "sprlist (1x1 records)", per, per / unit, s1 - per); }
    { double b0 = run_ns(j_blit, 32, 500), b1 = run_ns(j_blit_ring, 32, 500); tc_chip_acc.pixels = 0; j_blit(32); uint32_t u0 = tc_chip_acc.pixels; tc_chip_acc.pixels = 0; j_blit_ring(32);
      printf("%-34s %8.0f ns for 32 blits of 32x32 opaque; with sprite_outline %.0f ns = %.2f times, counted %u units against %u = %.2f times\n", "blit (reference)", b0, b1, b1 / b0, tc_chip_acc.pixels, u0, (double)tc_chip_acc.pixels / u0); }
    double t_text = run_ns(j_text, 100, 5000), t_box = run_ns(j_textbox, 100, 5000), t_out = run_ns(j_outline, 100, 1000);
    printf("%-34s text 100 chars %.0f ns, textbox 100 chars %.0f ns (extra %.0f ns = %.1f units, %.2f units per char), text_outline %.1f times text\n", "text and textbox", t_text, t_box, t_box - t_text, (t_box - t_text) / unit, (t_box - t_text) / unit / 100, t_out / t_text);
    { double s = run_ns(j_grab, 8, 20000), l = run_ns(j_grab, 240, 200), per = (l - s) / (240.0 * 240 - 64);
      printf("%-34s per call %7.0f ns = %5.1f units, per pixel copied %5.3f ns = %4.3f units\n", "grab (n x n of the screen)", s - per * 64, (s - per * 64) / unit, per, per / unit); }
    printf("%-34s %.0f ns per call that looks at about 8 cells (per cell %.1f units)\n", "mapmove", run_ns(j_move, 1, 50000), run_ns(j_move, 1, 50000) / unit / 8);
    for (int i = 0; i < 32; i++) tc_timer_start(1000000, 1);
    printf("%-34s %.0f ns for a tick of 32 timers = %.2f units per live timer\n", "timers", run_ns(j_ticks, 1, 500000), run_ns(j_ticks, 1, 500000) / unit / 32);
columns:
    {
        for (int i = 0; i < 256 * 256; i++) { c_h[i] = 20.0f * sinf((float)(i % 256) * 0.07f) * cosf((float)(i / 256) * 0.06f); c_mat[i] = (uint8_t)(1 + ((i % 256 + i / 256) % 3)); }
        for (int i = 0; i < 128 * 64; i++) { c_gh[i] = (uint8_t)(i * 7); c_gm[i] = (uint8_t)(1 + (i % 3)); }
        cam_fill(0.0f, 1.0f, 0.14f, 600000.0f, 150.0f);
        tc_chip_acc.pixels = 0; tc_cls(0); j_span(200);
        double s1 = run_ns(j_span, 8, 2000000), s2 = run_ns(j_span, 200, 200000), pp = (s2 - s1) / 192;
        printf("%-34s per call %.0f ns, per pixel of a vertical run %.2f ns = %.2f units\n", "terrain: span of a column", s1 - 8 * pp, pp, pp / unit);
        c_cam[CAM_YSTEP] = 0;
        double t64 = run_ns(j_terrain, 64, 40), t128 = run_ns(j_terrain, 128, 40), per_sample = (t128 - t64) / (400.0 * 64);
        tc_chip_acc.pixels = 0; j_terrain(64);
        frame_hash("terrain 400x64", j_terrain, 64);
        printf("%-34s 400 columns x 64 samples %.0f us, x 128 %.0f us: %.1f ns per sample = %.1f units; the rest of a 64-sample frame %.0f us (%u pixel units counted: %.2f ns each)\n",
               "terrain", t64 / 1000, t128 / 1000, per_sample, per_sample / unit, (t64 - 400.0 * 64 * per_sample) / 1000, tc_chip_acc.pixels, (t64 - 400.0 * 64 * per_sample) / tc_chip_acc.pixels);
        for (int cw = 2; cw <= 4; cw *= 2) {
            c_cam[CAM_CW] = (float)cw;
            double t = run_ns(j_terrain, 64, 20);
            printf("%-34s 400 columns x 64 samples at cw %d: %.0f us\n", "terrain", cw, t / 1000);
        }
        c_cam[CAM_CW] = 0.0f; c_cam[CAM_TMAX] = 2000.0f;
        { for (int i = 0; i < 3; i++) j_terrain(64);
          int cw = chosen(j_terrain, &c_cam[CAM_CW], 8, 0, 64);
          double t = run_ns(j_terrain, 64, 20); tc_chip_acc.pixels = 0; tc_cls(0); j_terrain(64);
          printf("%-34s 400 columns x 64 samples, width chosen by the call: cw %d, %.0f us, %u pixel units = %.1f ms of the model (budget %d us)\n", "terrain auto", cw, t / 1000, tc_chip_acc.pixels, tc_chip_acc.pixels * (double)tc_chip_coeff_ns(TC_CHIP_PIXEL) / 1e6, (int)TC_TERRAIN_BUDGET_US); }
        c_cam[CAM_CW] = 1.0f; c_cam[CAM_TMAX] = 0.0f;
        { double ta = run_ns(j_terrain_adaptive, 0, 20); tc_chip_acc.pixels = 0; j_terrain_adaptive(0);
          printf("%-34s 400 columns, a sample a row (ystep 1): %.0f us, %u pixel units counted = %.0f us at 5 ns\n", "terrain adaptive", ta / 1000, tc_chip_acc.pixels, tc_chip_acc.pixels * unit / 1000); }
        lowflight:
        for (int cw = 8; cw >= 2; cw /= 2) {
            ts_build(6.0f, 74.0f, 8.0f, 0.16f, (float)cw);
            double t = run_ns(j_terrain_low, 0, 20);
            tc_chip_acc.pixels = 0; tc_cls(0); j_terrain_low(0);
            printf("%-34s cw %d: %.0f us, %u pixel units counted = %.0f us of the model\n", "terrain low flight", cw, t / 1000, tc_chip_acc.pixels, tc_chip_acc.pixels * (double)tc_chip_coeff_ns(TC_CHIP_PIXEL) / 1000);
            frame_hash(cw == 4 ? "terrain low flight cw 4" : cw == 8 ? "terrain low flight cw 8" : "terrain low flight cw 2", j_terrain_low, 0);
        }
        if (gfx_bench_only_cols == 3) return 0;
        for (int i = 0; i < 128 * 64; i++) c_gm[i] = (uint8_t)(1 + (i / 5) % 3);
        cam_fill(0.0f, 1.0f, 1.1f, 60000.0f, 3000.0f);
        c_cam[CAM_LAT] = 0.3f; c_cam[CAM_LON] = 0.5f; c_cam[CAM_HSCALE] = 5.0f; c_cam[CAM_GW] = 128; c_cam[CAM_GH] = 64;
        c_cam[CAM_SUN_E] = 0.3f; c_cam[CAM_SUN_U] = 0.9f;
        double p1 = run_ns(j_planet, 1, 20), p4 = run_ns(j_planet, 4, 100), p2 = run_ns(j_planet, 2, 50);
        tc_chip_acc.pixels = 0; j_planet(1);
        frame_hash("planet 1 px", j_planet, 1); frame_hash("planet 2 px", j_planet, 2);
        { for (int i = 0; i < 3; i++) j_planet(0);
          int b = chosen(j_planet, &c_cam[CAM_BLOCK], 8, 1, 0);
          double t = run_ns(j_planet, 0, 20); tc_chip_acc.pixels = 0; j_planet(0);
          printf("%-34s full 400x240 disc, block chosen by the call: %d px, %.0f us, %u pixel units = %.1f ms of the model (budget %d us)\n", "planet auto", b, t / 1000, tc_chip_acc.pixels, tc_chip_acc.pixels * (double)tc_chip_coeff_ns(TC_CHIP_PIXEL) / 1e6, (int)TC_PLANET_BUDGET_US); }
        printf("%-34s full 400x240 disc at 1 px %.0f us (%.1f ns a pixel, %u pixel units counted), at 2 px %.0f us, at 4 px %.0f us\n", "planet", p1 / 1000, p1 / 96000, tc_chip_acc.pixels, p2 / 1000, p4 / 1000);
    }
gridrows:
    {
        chamber(&g_scene);
        for (int z = 6; z <= 12; z++) { cell_set(&g_scene, 1, z, 0.0f, 0.0f); cell_set(&g_scene, 16, z, 0.0f, 0.0f); }
        for (int z = 7; z <= 9; z++) portal(&g_scene, 1, z, GRID_E, 16, z, GRID_W, 0);
        view_pose pose = {5.5f, 8.5f, 1.5f, -90.0f, 0.0f};
        cam_make(g_cam, &pose, 0);
        g_cam[CAM_NIGHT] = 0.0f;
        for (int r = 0; r <= 4; r += r < 2 ? 1 : 2) {
            double ns = run_ns(j_grid, r, 100);
            tc_chip_acc.pixels = 0; j_grid(r);
            { char nm[48]; snprintf(nm, sizeof nm, "gridview recursion %d", r); frame_hash(nm, j_grid, r); }
            printf("%-34s recursion %d: %.0f us native, %u pixel units counted = %.0f ns each, %.2f ms on the chip model (a unit = one rectfill pixel)\n", "gridview", r, ns / 1000, tc_chip_acc.pixels, ns / tc_chip_acc.pixels, (double)tc_chip_acc.pixels * (double)tc_chip_coeff_ns(TC_CHIP_PIXEL) / 1.0e6);
        }
        for (int cw = 2; cw <= 4; cw *= 2) for (int r = 0; r <= 1; r++) {
            g_cam[CAM_CW] = (float)cw;
            printf("%-34s recursion %d at cw %d: %.0f us\n", "gridview", r, cw, run_ns(j_grid, r, 50) / 1000);
        }
        g_cam[CAM_CW] = 1.0f;
        g_cam[CAM_FLAGS] = (float)COL_EDGES;
        { double ns = run_ns(j_grid, 0, 100); tc_chip_acc.pixels = 0; j_grid(0);
          printf("%-34s recursion 0 with edge lines: %.0f us native, %u pixel units counted\n", "gridview", ns / 1000, tc_chip_acc.pixels); }
        g_cam[CAM_FLAGS] = 0.0f;
        {
            static const float Z[2] = {13.5f, 14.8f};
            memset(&m_scene, 0, sizeof m_scene); chamber(&m_scene); room(&m_scene, 17, 17, 22, 22, 0.0f, 3.0f); mats_hash(&m_scene);
            portal(&m_scene, 8, 16, GRID_S, 19, 19, GRID_FLOOR, 0); portal_cell(&m_scene, 1.0f);
            for (int k = 0; k < 2; k++) {
                view_pose pm = {8.5f, Z[k], k ? 0.5f : 1.5f, 0.0f, 0.0f};
                cam_make(m_cam, &pm, 1);
                double base = run_ns(j_grid_mixed, 0, 40), pair = run_ns(j_grid_mixed, 1, 40), edges = run_ns(j_grid_mixed, 2, 40);
                tc_chip_acc.pixels = 0; j_grid_mixed(1);
                uint32_t units = tc_chip_acc.pixels;
                tc_cls(0); j_grid_mixed(0);
                static uint8_t ref[T_PHYS_BYTES];
                memcpy(ref, tc.fb, (size_t)tc.stride * (size_t)tc.h);
                tc_cls(0); j_grid_mixed(1);
                { char nm[48]; snprintf(nm, sizeof nm, "gridview wall-floor pair %d, edges", k); frame_hash(nm, j_grid_mixed, 2); }
                long region = 0;
                for (int y = 0; y < 240; y++) for (int x = 0; x < 400; x++) region += ((tc.fb[y * tc.stride + x / 8] ^ ref[y * tc.stride + x / 8]) >> (7 - x % 8)) & 1;
                printf("%-34s wall<->floor pair at %.1f m: %.0f us without the pair, %.0f us with it, %.0f us with edge lines too; the window of %.0f pixels (the picture differs in %ld of them) = %.0f ns each; %u units counted\n", "gridview", 16.0f - Z[k], base / 1000, pair / 1000, edges / 1000, (220.0f / (16.0f - Z[k])) * (220.0f / (16.0f - Z[k])), region, (pair - base) / ((220.0f / (16.0f - Z[k])) * (220.0f / (16.0f - Z[k]))), units);
            }
        }
        memset(&g_scene, 0, sizeof g_scene);
        room(&g_scene, 2, 6, 15, 9, 0.0f, 3.0f);
        mats_hash(&g_scene);
        for (int z = 6; z <= 9; z++) portal(&g_scene, 1, z, GRID_E, 16, z, GRID_W, 0);
        view_pose hall = {8.5f, 7.5f, 1.5f, -90.0f, 0.0f};
        cam_make(g_cam, &hall, 0);
        for (int r = 0; r <= 8; r += r < 2 ? 1 : r < 4 ? 2 : 4) {
            double ns = run_ns(j_grid, r, 100);
            tc_chip_acc.pixels = 0; j_grid(r);
            printf("%-34s hall of mirrors, recursion %d: %.0f us native, %u pixel units counted = %.0f ns each, %.2f ms on the chip model\n", "gridview", r, ns / 1000, tc_chip_acc.pixels, ns / tc_chip_acc.pixels, (double)tc_chip_acc.pixels * (double)tc_chip_coeff_ns(TC_CHIP_PIXEL) / 1.0e6);
        }
    }
    return 0;
}
