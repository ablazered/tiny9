#include <limits.h>
#include <time.h>
#include "test.h"

static void fresh(void) { tc_set_scale(1); tc_color(1); tc_fillp(0); tc_fillp_opaque(0); tc_cls(0); }

static int row_ink(int y) { int n = 0; for (int x = 0; x < tc_width(); x++) n += tc_pget(x, y); return n; }

void test_extreme(void) {
    clock_t t0 = clock();
    int w = tc_width();
    fresh();
    tc_line(-1000000000, 0, 1000000000, 5);
    CHECK(row_ink(2) + row_ink(3) >= w - 2);
    CHECK(count_ink() <= w + 6);
    fresh();
    tc_line(INT_MIN, INT_MIN, INT_MAX, INT_MAX);
    CHECK(tc_pget(10, 10) == 1 || tc_pget(10, 9) == 1 || tc_pget(10, 11) == 1);
    fresh();
    tc_line(-1000000000, -5, 1000000000, -5);
    tc_line(5000, 0, 9000000, 100);
    CHECK_EQ(count_ink(), 0);
    fresh();
    tc_circfill(0, 0, 1000000000);
    CHECK_EQ(count_ink(), tc_width() * tc_height());
    fresh();
    tc_circ(0, 0, INT_MAX);
    tc_circ(INT_MAX, INT_MAX, 1000);
    tc_circfill(INT_MIN, 0, 50);
    CHECK_EQ(count_ink(), 0);
    fresh();
    tc_rect(0, 0, 10, 2000000000);
    CHECK_EQ(tc_pget(0, tc_height() - 1), 1);
    CHECK_EQ(tc_pget(9, 100), 1);
    CHECK_EQ(tc_pget(5, 100), 0);
    CHECK_EQ(tc_pget(5, 0), 1);
    fresh();
    tc_rect(INT_MAX - 1, 0, 100, 100);
    tc_rectfill(INT_MIN, INT_MIN, INT_MAX, INT_MAX);
    tc_hline(INT_MIN, INT_MAX, 7);
    CHECK_EQ(row_ink(7), w);
    CHECK((double)(clock() - t0) / CLOCKS_PER_SEC < 1.0);
}
