#include "run_host.h"
#include "algo_cost.h"

static long call_units(const char *setup, const char *call) {
    char src[900];
    snprintf(src, sizeof src, "%s\nfunction _update() %s end function _draw() end", setup, call);
    run(src);
    CHECK(tc_run_error() == NULL);
    step(0, 3);
    return (long)tc_chip_frame_counts().pixels;
}

static void test_rnd_cost(void) {
    static const int sizes[2] = {4, 40};
    for (int s = 0; s < 2; s++) {
        char setup[300];
        snprintf(setup, sizeof setup, "local N = %d local t, w = {}, {} for i = 1, N do t[i] = i w[i] = 1 end", sizes[s]);
        CHECK_EQ(call_units(setup, "rnd(t, w)") - call_units(setup, "rnd(t)"), TC_ALGO_RND_PICK_CALL + (long)sizes[s] * TC_ALGO_RND_PICK_ELEM);
        snprintf(setup, sizeof setup, "local N = %d local t, w = {}, array(N, 'f32') for i = 1, N do t[i] = i w[i - 1] = 1 end", sizes[s]);
        CHECK_EQ(call_units(setup, "rnd(t, w)") - call_units(setup, "rnd(t)"), TC_ALGO_RND_PICK_CALL + (long)sizes[s] * TC_ALGO_RND_PICK_ARRAY_ELEM);
    }
    CHECK_EQ(call_units("", "rnd_normal()") - call_units("", ""), TC_ALGO_RND_NORMAL);
    printf("rnd cost: rnd(t, weights) %d + %d units an element, rnd_normal %d units\n", TC_ALGO_RND_PICK_CALL, TC_ALGO_RND_PICK_ELEM, TC_ALGO_RND_NORMAL);
}

void test_rnd(void) {
    uint32_t n;
    const char *src = (const char *)slurp("tests/rnd_checks.lua", &n);
    run(src);
    if (tc_run_error()) printf("test_rnd: %s\n", tc_run_error());
    CHECK(tc_run_error() == NULL);
    step(0, 2);
    CHECK(tc_run_error() == NULL);
    CHECK_EQ((int)slot(1), 1);
    printf("test_rnd: %d checks of tests/rnd_checks.lua passed\n", (int)slot(0));
    CHECK((int)slot(0) > 30);
    test_rnd_cost();
}
