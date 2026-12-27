#include <math.h>
#include <stdlib.h>
#include "run_host.h"
#include "algo.h"
#include "algo_cost.h"

static const char *program;
static void run_program(void) { run(program); step(0, 3); }

static void test_lua_checks(void) {
    uint32_t len;
    program = (const char *)slurp("tests/algo_checks_geom.lua", &len);
    capture(run_program);
    if (tc_run_error() || strstr(console, "FAIL")) printf("%s%s\n", tc_run_error() ? tc_run_error() : "", console);
    CHECK(tc_run_error() == NULL);
    CHECK_EQ((int)slot(1), 1);
    printf("test_geom: %d checks of algo_checks_geom.lua passed\n", (int)slot(0));
    CHECK((int)slot(0) > 200);
}

static void test_redefinition(void) {
    static const char src[] =
        "function dist(a, b, c) return a + b + c end\n"
        "function round(x) return 42 end\n"
        "function rot(a) return a * 2 end\n"
        "function in_poly(p) return 'mine' end\n"
        "local frames = 0\n"
        "function _update() frames += 1 dset(0, dist(1, 2, 3)) dset(1, round(0.4)) dset(2, rot(21)) dset(3, in_poly() == 'mine' and 1 or 0) dset(4, hypot(3, 4)) dset(5, frames) end\n"
        "function _draw() cls() print(round(1), 0, 0) end\n";
    run(src);
    CHECK(tc_run_error() == NULL);
    step(0, 5);
    CHECK(tc_run_error() == NULL);
    CHECK_EQ((int)slot(0), 6); CHECK_EQ((int)slot(1), 42); CHECK_EQ((int)slot(2), 42); CHECK_EQ((int)slot(3), 1);
    CHECK_EQ((int)slot(4), 5);
    CHECK(slot(5) >= 5);
}

static float nan_f(void) { return nanf(""); }

static void test_c_edges(void) {
    float px, py, x, y, t;
    CHECK(!tc_rect_hit(nan_f(), 0, 5, 5, 0, 0, 5, 5, &px, &py) && px == 0 && py == 0);
    CHECK(!tc_rect_hit(0, 0, 5, 5, 0, nan_f(), 5, 5, &px, &py));
    CHECK(!tc_circ_hit(0, nan_f(), 5, 0, 0, 5, &px, &py) && px == 0 && py == 0);
    CHECK(!tc_circ_rect(nan_f(), 0, 5, 0, 0, 5, 5, &px, &py));
    CHECK(!tc_circ_rect(2, 2, nan_f(), 0, 0, 5, 5, &px, &py));
    CHECK(!tc_geom_seg_hit(0, 0, nan_f(), 1, 0, 1, 1, 0, &x, &y, &t) && t == 0);
    CHECK(!tc_poly_cross(nan_f(), 1, 0, 0, 5, 5) && !tc_poly_cross(1, nan_f(), 0, 0, 5, 5));
    CHECK(!tc_intercept(nan_f(), 0, 0, 0, 5, &t));
    tc_unit(nan_f(), 1, &x, &y);
    CHECK(x == 0 && y == 0);
    tc_unit(INFINITY, 1, &x, &y);
    CHECK(x == 0 && y == 0);
    srand(3);
    for (int i = 0; i < 20000; i++) {
        float a[4], b[4];
        for (int k = 0; k < 4; k++) { a[k] = (float)(rand() % 4000 - 2000) / 7.0f; b[k] = (float)(rand() % 4000 - 2000) / 7.0f; }
        a[2] = fabsf(a[2]) / 10 + 0.001f; a[3] = fabsf(a[3]) / 10 + 0.001f; b[2] = fabsf(b[2]) / 10 + 0.001f; b[3] = fabsf(b[3]) / 10 + 0.001f;
        if (!tc_rect_hit(a[0], a[1], a[2], a[3], b[0], b[1], b[2], b[3], &px, &py)) continue;
        float ax = a[0] + px, ay = a[1] + py;
        CHECK(!(ax < b[0] + b[2] && b[0] < ax + a[2] && ay < b[1] + b[3] && b[1] < ay + a[3]));
    }
}

static uint64_t units_of(void (*f)(void)) {
    uint32_t before = tc_algo_work;
    f();
    return tc_algo_work - before;
}

