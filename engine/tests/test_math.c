#include <math.h>
#include <stdlib.h>
#include "run_host.h"
#include "algo.h"
#include "algo_cost.h"

static uint32_t rng_state = 99;
static uint32_t rnd_u(uint32_t n) { rng_state = rng_state * 1664525u + 1013904223u; return (rng_state >> 8) % n; }

static void test_neighbors_core(void) {
    enum { W = 11, H = 8, N = W * H };
    uint8_t src[N], dst[N];
    for (int round = 0; round < 40; round++) {
        for (int i = 0; i < N; i++) src[i] = (uint8_t)(rnd_u(3) == 0 ? rnd_u(3) : 0);
        const int r = 1 + (int)rnd_u(3), diag = (int)rnd_u(2), have_v = (int)rnd_u(2);
        const tc_cell v = {(int32_t)rnd_u(3), 0};
        tc_view s = {src, N, TC_AK_U8}, d = {dst, N, TC_AK_U8};
        CHECK_EQ(tc_neighbors(&d, &s, W, r, have_v ? &v : NULL, diag), N);
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                int want = 0;
                for (int yy = y - r; yy <= y + r; yy++)
                    for (int xx = x - r; xx <= x + r; xx++) {
                        if (xx < 0 || xx >= W || yy < 0 || yy >= H || (xx == x && yy == y) || (!diag && xx != x && yy != y)) continue;
                        const int c = src[yy * W + xx];
                        want += have_v ? c == v.i : c != 0;
                    }
                CHECK_EQ((int)dst[y * W + x], want);
            }
    }
    tc_view a = {src, N, TC_AK_U8}, b = {src + 10, N - 10, TC_AK_U8};
    CHECK_EQ(tc_neighbors(&a, &b, W, 1, NULL, 1), -1);
    CHECK_EQ(tc_neighbors(&a, &a, W, 1, NULL, 1), -1);
}

static void test_sample_core(void) {
    const float g[6] = {0, 10, 20, 30, 40, 50};
    const tc_view v = {(uint8_t *)g, 6, TC_AK_F32};
    const float nan = nanf("");
    CHECK(tc_sample(&v, 3, nan, 0.5f, TC_SAMPLE_BILINEAR, 0) == 0.0f);
    CHECK(tc_sample(&v, 3, 0.5f, nan, TC_SAMPLE_NEAREST, 0) == 0.0f);
    CHECK(tc_sample(&v, 3, INFINITY, -INFINITY, TC_SAMPLE_BILINEAR, 0) == 20.0f);
    CHECK(tc_sample(&v, 3, 1e30f, 0.5f, TC_SAMPLE_BILINEAR, TC_SAMPLE_WRAP_X) >= 0.0f);
    CHECK(tc_sample(&v, 0, 1, 1, 0, 0) == 0.0f);
    CHECK(tc_sample(&v, 7, 1, 1, 0, 0) == 0.0f);
}

static void test_op_core(void) {
    float a[5] = {-4, 0, 9, 2.5f, 100}, b[5] = {2, 2, 2, 2, 2};
    tc_span sa = {{(uint8_t *)a, 5, TC_AK_F32}, 0, 5, 1}, sb = {{(uint8_t *)b, 5, TC_AK_F32}, 0, 5, 1};
    tc_bulk_op(sa, TC_OP_DIV, &sb, 0);
    CHECK(a[0] == -2 && a[2] == 4.5f && a[4] == 50);
    tc_bulk_op(sa, TC_OP_MAX, NULL, 3);
    CHECK(a[0] == 3 && a[2] == 4.5f);
    CHECK_EQ(tc_op_by_name("atan2"), TC_OP_ATAN2);
    CHECK_EQ(tc_op_by_name("sqrt"), TC_OP_SQRT);
    CHECK_EQ(tc_op_by_name("tan"), -1);
    CHECK_EQ(tc_op_by_name(""), -1);
    CHECK(tc_op_binary(TC_OP_MIN) && !tc_op_binary(TC_OP_COS));
}

static long call_units(const char *setup, const char *call) {
    char src[900];
    snprintf(src, sizeof src, "%s\nfunction _update() %s end function _draw() end", setup, call);
    run(src);
    CHECK(tc_run_error() == NULL);
    step(0, 3);
    return (long)tc_chip_frame_counts().pixels;
}

