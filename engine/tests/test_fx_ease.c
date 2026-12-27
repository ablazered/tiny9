/* The easing functions are tested against the formulas of easings.net. */
#include <math.h>
#include "run_host.h"
#include "fx.h"

#define PI 3.14159265358979323846

/* The formulas are from easings.net, written out in double precision. */
static double out_bounce(double x) {
    const double n1 = 7.5625, d1 = 2.75;
    if (x < 1 / d1) return n1 * x * x;
    if (x < 2 / d1) { x -= 1.5 / d1; return n1 * x * x + 0.75; }
    if (x < 2.5 / d1) { x -= 2.25 / d1; return n1 * x * x + 0.9375; }
    x -= 2.625 / d1;
    return n1 * x * x + 0.984375;
}
typedef double (*curve)(double);
#define C(name, body) static double name(double x) { return body; }
C(in_sine, 1 - cos(x * PI / 2)) C(out_sine, sin(x * PI / 2)) C(io_sine, -(cos(PI * x) - 1) / 2)
C(in_quad, x * x) C(out_quad, 1 - (1 - x) * (1 - x)) C(io_quad, x < 0.5 ? 2 * x * x : 1 - pow(-2 * x + 2, 2) / 2)
C(in_cubic, x * x * x) C(out_cubic, 1 - pow(1 - x, 3)) C(io_cubic, x < 0.5 ? 4 * x * x * x : 1 - pow(-2 * x + 2, 3) / 2)
C(in_quart, x * x * x * x) C(out_quart, 1 - pow(1 - x, 4)) C(io_quart, x < 0.5 ? 8 * x * x * x * x : 1 - pow(-2 * x + 2, 4) / 2)
C(in_quint, x * x * x * x * x) C(out_quint, 1 - pow(1 - x, 5)) C(io_quint, x < 0.5 ? 16 * x * x * x * x * x : 1 - pow(-2 * x + 2, 5) / 2)
C(in_expo, x == 0 ? 0 : pow(2, 10 * x - 10)) C(out_expo, x == 1 ? 1 : 1 - pow(2, -10 * x))
C(io_expo, x == 0 ? 0 : x == 1 ? 1 : x < 0.5 ? pow(2, 20 * x - 10) / 2 : (2 - pow(2, -20 * x + 10)) / 2)
C(in_circ, 1 - sqrt(1 - pow(x, 2))) C(out_circ, sqrt(1 - pow(x - 1, 2)))
C(io_circ, x < 0.5 ? (1 - sqrt(1 - pow(2 * x, 2))) / 2 : (sqrt(1 - pow(-2 * x + 2, 2)) + 1) / 2)
#define C1 1.70158
#define C2 (C1 * 1.525)
#define C3 (C1 + 1)
C(in_back, C3 * x * x * x - C1 * x * x) C(out_back, 1 + C3 * pow(x - 1, 3) + C1 * pow(x - 1, 2))
C(io_back, x < 0.5 ? (pow(2 * x, 2) * ((C2 + 1) * 2 * x - C2)) / 2 : (pow(2 * x - 2, 2) * ((C2 + 1) * (x * 2 - 2) + C2) + 2) / 2)
C(in_elastic, x == 0 ? 0 : x == 1 ? 1 : -pow(2, 10 * x - 10) * sin((x * 10 - 10.75) * (2 * PI) / 3))
C(out_elastic, x == 0 ? 0 : x == 1 ? 1 : pow(2, -10 * x) * sin((x * 10 - 0.75) * (2 * PI) / 3) + 1)
C(io_elastic, x == 0 ? 0 : x == 1 ? 1 : x < 0.5 ? -(pow(2, 20 * x - 10) * sin((20 * x - 11.125) * (2 * PI) / 4.5)) / 2
                                                : (pow(2, -20 * x + 10) * sin((20 * x - 11.125) * (2 * PI) / 4.5)) / 2 + 1)
C(in_bounce, 1 - out_bounce(1 - x)) C(io_bounce, x < 0.5 ? (1 - out_bounce(1 - 2 * x)) / 2 : (1 + out_bounce(2 * x - 1)) / 2)

void test_fx_ease(void) {
    static const struct { const char *name; curve f; } T[] = {
        {"easeInSine", in_sine}, {"easeOutSine", out_sine}, {"easeInOutSine", io_sine},
        {"easeInQuad", in_quad}, {"easeOutQuad", out_quad}, {"easeInOutQuad", io_quad},
        {"easeInCubic", in_cubic}, {"easeOutCubic", out_cubic}, {"easeInOutCubic", io_cubic},
        {"easeInQuart", in_quart}, {"easeOutQuart", out_quart}, {"easeInOutQuart", io_quart},
        {"easeInQuint", in_quint}, {"easeOutQuint", out_quint}, {"easeInOutQuint", io_quint},
        {"easeInExpo", in_expo}, {"easeOutExpo", out_expo}, {"easeInOutExpo", io_expo},
        {"easeInCirc", in_circ}, {"easeOutCirc", out_circ}, {"easeInOutCirc", io_circ},
        {"easeInBack", in_back}, {"easeOutBack", out_back}, {"easeInOutBack", io_back},
        {"easeInElastic", in_elastic}, {"easeOutElastic", out_elastic}, {"easeInOutElastic", io_elastic},
        {"easeInBounce", in_bounce}, {"easeOutBounce", out_bounce}, {"easeInOutBounce", io_bounce},
    };
    for (size_t i = 0; i < sizeof T / sizeof T[0]; i++) {
        int id = tc_ease_id(T[i].name);
        CHECK(id > 0);
        for (int k = 1; k < 100; k++) {
            double x = k / 100.0, want = T[i].f(x), got = (double)tc_ease_at(id, (float)x);
            if (fabs(want - got) > 2e-6) { CHECK(fabs(want - got) <= 2e-6); printf("  %s(%.2f): %f vs %f\n", T[i].name, x, got, want); break; }
        }
        CHECK(tc_ease_at(id, 0) == 0.0f && tc_ease_at(id, 1) == 1.0f);
    }
    CHECK_EQ(tc_ease_id("linear"), 0);
    CHECK(fabs(tc_ease_at(0, 0.3f) - 0.3f) < 1e-6);
    CHECK_EQ(tc_ease_id("outQuad"), tc_ease_id("easeOutQuad"));
    CHECK_EQ(tc_ease_id("out_quad"), tc_ease_id("easeOutQuad"));
    CHECK_EQ(tc_ease_id("ease_out_quad"), tc_ease_id("easeOutQuad"));
    CHECK_EQ(tc_ease_id("OutQuad"), tc_ease_id("easeOutQuad"));
    CHECK_EQ(tc_ease_id("quadOut"), tc_ease_id("easeOutQuad"));
    CHECK_EQ(tc_ease_id("in_out_cubic"), tc_ease_id("easeInOutCubic"));
    CHECK_EQ(tc_ease_id("InOutCubic"), tc_ease_id("easeInOutCubic"));
    CHECK_EQ(tc_ease_id("inQuint"), tc_ease_id("easeInQuint"));
    CHECK_EQ(tc_ease_id("quad"), tc_ease_id("easeInOutQuad"));
    CHECK(tc_ease_id("outQuad") != tc_ease_id("inQuad"));
    CHECK_EQ(tc_ease_id("wobble"), -1);
    CHECK_EQ(tc_ease_id(""), -1);
    CHECK(tc_ease_at(tc_ease_id("outBack"), 0.7f) > 1.0f);
}