static float r1, r2, r3;
static void c_rot(void) { tc_rot(1, 2, 0.1f, &r1, &r2); }
static void c_polar(void) { tc_polar(1, 0.1f, &r1, &r2); }
static void c_hypot(void) { r1 = tc_hypot(3, 4); }
static void c_dist2(void) { r1 = tc_dist2(0, 0, 3, 4); }
static void c_unit(void) { tc_unit(3, 4, &r1, &r2); }
static void c_approach(void) { r1 = tc_approach(1, 5, 2); }
static void c_round(void) { r1 = tc_round(2.5f, 1); }
static void c_intercept(void) { tc_intercept(10, 0, 0, 0, 5, &r1); }
static void c_rect_hit(void) { tc_rect_hit(0, 0, 5, 5, 3, 3, 5, 5, &r1, &r2); }
static void c_rect_miss(void) { tc_rect_hit(0, 0, 5, 5, 30, 30, 5, 5, &r1, &r2); }
static void c_circ_hit(void) { tc_circ_hit(0, 0, 5, 4, 3, 5, &r1, &r2); }
static void c_circ_miss(void) { tc_circ_hit(0, 0, 1, 40, 30, 1, &r1, &r2); }
static void c_circ_rect(void) { tc_circ_rect(-3, -4, 6, 0, 0, 10, 10, &r1, &r2); }
static void c_seg_hit(void) { tc_geom_seg_hit(0, 0, 10, 10, 0, 10, 10, 0, &r1, &r2, &r3); }
static void c_in_poly_4(void) { tc_in_poly_charge(4); }
static void c_in_poly_40(void) { tc_in_poly_charge(40); }

static void test_cost_units(void) {
    CHECK_EQ(units_of(c_rot), TC_ALGO_GEOM_CALL + 2 * TC_LIB_SIN);
    CHECK_EQ(units_of(c_polar), TC_ALGO_GEOM_CALL + 2 * TC_LIB_SIN);
    CHECK_EQ(units_of(c_hypot), TC_ALGO_GEOM_CALL + TC_ALGO_SQRT_UNITS);
    CHECK_EQ(units_of(c_dist2), TC_ALGO_GEOM_CALL);
    CHECK_EQ(units_of(c_unit), TC_ALGO_GEOM_CALL + TC_ALGO_SQRT_UNITS);
    CHECK_EQ(units_of(c_approach), TC_ALGO_GEOM_CALL);
    CHECK_EQ(units_of(c_round), TC_ALGO_GEOM_CALL);
    CHECK_EQ(units_of(c_intercept), TC_ALGO_GEOM_CALL + TC_ALGO_SQRT_UNITS);
    CHECK_EQ(units_of(c_rect_hit), TC_ALGO_GEOM_TEST);
    CHECK_EQ(units_of(c_rect_miss), TC_ALGO_GEOM_TEST);
    CHECK_EQ(units_of(c_circ_hit), TC_ALGO_GEOM_TEST + TC_ALGO_SQRT_UNITS);
    CHECK_EQ(units_of(c_circ_miss), TC_ALGO_GEOM_TEST);
    CHECK_EQ(units_of(c_circ_rect), TC_ALGO_GEOM_TEST + TC_ALGO_SQRT_UNITS);
    CHECK_EQ(units_of(c_seg_hit), TC_ALGO_GEOM_TEST + TC_ALGO_SQRT_UNITS);
    uint64_t a = units_of(c_in_poly_4), b = units_of(c_in_poly_40);
    CHECK_EQ(a, TC_ALGO_GEOM_TEST + 4 * TC_ALGO_GEOM_EDGE);
    CHECK_EQ(b - a, 36 * TC_ALGO_GEOM_EDGE);
}

static uint32_t frame_cost_us(const char *call, int count) {
    char src[400];
    snprintf(src, sizeof src, "local pts = {0, 0, 10, 0, 10, 10, 0, 10} function _update() for i = 1, %d do %s end end function _draw() end\n", count, call);
    run(src);
    CHECK(tc_run_error() == NULL);
    step(0, 3);
    return tc_chip_frame_cost().total_us;
}

static void test_cost_model(void) {
    static const char *const calls[] = {"dist(0, 0, 3, 4)", "rot(1, 2, 0.1)", "rect_hit(0, 0, 5, 5, 3, 3, 5, 5)", "circ_hit(0, 0, 5, 4, 3, 5)", "in_poly(pts, 5, 5)", "intercept(10, 0, 0, 0, 5)"};
    for (unsigned k = 0; k < sizeof calls / sizeof *calls; k++) {
        uint32_t a = frame_cost_us(calls[k], 50), b = frame_cost_us(calls[k], 100), c = frame_cost_us("", 100);
        printf("geom cost: %-36s 50 calls %5u us   100 calls %5u us   an empty loop of 100: %u us\n", calls[k], a, b, c);
        CHECK(b > a);
        CHECK(b > c);
    }
}

void test_geom(void) {
    test_lua_checks();
    test_redefinition();
    test_c_edges();
    test_cost_units();
    test_cost_model();
}