static void test_cost(void) {
    static const struct { int w, h; } grids[2] = {{20, 10}, {40, 20}};
    for (int s = 0; s < 2; s++) {
        char setup[300];
        const int w = grids[s].w, h = grids[s].h;
        snprintf(setup, sizeof setup, "local W, H = %d, %d local g, d = array(W * H, 'u8'), array(W * H, 'u8')", w, h);
        const long base = call_units(setup, "");
        CHECK_EQ(call_units(setup, "d:neighbors(g, W)") - base, TC_ALGO_NEIGHBORS_CALL + (long)w * h * (TC_ALGO_NEIGHBORS_CELL + 8 * TC_ALGO_NEIGHBORS_PROBE));
        CHECK_EQ(call_units(setup, "d:neighbors(g, W, 2, nil, false)") - base, TC_ALGO_NEIGHBORS_CALL + (long)w * h * (TC_ALGO_NEIGHBORS_CELL + 8 * TC_ALGO_NEIGHBORS_PROBE));
        CHECK_EQ(call_units(setup, "d:neighbors(g, W, 2)") - base, TC_ALGO_NEIGHBORS_CALL + (long)w * h * (TC_ALGO_NEIGHBORS_CELL + 24 * TC_ALGO_NEIGHBORS_PROBE));
    }
    static const int sizes[2] = {50, 200};
    static const struct { const char *name, *call; long per; } ops[7] = {
        {"abs", "a:op('abs')", TC_ALGO_OP_ABS_UNITS}, {"floor", "a:op('floor')", TC_ALGO_OP_FLOOR_UNITS}, {"min", "a:op('min', b)", TC_ALGO_OP_MINMAX_UNITS}, {"sqrt", "a:op('sqrt')", TC_ALGO_SQRT_UNITS}, {"div", "a:op('div', b)", TC_ALGO_OP_DIV_UNITS}, {"sin", "a:op('sin')", TC_ALGO_OP_SIN_UNITS}, {"atan2", "a:op('atan2', 2)", TC_ALGO_OP_ATAN2_UNITS}};
    for (int f = 0; f < 7; f++) {
        for (int s = 0; s < 2; s++) {
            char setup[200];
            snprintf(setup, sizeof setup, "local N = %d local a, b = array(N, 'f32'), array(N, 'f32')", sizes[s]);
            CHECK_EQ(call_units(setup, ops[f].call) - call_units(setup, ""), TC_ALGO_BULK_CALL + (long)sizes[s] * (TC_ALGO_BULK_UNITS + ops[f].per));
        }
    }
    CHECK_EQ(call_units("local a = array(100, 'i16')", "a:op('abs')") - call_units("local a = array(100, 'i16')", ""), TC_ALGO_BULK_CALL + 100L * (TC_ALGO_BULK_UNITS + TC_ALGO_OP_ABS_UNITS + TC_ALGO_BULK_INT_EXTRA));
    for (int s = 0; s < 2; s++) {
        char setup[300];
        snprintf(setup, sizeof setup, "local N = %d local g, xs, ys, out = array(64, 'f32'), array(N, 'f32'), array(N, 'f32'), array(N, 'f32')", sizes[s]);
        CHECK_EQ(call_units(setup, "sample(g, 8, xs, ys, out)") - call_units(setup, ""), TC_ALGO_SAMPLE_CALL + (long)sizes[s] * TC_ALGO_SAMPLE_UNITS);
        CHECK_EQ(call_units(setup, "for i = 1, N do sample(g, 8, 2, 3) end") - call_units(setup, ""), (long)sizes[s] * TC_ALGO_SAMPLE_UNITS);
    }
    printf("array op cost: a:op abs/sqrt/sin %d/%d/%d units an element, sample %d units a point, neighbors r=1 %d units a cell\n", TC_ALGO_BULK_UNITS, TC_ALGO_BULK_UNITS + TC_ALGO_SQRT_UNITS,
           TC_ALGO_BULK_UNITS + TC_ALGO_OP_SIN_UNITS, TC_ALGO_SAMPLE_UNITS, TC_ALGO_NEIGHBORS_CELL + 8 * TC_ALGO_NEIGHBORS_PROBE);
}

static void test_lua(void) {
    uint32_t n;
    const char *src = (const char *)slurp("tests/math_checks.lua", &n);
    run(src);
    if (tc_run_error()) printf("test_math: %s\n", tc_run_error());
    CHECK(tc_run_error() == NULL);
    step(0, 2);
    CHECK(tc_run_error() == NULL);
    CHECK_EQ((int)slot(1), 1);
    printf("test_math: %d checks of tests/math_checks.lua passed\n", (int)slot(0));
    CHECK((int)slot(0) > 250);
}

static void test_parity(void) {
    enum { CASES = 24 };
    uint32_t ln, wn;
    uint8_t *lua = slurp("tests/math_parity.lua", &ln), *wasm = slurp("build/math_prog.wasm", &wn);
    uint32_t got[2][CASES];
    for (int i = 0; i < 2; i++) {
        tc_set_program_id("");   /* Use the default save slot because the test host has a fixed number of slots. */
        CHECK_EQ(i ? tc_run_wasm(wasm, wn) : tc_run_lua((const char *)lua, ln), 0);
        if (tc_run_error()) printf("test_math: %s\n", tc_run_error());
        CHECK(tc_run_error() == NULL);
        CHECK_EQ(tc_save_get(0, (uint8_t *)got[i], sizeof got[i]), 0);
    }
    int zero = 0;
    for (int c = 0; c < CASES; c++) {
        if (got[0][c] != got[1][c]) printf("test_math: case %d: Lua %08x, WASM %08x\n", c, got[0][c], got[1][c]);
        CHECK_EQ(got[0][c], got[1][c]);
        zero += got[0][c] == 0;
    }
    CHECK_EQ(zero, 0);
    printf("test_math: %d parity cases, Lua = WASM bit for bit\n", CASES);
    free(lua);
    free(wasm);
}

void test_math(void) {
    test_neighbors_core();
    test_sample_core();
    test_op_core();
    test_cost();
    test_lua();
    test_parity();
}
