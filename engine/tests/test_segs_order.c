#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "test.h"
#include "algo.h"
#include "algo_cost.h"

int test_failures;

static uint32_t rng_state = 4242;
static uint32_t rnd32(void) { rng_state = rng_state * 1664525u + 1013904223u; return rng_state >> 8; }
static float frand(float lo, float hi) { return lo + (hi - lo) * (float)(rnd32() & 0xffff) / 65536.0f; }
static tc_view fview(float *p, uint32_t n) { return (tc_view){(uint8_t *)p, n, TC_AK_F32}; }

enum { MAX_N = 600, NSEG = 40 };
static float segs[NSEG * 4], circ[MAX_N * 3], box[MAX_N * 4];
static _Alignas(8) char scratch[MAX_N * 24];
static uint32_t order[MAX_N + 1];

static void make_segs(void) {
    for (int s = 0; s < NSEG; s++) { float x = frand(0, 400), y = frand(0, 240); segs[4 * s] = x; segs[4 * s + 1] = y; segs[4 * s + 2] = x + frand(-60, 60); segs[4 * s + 3] = y + frand(-60, 60); }
}

static uint64_t units(uint32_t before) { return tc_algo_work - before; }

static void compare_circles(uint32_t nc, int mode, uint32_t *memo, uint64_t *with, uint64_t *without) {
    static tc_seg_hit a[NSEG * MAX_N], b[NSEG * MAX_N];
    tc_view sv = fview(segs, NSEG * 4), cv = fview(circ, nc * 3);
    int fa, fb;
    uint32_t w0 = tc_algo_work, na = tc_segs_circles(&sv, NSEG, 4, &cv, nc, 3, mode, a, NSEG * MAX_N, scratch, &fa, memo);
    *with = units(w0);
    w0 = tc_algo_work;
    uint32_t nb = tc_segs_circles(&sv, NSEG, 4, &cv, nc, 3, mode, b, NSEG * MAX_N, scratch, &fb, NULL);
    *without = units(w0);
    CHECK_EQ(na, nb); CHECK_EQ(fa, fb);
    CHECK(memcmp(a, b, na * sizeof *a) == 0);
}

static void test_circles(void) {
    make_segs();
    for (uint32_t nc = 0; nc <= 401; nc = nc < 4 ? nc + 1 : nc == 4 ? 50 : nc == 50 ? 401 : 402) {
        memset(order, 0, sizeof order);
        for (uint32_t k = 0; k < nc; k++) { circ[3 * k] = frand(0, 400); circ[3 * k + 1] = frand(0, 240); circ[3 * k + 2] = frand(1, 12); }
        uint64_t with, without, with_sum = 0, without_sum = 0;
        for (int step = 0; step < 60; step++) {
            for (uint32_t k = 0; k < nc; k++) { circ[3 * k] += frand(-4, 4); circ[3 * k + 1] += frand(-4, 4); }
            if (step % 10 == 9 && nc) for (uint32_t k = 0; k < nc; k += 3) circ[3 * k] = frand(0, 400);
            if (step == 30 && nc > 8) { circ[0] = NAN; circ[3 * (nc - 1)] = INFINITY; }
            if (step == 31 && nc > 8) { circ[0] = 100; circ[3 * (nc - 1)] = -INFINITY; }
            if (step == 40 && nc > 8) for (uint32_t k = 0; k < nc; k++) circ[3 * k] = (float)(k % 7);
            compare_circles(nc, step & 1 ? TC_SEG_ALL : 0, order, &with, &without);
            if (step > 0 && step % 10 != 0 && step < 29) { with_sum += with; without_sum += without; }
        }
        if (nc == 401) {
            CHECK(with_sum * 2 < without_sum);
            printf("segs_circles 401 circles, 29 steps of moves under 4: %llu units with the kept order, %llu with a full sort\n", (unsigned long long)with_sum, (unsigned long long)without_sum);
        }
    }
    memset(order, 0, sizeof order);
    for (uint32_t nc = 10; nc < 200; nc += 37) { for (uint32_t k = 0; k < nc; k++) { circ[3 * k] = frand(0, 400); circ[3 * k + 1] = frand(0, 240); circ[3 * k + 2] = frand(1, 12); }
        uint64_t w, wo; compare_circles(nc, TC_SEG_ALL, order, &w, &wo); CHECK_EQ(order[0], nc); }
}

static void compare_boxes(uint32_t nb, int mode, uint32_t *memo, uint64_t *with, uint64_t *without) {
    static float a[NSEG * MAX_N * TC_HIT_W], b[NSEG * MAX_N * TC_HIT_W];
    tc_view sv = fview(segs, NSEG * 4), bv = fview(box, nb * 4);
    tc_box_list bl = {&bv, nb, 4, -1};
    tc_box_hits ha = {a, NSEG * MAX_N, 0, 0}, hb = {b, NSEG * MAX_N, 0, 0};
    uint32_t w0 = tc_algo_work;
    tc_segs_boxes(&sv, NSEG, 4, &bl, mode, &ha, scratch, memo);
    *with = units(w0);
    w0 = tc_algo_work;
    tc_segs_boxes(&sv, NSEG, 4, &bl, mode, &hb, scratch, NULL);
    *without = units(w0);
    CHECK_EQ(ha.n, hb.n); CHECK_EQ(ha.full, hb.full);
    CHECK(memcmp(a, b, ha.n * TC_HIT_W * sizeof *a) == 0);
}

static void test_boxes(void) {
    make_segs();
    for (uint32_t nb = 0; nb <= 300; nb = nb < 3 ? nb + 1 : nb == 3 ? 40 : nb == 40 ? 300 : 301) {
        memset(order, 0, sizeof order);
        for (uint32_t k = 0; k < nb; k++) { box[4 * k] = frand(0, 400); box[4 * k + 1] = frand(0, 240); box[4 * k + 2] = frand(2, 20); box[4 * k + 3] = frand(2, 20); }
        uint64_t with, without, with_sum = 0, without_sum = 0;
        for (int step = 0; step < 50; step++) {
            for (uint32_t k = 0; k < nb; k++) { box[4 * k] += frand(-3, 3); box[4 * k + 1] += frand(-3, 3); }
            if (step % 7 == 3 && nb > 8) { box[2] = 0; box[4 * 5 + 3] = -1; box[4 * 6] = NAN; }
            if (step % 7 == 5 && nb > 8) { box[2] = 8; box[4 * 5 + 3] = 8; box[4 * 6] = 50; }
            if (step == 25 && nb > 8) for (uint32_t k = 0; k < nb; k++) box[4 * k] = (float)(k % 5);
            compare_boxes(nb, step & 1 ? TC_SEG_ALL : 0, order, &with, &without);
            if (step > 0 && step < 20 && step % 7 != 3 && step % 7 != 5) { with_sum += with; without_sum += without; }
        }
        if (nb == 300) CHECK(with_sum * 2 < without_sum);
    }
}

int main(void) {
    test_circles();
    test_boxes();
    if (test_failures) { printf("test_segs_order: %d failures\n", test_failures); return 1; }
    printf("test_segs_order: segs_circles and segs_boxes with a kept order give the hits of a full sort\n");
    return 0;
}
